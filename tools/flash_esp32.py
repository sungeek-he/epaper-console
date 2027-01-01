#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ESP32 墨水屏天气日历 - 可复用刷机工具 (Windows / macOS / Linux)
=====================================================================
特点:
  * 自动查找串口与 esptool（优先使用同目录自带的 esptool.exe）
  * 自动识别芯片型号与 Flash 容量，并校验固件目标芯片是否匹配
  * 支持一次刷入整机合并镜像（新板首次使用）、仅刷应用固件（保留配置）、仅刷 LittleFS
  * 支持 ESP32-S3 及其它 ESP32 系列（只要提供对应芯片/板型编译出的固件）
  * 全程支持 --dry-run 预演，不触碰真实设备

常用示例:
  python flash_esp32.py --list-ports
  python flash_esp32.py --mode info --port COM11
  python flash_esp32.py --mode full --port COM11 --yes
  python flash_esp32.py --mode app --port COM11 --firmware firmware.bin --yes
  python flash_esp32.py --mode fs --port COM11 --fs littlefs_clean.bin --yes
  python flash_esp32.py --mode erase --port COM11 --yes

退出码: 0 成功, 1 失败/取消, 2 参数或环境错误
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RELEASE_ROOT = os.path.dirname(HERE)
DEFAULT_FW_DIR = os.path.join(RELEASE_ROOT, "firmware", "esp32s3_16mb")
DEFAULT_MERGED = os.path.join(DEFAULT_FW_DIR, "merged_full_16MB.bin")
DEFAULT_APP = os.path.join(DEFAULT_FW_DIR, "firmware.bin")
DEFAULT_FS = os.path.join(DEFAULT_FW_DIR, "littlefs_clean.bin")

# 双型号发布目录（s3 = ESP32-S3-DevKitC-1 16MB；c3 = ESP32-C3 SuperMini 4MB）
MODELS = {
    "s3": {
        "chip": "esp32s3", "flash_mb": 16, "hotspot": "ESP32S3-EPaper",
        "dir": os.path.join(RELEASE_ROOT, "firmware", "esp32s3_16mb"),
        "merged": "merged_full_16MB.bin",
    },
    "c3": {
        "chip": "esp32c3", "flash_mb": 4, "hotspot": "ESP32C3-EPaper",
        "dir": os.path.join(RELEASE_ROOT, "firmware", "esp32c3_4mb"),
        "merged": "merged_full_4MB.bin",
    },
}

# ESP32 镜像扩展头里的 chip_id -> 规范芯片名
IMAGE_CHIP_IDS = {
    0x0000: "esp32",
    0x0002: "esp32s2",
    0x0005: "esp32c3",
    0x0009: "esp32s3",
    0x000C: "esp32c2",
    0x000D: "esp32c6",
    0x0010: "esp32h2",
    0x0012: "esp32p4",
}

DEFAULT_ADDR = {"full": 0x0, "app": 0x10000, "fs": 0x310000}


def setup_stdout():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
        sys.stderr.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass


def log(msg=""):
    print(msg, flush=True)


def norm_chip(s):
    """把 ESP32-S3 / ESP32_C3 / esp32s3 等统一成 esp32s3 形式。"""
    if not s:
        return ""
    return re.sub(r"[^a-z0-9]", "", s.lower())


def list_ports():
    """返回 [(device, description), ...]，优先 pyserial，Windows 下回退注册表。"""
    ports = []
    try:
        from serial.tools import list_ports as lp  # type: ignore
        for p in lp.comports():
            ports.append((p.device, (p.description or "").strip()))
        if ports:
            return ports
    except Exception:
        pass
    if os.name == "nt":
        try:
            import winreg
            key = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DEVICEMAP\SERIALCOMM")
            i = 0
            while True:
                try:
                    name, val, _ = winreg.EnumValue(key, i)
                except OSError:
                    break
                ports.append((str(val), name))
                i += 1
            winreg.CloseKey(key)
        except Exception:
            pass
    else:
        for pat in ("/dev/ttyUSB*", "/dev/ttyACM*", "/dev/cu.usbserial*",
                    "/dev/cu.wchusbserial*", "/dev/cu.SLAB_USBtoUART*", "/dev/cu.usbmodem*"):
            for dev in sorted(glob.glob(pat)):
                ports.append((dev, "serial"))
    # 去重保持顺序
    seen, out = set(), []
    for dev, desc in ports:
        if dev not in seen:
            seen.add(dev)
            out.append((dev, desc))
    return out


