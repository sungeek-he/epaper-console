#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""为统一控制台（WiFi + BLE）启动手机可访问的 HTTPS 本地服务。

Web Bluetooth (navigator.bluetooth) 要求安全上下文：
  - https:// 任何主机，或 http://localhost（仅浏览器所在设备自身）
因此手机必须通过 https://<电脑局域网IP>:8765/ 访问本服务，
首次访问出现自签名证书警告时点「高级」→「继续前往」即可。

同时提供同源代理 /device/<path> -> http://<设备IP>/<path>，
解决 HTTPS 页面无法直接 fetch HTTP 设备后台（mixed content）的问题。
设备 IP 由控制台在 BLE STATUS 中自动同步，也可手动设置。
"""
import concurrent.futures
import datetime
import http.server
import ipaddress
import json
import os
import re
import socket
import ssl
import sys
import tempfile
import urllib.error
import urllib.parse
import urllib.request

PORT = 8765
HERE = os.path.dirname(os.path.abspath(__file__))
DEVICE_IP = {"ip": os.environ.get("EPAPER_DEVICE_IP", "")}
# 访问设备/局域网时强制绕过系统代理（Windows 常设置 http_proxy，会把 192.168.x.x 也送进代理）
NO_PROXY_OPENER = urllib.request.build_opener(urllib.request.ProxyHandler({}))

PAGE_RE = re.compile(r"当前显示：([^　<]+)　模式：([^<]+)")
WIFI_RE = re.compile(r"已连接 WiFi：([^　<]+)　IP：([^<]+)")


def lan_ips():
    ips = []
    # UDP connect 不会发包，仅用于取本机出口 IP
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        ip = s.getsockname()[0]
        s.close()
        if ip and not ip.startswith("127.") and ip not in ips:
            ips.append(ip)
    except OSError:
        pass
    try:
        for info in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            ip = info[4][0]
            if ip and not ip.startswith("127.") and ip not in ips:
                ips.append(ip)
    except OSError:
        pass
    return ips


def make_cert(cert_path, key_path, ips):
    """优先 cryptography，其次 openssl 生成含当前 IP 的 SAN 自签名证书。"""
    try:
        from cryptography import x509
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import rsa
        from cryptography.x509.oid import NameOID

        key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
        name = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "ESP32S3-EPaper Console")])
        san = [x509.DNSName("localhost"), x509.IPAddress(ipaddress.ip_address("127.0.0.1"))]
        for ip in ips:
            san.append(x509.IPAddress(ipaddress.ip_address(ip)))
        now = datetime.datetime.now(datetime.timezone.utc)
        cert = (x509.CertificateBuilder()
                .subject_name(name)
                .issuer_name(name)
                .public_key(key.public_key())
                .serial_number(x509.random_serial_number())
                .not_valid_before(now - datetime.timedelta(days=1))
                .not_valid_after(now + datetime.timedelta(days=365))
                .add_extension(x509.SubjectAlternativeName(san), critical=False)
                .add_extension(x509.BasicConstraints(ca=True, path_length=None), critical=True)
                .sign(key, hashes.SHA256()))
        with open(key_path, "wb") as f:
            f.write(key.private_bytes(serialization.Encoding.PEM,
                                      serialization.PrivateFormat.TraditionalOpenSSL,
                                      serialization.NoEncryption()))
        with open(cert_path, "wb") as f:
            f.write(cert.public_bytes(serialization.Encoding.PEM))
        return True
    except ImportError:
        pass

    import shutil
    import subprocess
    openssl = shutil.which("openssl")
    if not openssl:
        return False
    cnf = os.path.join(os.path.dirname(cert_path), "cert.cnf")
    san = ["DNS:localhost", "IP:127.0.0.1"] + ["IP:" + ip for ip in ips]
    with open(cnf, "w", encoding="utf-8") as f:
        f.write("[req]\ndistinguished_name=dn\nx509_extensions=v3_req\nprompt=no\n"
                "[dn]\nCN=ESP32S3-EPaper Console\n"
                "[v3_req]\nsubjectAltName=" + ",".join(san) + "\nbasicConstraints=CA:TRUE\n")
    r = subprocess.run([openssl, "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                        "-keyout", key_path, "-out", cert_path, "-days", "365",
                        "-config", cnf], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return r.returncode == 0


def valid_lan_ip(ip):
    """仅允许私有 IPv4 地址，避免代理被滥用访问公网/本机服务。"""
    try:
        a = ipaddress.ip_address(ip)
    except ValueError:
        return False
    return isinstance(a, ipaddress.IPv4Address) and a.is_private and not a.is_loopback


def device_url(ip, path, query=""):
    if not valid_lan_ip(ip):
        return None
    p = path if path.startswith("/") else "/" + path
    return "http://" + ip + p + (("?" + query) if query else "")


def fetch_device(ip, path="", query="", timeout=4.0):
    url = device_url(ip, path, query)
    if not url:
        return None, "invalid ip"
    try:
        with NO_PROXY_OPENER.open(url, timeout=timeout) as r:
            return (r.status, r.headers.get("Content-Type", "text/html; charset=utf-8"),
                    r.read(), r.headers.get("Location", ""))
    except urllib.error.HTTPError as e:
        return (e.code, e.headers.get("Content-Type", "text/plain; charset=utf-8"),
                e.read(), e.headers.get("Location", ""))
    except Exception as e:
        return None, str(e)


def _probe_device(ip, timeout=0.55):
    """探测单个 IP 是否为墨水屏设备（返回匹配的 IP 或 None）。"""
    try:
        with NO_PROXY_OPENER.open("http://%s/" % ip, timeout=timeout) as r:
            if r.status == 200:
                body = r.read(4096).decode("utf-8", "replace")
                if "当前显示：" in body or "ESP32-S3" in body:
                    return ip
    except Exception:
        return None
    return None


def discover_devices(timeout=0.55):
    """并发扫描本机所在 /24 局域网，寻找墨水屏设备。"""
    prefixes = []
    for ip in lan_ips():
        if not valid_lan_ip(ip):
            continue
        parts = ip.split(".")
        if len(parts) == 4:
            pfx = ".".join(parts[:3])
            if pfx not in prefixes:
                prefixes.append(pfx)
    found = []
    for pfx in prefixes:
        with concurrent.futures.ThreadPoolExecutor(max_workers=64) as ex:
            futs = [ex.submit(_probe_device, "%s.%d" % (pfx, i), timeout) for i in range(1, 255)]
            for fut in concurrent.futures.as_completed(futs):
                ip = fut.result()
                if ip and ip not in found:
                    found.append(ip)
    return found[:5]


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=HERE, **kwargs)

    def end_headers(self):
        # 避免手机 Chrome 缓存旧版控制台，修复后刷新即生效
        self.send_header("Cache-Control", "no-store, no-cache, must-revalidate")
        self.send_header("Pragma", "no-cache")
        super().end_headers()

    def log_message(self, fmt, *args):
        sys.stdout.write("  [访问] %s - %s\n" % (self.address_string(), fmt % args))
        sys.stdout.flush()

    def send_json(self, obj, code=200):
        data = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        u = urllib.parse.urlparse(self.path)
        qs = urllib.parse.parse_qs(u.query)
        if u.path == "/api/device/discover":
            try:
                found = discover_devices()
            except Exception as e:
                return self.send_json({"ok": False, "error": str(e)}, 500)
            if found:
                DEVICE_IP["ip"] = found[0]
            return self.send_json({"ok": True, "found": found})
        if u.path == "/api/device/status":
            ip = qs.get("ip", [DEVICE_IP["ip"]])[0].strip()
            if not ip or not valid_lan_ip(ip):
                return self.send_json({"ok": False, "error": "未设置设备 IP"}, 400)
            res = fetch_device(ip, "/", "", 2.5)
            if not res or res[0] is None:
                return self.send_json({"ok": False, "ip": ip, "error": (res[1] if res else "timeout")})
            code, _, body, _ = res
            html = body.decode("utf-8", "replace")
            pm, wm = PAGE_RE.search(html), WIFI_RE.search(html)
            DEVICE_IP["ip"] = ip
            return self.send_json({
                "ok": code == 200 and bool(pm), "ip": ip,
                "page": pm.group(1) if pm else "",
                "mode": pm.group(2) if pm else "",
                "wifi": wm.group(1) if wm else "",
                "device_ip": wm.group(2) if wm else "",
            })
        if u.path == "/api/device/ip":
            ip = qs.get("ip", [""])[0].strip()
            if not valid_lan_ip(ip):
                return self.send_json({"ok": False, "error": "需填写私有 IPv4 地址"}, 400)
            DEVICE_IP["ip"] = ip
            return self.send_json({"ok": True, "ip": ip})
        if u.path == "/device" or u.path.startswith("/device/"):
            target_ip = qs.get("_ip", [DEVICE_IP["ip"]])[0].strip()
            sub = u.path[len("/device"):] or "/"
            q = [(k, v) for k, v in urllib.parse.parse_qsl(u.query, keep_blank_values=True) if k != "_ip"]
            query = urllib.parse.urlencode(q)
            res = fetch_device(target_ip, sub, query, 12.0)
            if not res or res[0] is None:
                return self.send_json({"ok": False, "error": (res[1] if res else "设备不可达")}, 502)
            code, ctype, body, loc = res
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(body)))
            if loc.startswith("/"):
                self.send_header("Location", "/device" + loc)
            elif loc:
                self.send_header("Location", loc)
            self.end_headers()
            self.wfile.write(body)
            return
        return super().do_GET()

    def do_POST(self):
        u = urllib.parse.urlparse(self.path)
        if u.path == "/api/device/ip":
            try:
                n = int(self.headers.get("Content-Length", "0"))
                obj = json.loads(self.rfile.read(n).decode("utf-8"))
                ip = str(obj.get("ip", "")).strip()
            except Exception:
                ip = ""
            if not valid_lan_ip(ip):
                return self.send_json({"ok": False, "error": "需填写私有 IPv4 地址"}, 400)
            DEVICE_IP["ip"] = ip
            return self.send_json({"ok": True, "ip": ip})
        if u.path == "/device" or u.path.startswith("/device/"):
            qs = urllib.parse.parse_qs(u.query)
            target_ip = qs.get("_ip", [DEVICE_IP["ip"]])[0].strip()
            sub = u.path[len("/device"):] or "/"
            q = [(k, v) for k, v in urllib.parse.parse_qsl(u.query, keep_blank_values=True) if k != "_ip"]
            query = urllib.parse.urlencode(q)
            url = device_url(target_ip, sub, query)
            if not url:
                return self.send_json({"ok": False, "error": "无效设备 IP"}, 400)
            n = int(self.headers.get("Content-Length", "0"))
            body = self.rfile.read(n) if n > 0 else b""
            try:
                req = urllib.request.Request(url, data=body, method="POST",
                                             headers={"Content-Type": self.headers.get("Content-Type", "application/x-www-form-urlencoded")})
                with NO_PROXY_OPENER.open(req, timeout=12.0) as r:
                    code, ctype, resp, loc = r.status, r.headers.get("Content-Type", "text/html; charset=utf-8"), r.read(), r.headers.get("Location", "")
            except urllib.error.HTTPError as e:
                code, ctype, resp, loc = e.code, "text/plain; charset=utf-8", e.read(), ""
            except Exception as e:
                return self.send_json({"ok": False, "error": str(e)}, 502)
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(resp)))
            if loc.startswith("/"):
                self.send_header("Location", "/device" + loc)
            elif loc:
                self.send_header("Location", loc)
            self.end_headers()
            self.wfile.write(resp)
            return
        return super().do_POST()


def main():
    ips = lan_ips()
    cert_dir = os.path.join(tempfile.gettempdir(), "esp32s3_ble_console_cert")
    os.makedirs(cert_dir, exist_ok=True)
    cert_path = os.path.join(cert_dir, "cert.pem")
    key_path = os.path.join(cert_dir, "key.pem")
    if not (os.path.exists(cert_path) and os.path.exists(key_path)) or "--regen" in sys.argv:
        print("正在生成本地 HTTPS 证书（仅首次）…")
        if not make_cert(cert_path, key_path, ips):
            print("ERROR: 无法生成证书，请安装 Python cryptography 或 openssl。")
            return 2

    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(cert_path, key_path)
    httpd = http.server.ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
    httpd.socket = ctx.wrap_socket(httpd.socket, server_side=True)

    print("=" * 60)
    print(" 墨水屏 WiFi + 蓝牙统一控制台（HTTPS）已启动")
    if ips:
        print(" 【手机操作】手机与电脑连同一个 WiFi/局域网，用 Android Chrome 打开：")
        for ip in ips:
            print("     https://%s:%d/console.html" % (ip, PORT))
        print(" 首次出现证书警告：点「高级」→「继续前往 %s（不安全）」" % ips[0])
    else:
        print(" 未检测到局域网 IP，请检查电脑网络后重新启动。")
    print(" 【电脑操作】https://localhost:%d/console.html" % PORT)
    print(" 蓝牙设备：ESP32S3-EPaper    免配对码直连")
    print(" 设备 IP 默认：%s（连接蓝牙后自动同步）" % (DEVICE_IP["ip"] or "待获取"))
    print(" 关闭本窗口即停止服务")
    print("=" * 60)
    sys.stdout.flush()
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        httpd.server_close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
