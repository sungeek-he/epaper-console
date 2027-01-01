# ESP32-S3 / ESP32-C3 三色墨水屏 · 控制台与固件（静态托管版 + 完整文档）

ESP32-S3-DevKitC-1（16MB）与 ESP32-C3 SuperMini（4MB）两款主控 + 4.2 寸三色墨水屏（GDEY042Z98，400×300 黑/白/红）的配套发布仓库：
**单文件网页控制台**（上传到 GitHub Pages 后用手机 Web Bluetooth 直连设备，免配对码、无需电脑常开、无需后端），
以及完整固件、固件源码、文档与接线图。

> 在线地址：`https://sungeek-he.github.io/epaper-console/`
>
> 浏览器要求：**Android Chrome**，或电脑 **Chrome / Edge**（需 HTTPS，GitHub Pages 自动满足）。
> ✗ iPhone Safari / 微信内置浏览器不支持 Web Bluetooth（可改用设备自带局域网控制台 `http://<设备IP>/console`，或微信小程序「集客云创」）。
>
> **维护范围**：仅支持 **ESP32-S3** 与 **ESP32-C3** 两个型号（固件、设备网页/网页控制台、微信小程序）；ESP8266 旧版已归档不再支持。

## 能做什么

- **我的设备**：搜索附近设备（`ESP32S3-EPaper-XXXX` / `ESP32C3-EPaper-XXXX`，XXXX 为 MAC 后 4 位）、按位置重命名备注、一键切换连接。
- **总览**：设备状态（连接状态、设备 IP、当前显示、显示模式、刷新状态、天气城市、API Key、时间同步、Flash/堆）、切到天气页/课表页/图片页、立即刷新并重新取数、原始命令高级入口。
- **蓝牙**：连接状态、当前设备、蓝牙标识、已记住设备数，搜索 / 连接所选设备 / 断开蓝牙。
- **配置**：和风天气 API Key 与城市（20 个内置城市）、屏幕右上角留言。
- **课表**：表头、标题、节次名称直接改名、增删整行、点击科目格编辑（每格 ≤5 字、最多 10 节），本地缓冲后整表保存并触发全刷。
- **通信记录**：命令与设备回传日志（只读排查）。

> 图片上传（400×300 三色点阵）在设备自带局域网控制台 `http://<设备IP>/console#image` 与微信小程序「集客云创」中提供；本托管页不含图片上传。

## 仓库内容

| 路径 | 说明 |
|---|---|
| `index.html` | 托管版控制台（单文件、无外部依赖；即 GitHub Pages 站点入口） |
| `firmware/firmware.bin` | ESP32-S3 应用固件 v2.3（写入 `0x10000`，2,093,536 B，SHA-256 `9fa0f862ee1e26e2b973e367bf89de3b6a0f0909ecac8a0cab1099b14e361a75`） |
| `firmware/flash_layout.txt` | ESP32-S3 分区与偏移说明 |
| `firmware/esp32c3_4mb/firmware.bin` | ESP32-C3 应用固件 v2.3（写入 `0x10000`，2,232,400 B，SHA-256 `508c883df6fe61ff037fd001f5cf5c6f21df9c0e5353ef56d1df0f89823a90f1`） |
| `firmware/esp32c3_4mb/flash_layout.txt` | ESP32-C3 分区与偏移说明 |
| `source/s3_fw/` | ESP32-S3 完整 PlatformIO 源码（`src/main.cpp`、`lan_console.h`、内置中文字体、`uzlib`、`platformio.ini`） |
| `source/c3_fw/` | ESP32-C3 完整 PlatformIO 源码（同上结构 + `data/` 模板；依赖库复用 `source/s3_fw/lib`） |
| `tools/flash_esp32.py` | 可复用刷机脚本（`--model s3|c3`，支持 full/app/fs/erase/info，自动校验芯片与容量） |
| `tools/lan_console.html` / `build_lan_console.py` | 设备自带局域网控制台源码与其生成脚本 |
| `docs/HOSTED_CONSOLE.md` / `GITHUB_PAGES.md` | 静态托管版使用说明与上线/排障步骤 |
| `docs/01_使用说明书.md` | 完整使用说明书（接线图与引脚、配网、网页/蓝牙/小程序控制、数据来源、同步时间、配置、排障） |
| `docs/02_刷机指南.md` | 双型号刷机指南（新板整机镜像、升级、`--model c3`、其它板适配、源码编译） |
| `docs/03_测试报告.md` | 测试记录、修复项、未覆盖项 |
| `docs/04_开发说明.md` | 开发说明（目录结构、双型号差异、固件架构、HTTP/BLE 协议、控制台生成、小程序开发、发布流程） |
| `docs/images/` | 接线图（`wiring_esp32s3_epd42.png`、`wiring_esp32c3_epd42.png`）与页面示例截图 |
| `archive/local_wifi_ble_v1.7/` | **本地双通道版存档**：电脑本机 HTTPS 代理，同时支持 WiFi 局域网通道 + 蓝牙通道（可扫描/配置/重连 WiFi），含页面、代理脚本、固件、源码、文档、测试 |
| `SHA256SUMS.txt` | 本仓库文件校验和 |