def find_esptool(explicit=None):
    """返回调用 esptool 的命令前缀列表，找不到返回 None。"""
    candidates = []
    if explicit:
        candidates.append([explicit])
    for name in ("esptool.exe", "esptool"):
        p = os.path.join(HERE, name)
        if os.path.isfile(p):
            candidates.append([p])
    for name in ("esptool", "esptool.exe", "esptool.py"):
        p = shutil.which(name)
        if p:
            candidates.append([p])
    candidates.append([sys.executable, "-m", "esptool"])
    seen = set()
    for cmd in candidates:
        key = tuple(cmd)
        if key in seen:
            continue
        seen.add(key)
        try:
            r = subprocess.run(cmd + ["version"], capture_output=True, text=True,
                               encoding="utf-8", errors="replace", timeout=20)
            out = (r.stdout or "") + (r.stderr or "")
            if r.returncode == 0 and "esptool" in out.lower():
                return cmd
        except Exception:
            continue
    return None


def parse_chip_flash(text):
    chip = None
    m = re.search(r"(?:Detecting chip type\.*\s*|Connected to\s+)(ESP32[^\s:(]*)", text)
    if m:
        chip = m.group(1).strip()
    if not chip:
        m = re.search(r"Chip is\s+(ESP32[^\s:(]*)", text)
        if m:
            chip = m.group(1).strip()
    if not chip:
        m = re.search(r"Chip type:\s*(ESP32[^\s:(]*)", text)
        if m:
            chip = m.group(1).strip()
    flash_mb = None
    m = re.search(r"(?:Detected flash size:|Flash size:)\s*(\d+)\s*MB", text, re.I)
    if m:
        flash_mb = int(m.group(1))
    return chip, flash_mb


def run_esptool(esptool, args, capture=False, timeout=None):
    cmd = esptool + args
    if not capture:
        log("  >>> " + " ".join(cmd))
    try:
        return subprocess.run(cmd, capture_output=capture, text=True,
                              encoding="utf-8", errors="replace", timeout=timeout)
    except subprocess.TimeoutExpired:
        return None


def probe_device(esptool, port, baud, dry_run=False):
    """连接设备并返回 (chip, flash_mb, raw_output)。dry_run 时不真正连接。"""
    if dry_run:
        return "esp32s3", 16, "(dry-run: skipped probe)"
    r = run_esptool(esptool, ["--port", port, "--baud", str(baud), "flash_id"],
                    capture=True, timeout=90)
    if r is None:
        return None, None, "esptool 超时（检查串口是否被其它程序占用）"
    out = (r.stdout or "") + (r.stderr or "")
    if r.returncode != 0:
        return None, None, out
    chip, flash_mb = parse_chip_flash(out)
    return chip, flash_mb, out


def image_chip_id(path, offset):
    """读取 ESP32 应用镜像扩展头里的 chip_id；不是合法镜像返回 None。"""
    try:
        with open(path, "rb") as f:
            f.seek(offset)
            hdr = f.read(16)
    except Exception:
        return None
    if len(hdr) < 16 or hdr[0] != 0xE9:
        return None
    return int.from_bytes(hdr[12:14], "little")


def guess_image_offset(path):
    """自动判断镜像类型：合并镜像(应用在 0x10000) 还是独立应用镜像(0)。"""
    if os.path.isfile(path):
        try:
            with open(path, "rb") as f:
                head = f.read(16)
                if len(head) >= 16 and head[0] == 0xE9:
                    f.seek(0x10000)
                    h2 = f.read(16)
                    if len(h2) >= 16 and h2[0] == 0xE9:
                        return 0x10000
        except Exception:
            pass
    return 0


def sizeof_fmt(n):
    for unit in ("B", "KB", "MB", "GB"):
        if n < 1024 or unit == "GB":
            return f"{n:.0f} {unit}" if unit == "B" else f"{n:.2f} {unit}"
        n /= 1024.0


