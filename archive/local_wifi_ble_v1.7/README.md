# 本地双通道控制台存档（WiFi 代理 + 蓝牙）— v1.7

本目录是「本地电脑局域网管理版」的完整存档：电脑上运行一个本地 HTTPS 代理（`ble_https_server.py`），
浏览器打开代理页面后，**同时**支持两条通道管理设备：

| 通道 | 能做什么 | 前提 |
|---|---|---|
| WiFi 通道（HTTP 代理） | 查看状态、切页/刷新、天气、留言、扫描 WiFi / 配网 / 重连 WiFi、自动发现设备 IP | 电脑与设备在同一局域网；设备在线 |
| 蓝牙通道（Web Bluetooth） | 全部功能（含扫描 WiFi / 配网 / 重连、课表编辑、回传状态）；设备掉线时仍可连 | 电脑或手机支持 Web Bluetooth（Android Chrome / 桌面 Chrome、Edge），距离约 10 米 |

> 与 `release/hosted/`（GitHub Pages 静态托管版）的区别：托管版只保留蓝牙直连，去掉了所有 WiFi 页面与开关；
> 本存档的页面是**全功能双通道版**（顶部有 WiFi / 蓝牙切换开关、WiFi 页签、设备 IP 与自动发现）。
> 两者共用同一份 v1.7 固件（本目录 `firmware/firmware.bin`）。

## 快速使用

1. 确认已烧录 `firmware/firmware.bin`（v1.7，2,025,648 B，烧录方法见 `docs/02_刷机指南.md`）。
2. 电脑与设备连同一个 WiFi，双击 `start_ble_console.bat`（需要 Python，脚本会启动 `ble_https_server.py` 并打印地址）。
3. 电脑浏览器打开脚本打印的 `https://127.0.0.1:8765/console.html`；手机（同一 WiFi）打开 `https://<电脑IP>:8765/console.html`
   （首次点「高级 → 继续前往」，本机自签证书属正常）。
4. 顶部开关切换「WiFi / 蓝牙」：WiFi 通道先填设备 IP（或点「自动查找」）；蓝牙通道点「搜索附近设备」选
   `ESP32S3-EPaper-XXXX`（免配对码，选中即连）。
5. 页面提供：总览（设备状态/切页/刷新/原始命令）、WiFi（当前连接/重连/扫描配网）、配置（天气 Key/城市、留言、AP 配网）、
   课表（节次改名/增删行/科目编辑）。

## 文件清单

| 路径 | 说明 |
|---|---|
| `console.html` | 本地双通道控制台页面（全功能，v1.7；与 `release/tools/console.html` 相同） |
| `ble_console.html` | 同一页面的历史副本（与 `console.html` 相同，保留兼容旧书签） |
| `ble_https_server.py` | 本机 HTTPS 代理：托管页面、同源转发 `/device/*` 与 `/api/device/*` 到设备 |
| `start_ble_console.bat` | 一键启动脚本（Windows） |
| `firmware/firmware.bin` | v1.7 固件（app 分区镜像，2,025,648 B） |
| `firmware/SHA256SUMS.txt` | 固件目录校验和 |
| `source/s3_fw_src/` | 固件源码（`main.cpp`、内置字体、`uzlib`） |
| `source/platformio.ini` | PlatformIO 构建配置（ESP32-S3 DevKitC-1 16MB，`huge_app.csv`，LittleFS） |
| `docs/01_使用说明书.md` | 完整使用说明书（含本地双通道控制台章节） |
| `docs/02_刷机指南.md` | 烧录工具与步骤 |
| `tools/run_console_ble_ui_test.py` | 无头浏览器回归测试（Web Bluetooth 打桩：解码、自动重连、防误刷新等） |
| `tools/_sched_sample_20261226.json` | 测试用课表样本 |

## 自检（可选）

在本目录执行 `python tools/run_console_ble_ui_test.py`，输出 `RESULT: ALL PASS` 即页面逻辑正常
（需要本机 Chrome 与 Python）。存档时该测试为 ALL PASS。

## 说明与边界

- 本地方案依赖电脑常开并运行 `ble_https_server.py`，且手机/电脑与设备需在同一局域网（或通过 VPN）。
- 出门在外（异地、不同网络）请使用 `release/hosted/index.html` 静态托管版（仅蓝牙，手机靠近设备即可）。
- 页面不含 WiFi 密码与天气 Key；设备配置保存在板子 LittleFS（`wifi.cfg` / `weather.cfg`），请勿上传到公开仓库。
- 存档日期：2026-12-27（对应固件与页面版本 v1.7）。