## 设备与刷机

- **新板整机烧录**：发布包（项目根 `release/`）中的 `firmware/esp32s3_16mb/merged_full_16MB.bin`（S3 16MB）或 `firmware/esp32c3_4mb/merged_full_4MB.bin`（C3 4MB），一次写入 `0x0`；详见 `docs/02_刷机指南.md`。
- **已有设备升级**：S3 刷 `firmware/firmware.bin`，C3 刷 `firmware/esp32c3_4mb/firmware.bin`（写入 `0x10000`，保留 WiFi/Key/课表/图片）；命令示例：
  - `python tools/flash_esp32.py --mode app --port COM12`
  - `python tools/flash_esp32.py --mode app --model c3 --port COM14`
- **接线**：S3：SCK=GPIO12、SDA=GPIO11、CS1=GPIO10、DC=GPIO9、RST=GPIO13、BUSY=GPIO14；C3：SCK=GPIO6、SDA=GPIO7、CS1=GPIO10、DC=GPIO4、RST=GPIO5、BUSY=GPIO3；详见 `docs/images/` 与说明书第 2 节。
- **数据来源**：和风天气（`mk6pgb9y5e.re.qweatherapi.com`）、农历黄历（`api.tiax.cn`）、NTP（UTC+8），开机及 00:00 / 07:00 / 12:30 / 18:00 自动同步。

## 使用步骤

1. 手机（Android Chrome）或电脑（Chrome / Edge）打开在线地址。
2. 首次：点「搜索附近设备」→ 弹窗选 `ESP32S3-EPaper-XXXX` 或 `ESP32C3-EPaper-XXXX` → 自动连接，免配对码。
3. 在「我的设备」里给每台设备「重命名」为位置备注；多台设备切换时选中目标后点「切换连接」。
4. 页面刷新或关闭会断开蓝牙，重新打开后会自动尝试重连上次设备；也可点「连接蓝牙 / 连接所选设备」。
5. 要点：设备列表、备注、蓝牙授权保存在**当前浏览器当前域名**的本地存储里，换手机/换域名需重新「搜索附近设备」授权一次。

## 限制

- 托管版**仅支持蓝牙直连**：浏览器不允许 HTTPS 页面访问局域网 `http://192.168.x.x`，所以本页不含 WiFi 扫描/配网/图片上传入口；需要 WiFi 管理请用设备自带 `http://<设备IP>/console`、微信小程序「集客云创」，或 `archive/local_wifi_ble_v1.7/`（电脑本机代理版）。
- 蓝牙有效距离约 10 米（隔墙更短）；同一时间一块板子只接受 1 个蓝牙连接。
- 需要 **iOS** 时无 Web Bluetooth，请改用电脑浏览器或设备局域网控制台。
- 本页不含任何 WiFi 密码与天气 Key；配置只保存在设备与当前浏览器中。

## 修改与同步

- 项目根目录的 `release/` 是发布源；修改页面、固件、源码或文档后运行项目根的
  `tools/sync_to_github.bat`（即 `python tools/sync_github.py`），把最新页面、固件、源码、文档与图片同步到本仓库并提交推送。
- 固件或文档更新后同样运行该脚本即可，仓库根 `SHA256SUMS.txt` 会自动重算。