def resolve_port(args):
    ports = list_ports()
    if args.port:
        return args.port, ports
    if len(ports) == 1:
        return ports[0][0], ports
    # 多个串口时优先 USB 串口芯片（CH340/CP210x/USB ACM 等），忽略主板自带 COM1
    keys = ("usb", "ch340", "ch341", "cp210", "silicon", "uart", "acm", "wch")
    usb_ports = [p for p in ports if any(k in (p[1] or "").lower() for k in keys)]
    if len(usb_ports) == 1:
        return usb_ports[0][0], ports
    if len(ports) == 0:
        raise RuntimeError("未检测到串口：请检查 USB 线是否支持数据传输、是否已安装 CH340/CP210x 驱动。")
    log("检测到多个串口：")
    for i, (dev, desc) in enumerate(ports, 1):
        log(f"  {i}) {dev}  {desc}")
    if not sys.stdin.isatty():
        raise RuntimeError("检测到多个串口，请用 --port COMx 指定。")
    while True:
        try:
            s = input("请选择序号: ").strip()
        except (EOFError, KeyboardInterrupt):
            raise RuntimeError("未选择串口，请用 --port COMx 指定。")
        if s.isdigit() and 1 <= int(s) <= len(ports):
            return ports[int(s) - 1][0], ports
        log("输入无效，请重试。")


def prompt_yes_no(question, default=False, assume_yes=False):
    if assume_yes:
        return True
    if not sys.stdin.isatty():
        log("非交互模式下请加 --yes 确认执行。")
        return False
    suffix = " [Y/n] " if default else " [y/N] "
    try:
        ans = input(question + suffix).strip().lower()
    except (EOFError, KeyboardInterrupt):
        log("")
        return False
    if not ans:
        return default
    return ans in ("y", "yes", "是")


def main():
    setup_stdout()
    ap = argparse.ArgumentParser(
        description="ESP32 墨水屏天气日历通用刷机工具",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=__doc__)
    ap.add_argument("--mode", choices=["full", "app", "fs", "erase", "info"], default="full",
                    help="full=整机合并镜像(新板/恢复出厂) app=仅应用固件(保留配置) fs=仅LittleFS erase=整片擦除 info=仅识别设备")
    ap.add_argument("--port", "-p", help="串口，如 COM11 或 /dev/ttyUSB0；省略时自动识别")
    ap.add_argument("--baud", type=int, default=460800, help="烧录波特率（默认 460800，识别设备时用 115200）")
    ap.add_argument("--firmware", help="应用/合并固件路径（mode=full/app 时使用）")
    ap.add_argument("--fs", dest="fs_file", help="LittleFS 镜像路径（mode=fs 时使用）")
    ap.add_argument("--offset", help="自定义写入偏移(十六进制，如 0x10000)；一般无需指定")
    ap.add_argument("--chip", default="auto", help="芯片类型 esp32s3/esp32c3/esp32/...，默认自动识别")
    ap.add_argument("--model", choices=["auto", "s3", "c3"], default="auto",
                    help="目标型号：s3=ESP32-S3 16MB（默认）、c3=ESP32-C3 4MB；auto 时按 --chip 推断")
    ap.add_argument("--esptool", help="esptool 可执行文件路径（默认用自带或系统已安装的）")
    ap.add_argument("--yes", "-y", action="store_true", help="跳过确认提示")
    ap.add_argument("--force", action="store_true", help="忽略芯片/容量不匹配检查（危险）")
    ap.add_argument("--dry-run", action="store_true", help="只打印将要执行的命令，不实际连接/写入")
    ap.add_argument("--list-ports", action="store_true", help="列出当前检测到的串口后退出")
    args = ap.parse_args()

    if args.list_ports:
        ports = list_ports()
        if not ports:
            log("未检测到串口。")
            return 1
        log("检测到的串口：")
        for dev, desc in ports:
            log(f"  {dev:12s} {desc}")
        return 0

    # 目标型号与默认文件目录
    if args.model != "auto":
        model = args.model
    elif "c3" in norm_chip(args.chip):
        model = "c3"
    else:
        model = "s3"
    mcfg = MODELS[model]
    fw_dir = mcfg["dir"]
    def_merged = os.path.join(fw_dir, mcfg["merged"])
    def_app = os.path.join(fw_dir, "firmware.bin")
    def_fs = os.path.join(fw_dir, "littlefs_clean.bin")

    # 选择文件与写入偏移
    fw_path = None
    offset = 0
    if args.mode in ("full", "app"):
        fw_path = args.firmware or (def_merged if args.mode == "full" else def_app)
        offset = int(args.offset, 0) if args.offset else (DEFAULT_ADDR["full"] if args.mode == "full" else DEFAULT_ADDR["app"])
        if not args.dry_run and not os.path.isfile(fw_path):
            log(f"[错误] 找不到固件文件: {fw_path}")
            log("       请确认文件存在，或用 --firmware 指定路径。")
            return 2
    elif args.mode == "fs":
        fw_path = args.fs_file or def_fs
        offset = int(args.offset, 0) if args.offset else DEFAULT_ADDR["fs"]
        if not args.dry_run and not os.path.isfile(fw_path):
            log(f"[错误] 找不到 LittleFS 镜像: {fw_path}")
            return 2
    elif args.mode == "erase":
        fw_path = None

    esptool = find_esptool(args.esptool)
    if not esptool:
        log("[错误] 找不到 esptool。")
        log("  本发布包 tools/ 目录下应自带 esptool.exe（Windows）；")
        log("  其它系统请先执行: pip install esptool，或用 --esptool 指定路径。")
        return 2

    # 选择串口
    try:
        if args.dry_run and not args.port:
            port = "COMx"
        else:
            port, _ = resolve_port(args)
    except RuntimeError as e:
        log(f"[错误] {e}")
        return 2

    if args.mode == "info":
        if args.dry_run:
            log(f"[dry-run] 将执行: {' '.join(esptool)} --port {port} --baud 115200 flash_id")
            return 0
        log(f"正在连接 {port} 识别芯片 ...")
        chip, flash_mb, out = probe_device(esptool, port, 115200)
        if not chip:
            log("[失败] 无法识别设备，esptool 输出如下：")
            log(out)
            log("提示: 若一直 Connecting 失败，请按住开发板 BOOT 键再点按 RST 松开，然后重试。")
            return 1
        log(f"芯片: {chip}     Flash: {flash_mb if flash_mb else '未知'} MB    串口: {port}")
        return 0

    # 目标芯片 & 镜像检查
    if args.mode in ("full", "app"):
        img_off = guess_image_offset(fw_path) if os.path.isfile(fw_path) else offset
        img_chip_id = image_chip_id(fw_path, img_off) if os.path.isfile(fw_path) else None
        img_chip = IMAGE_CHIP_IDS.get(img_chip_id, f"未知(0x{img_chip_id:04x})" if img_chip_id is not None else "未知")
        if img_chip_id is None and not args.dry_run and args.mode != "fs":
            log(f"[错误] {fw_path} 不是有效的 ESP32 应用/合并固件（起始字节不是 0xE9）。")
            return 2
        if args.mode == "full" and os.path.isfile(fw_path) and os.path.getsize(fw_path) >= 4 * 1024 * 1024 and img_off != 0x10000:
            log("[错误] merged 镜像内 0x10000 处未找到应用固件，请重新生成合并镜像。")
            return 2
    else:
        img_chip = None

    # 连接探测
    if not args.dry_run:
        log(f"正在连接 {port} 读取设备信息 ...")
    chip, flash_mb, probe_out = probe_device(esptool, port, 115200, dry_run=args.dry_run)
    if not chip and not args.dry_run:
        log("[失败] 无法连接设备。esptool 输出：")
        log(probe_out)
        log("排查: 1) 串口是否被串口监视器/PlatformIO 占用；2) 关闭其它串口工具；")
        log("      3) 按住 BOOT 键不放，点按 RST 后松开，再重新运行；4) 检查 USB 线是否支持数据。")
        return 1
    if args.dry_run:
        chip, flash_mb = args.chip if args.chip != "auto" else (img_chip or mcfg["chip"]), mcfg["flash_mb"]
    det_chip = norm_chip(args.chip) if args.chip != "auto" else norm_chip(chip)

    # 芯片校验（full/app 时）
    if img_chip and img_chip_id is not None and det_chip and det_chip != "auto":
        if img_chip != det_chip:
            msg = f"固件目标芯片为 {img_chip}，但当前设备是 {det_chip}"
            if not args.force:
                log(f"[错误] {msg}。")
                log("  请使用对应板型重新编译的固件，或确认 --chip/--model 是否正确（ESP32-C3 请加 --model c3；--force 可跳过但可能无法启动）。")
                return 1
            log(f"[警告] {msg}（--force 已跳过检查）")

    # 容量校验（整机合并镜像需要对应型号的 Flash 容量）
    need_mb = mcfg["flash_mb"]
    if args.mode == "full" and flash_mb and flash_mb < need_mb:
        msg = f"整机合并镜像（{model}）需要 {need_mb}MB Flash，当前设备仅 {flash_mb}MB"
        if not args.force:
            log(f"[错误] {msg}。")
            log("  请按《刷机指南》为该板重新编译对应 Flash 容量的固件，或改用 app 模式（仅适用于已有引导程序的设备）。")
            return 1
        log(f"[警告] {msg}（--force 已跳过检查，写入可能失败或无法启动）")

    # 汇总
    log("")
    log("=" * 62)
    log(f" 操作模式 : {args.mode}")
    log(f" 串口     : {port}")
    log(f" 芯片     : {chip}    Flash: {flash_mb if flash_mb else '未知'} MB")
    if fw_path:
        size = os.path.getsize(fw_path) if os.path.isfile(fw_path) else 0
        log(f" 固件文件 : {fw_path}")
        log(f" 文件大小 : {sizeof_fmt(size)}" if size else " 文件大小 : (dry-run 未读取)")
        log(f" 写入地址 : 0x{offset:06x}" + ("  (整片合并)" if args.mode == "full" else ""))
    if args.mode == "full":
        log(" 警告     : 将覆盖整片 Flash（含 WiFi/天气 Key/课程表等配置）")
        log(f"            新板刷完后首次启动会进入配网热点 {mcfg['hotspot']}")
    elif args.mode == "app":
        log(" 说明     : 仅更新应用固件，保留 LittleFS 中的现有配置")
    elif args.mode == "fs":
        log(" 警告     : 将覆盖 LittleFS 分区，配置会被清空（首次启动进入配网）")
    elif args.mode == "erase":
        log(" 警告     : 将擦除整片 Flash，所有固件与配置都会丢失")
    log("=" * 62)

    # 组装命令
    common = ["--port", port, "--baud", str(args.baud)]
    if det_chip and det_chip != "auto":
        common = ["--chip", det_chip] + common
    if args.mode == "erase":
        cmd_args = ["erase_flash"]
    else:
        if args.mode == "full":
            # 合并镜像自带 bootloader 头，保留其 flash 参数即可
            cmd_args = ["write_flash", "0x0", fw_path]
        else:
            cmd_args = ["write_flash", f"0x{offset:x}", fw_path]

    full_cmd = common + cmd_args
    if args.dry_run:
        log("[dry-run] 将执行: " + " ".join(esptool + full_cmd))
        return 0

    if not prompt_yes_no("确认继续？", default=False, assume_yes=args.yes):
        log("已取消。")
        return 1

    log("开始写入（请勿拔线/断电）...")
    r = run_esptool(esptool, full_cmd, capture=False)
    if r is None or r.returncode != 0:
        log("[失败] 烧录未成功。常见原因：串口被占用、供电不足、接触不良、波特率过高。")
        log("       可尝试降低波特率: --baud 115200，或换一根 USB 数据线/短一点的线。")
        return 1
    log("")
    log("烧录完成，数据校验通过，设备已自动复位。")
    if args.mode in ("full", "fs"):
        log("新板首次启动步骤：")
        hs = mcfg["hotspot"]
        log(f"  1. 等待约 10–20 秒，屏幕显示“等待配网 AP: {hs}”；")
        log(f"  2. 手机/电脑连接开放热点 {hs}（无密码）；")
        log("  3. 浏览器访问 http://192.168.4.1 ，填写 2.4GHz WiFi、和风天气 API Key 与城市、课程表；")
        log("  4. 保存后设备重启，等待 20–40 秒完成首次联网取数与全屏刷新（约 17 秒）。")
        log("详见 docs/02_刷机指南.md。")
    else:
        log("设备重启后约 20–40 秒完成重新联网取数与屏幕刷新。")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        log("\n用户中断。")
        sys.exit(1)
