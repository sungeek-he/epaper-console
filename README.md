# ESP32-S3 三色墨水屏 · 蓝牙控制台（静态托管版）

ESP32-S3-DevKitC-1（16MB）+ 4.2 寸三色墨水屏（GDEY042Z98，400×300 黑/白/红）设备配套的
**单文件网页控制台**：上传到 GitHub Pages 后，手机或电脑打开网页即可用 **Web Bluetooth 直连设备**，
免配对码、不需要电脑常开、不需要任何后端。

> 在线地址（启用 Pages 后）：`https://<你的GitHub用户名>.github.io/epaper-console/`
>
> 浏览器要求：**Android Chrome**，或电脑 **Chrome / Edge**（需 HTTPS，GitHub Pages 自动满足）。
> ✗ iPhone Safari / 微信内置浏览器不支持 Web Bluetooth。

## 能做什么

- **我的设备**：搜索附近设备、按位置重命名备注（如 教室屏 / 客厅屏）、一键切换连接；不同板子按 MAC 尾 4 位区分（`ESP32S3-EPaper-XXXX`）。
- **总览**：设备状态（连接状态、设备 IP、当前显示、显示模式、刷新状态、天气城市、API Key、时间同步、Flash/堆）、切到天气页/课表页、立即刷新并重新取数、原始命令高级入口。
- **蓝牙**：连接状态、当前设备、蓝牙标识、已记住设备数，搜索 / 连接所选设备 / 断开蓝牙。
- **配置**：和风天气 API Key 与城市（20 个内置城市）、屏幕右上角留言。
- **课表**：表头、标题、节次名称直接改名、增删整行、点击科目格编辑（每格 ≤5 字、最多 10 节），本地缓冲后整表保存并触发全刷。
- **通信记录**：命令与设备回传日志（只读排查）。

## 仓库内容

| 路径 | 说明 |
|---|---|
| `index.html` | 托管版控制台（单文件、无外部依赖；即 GitHub Pages 站点入口） |
| `firmware/firmware.bin` | 设备固件 v1.7（`app0` 分区镜像，2,025,648 B，SHA-256 `ac2d426ead821bfc7fb6123fe51236875a33106f8918fbcb664e1cb7d21ea05b`） |
| `firmware/flash_layout.txt` | 分区表说明 |
| `source/s3_fw/` | 固件完整 PlatformIO 源码（`src/main.cpp`、内置中文字体、`uzlib`、`platformio.ini`） |
| `docs/HOSTED_CONSOLE.md` | 静态托管版使用说明（多设备 / 异地） |
| `docs/GITHUB_PAGES.md` | GitHub Pages 上线与排障步骤 |
| `docs/01_使用说明书.md` | 完整使用说明书（硬件接线、配网、数据来源、天气/课表、排障） |
| `docs/02_刷机指南.md` | 烧录方法与步骤 |
| `archive/local_wifi_ble_v1.7/` | **本地双通道版存档**：电脑本机 HTTPS 代理，同时支持 WiFi 局域网通道 + 蓝牙通道（可扫描/配置/重连 WiFi），含页面、代理脚本、固件、源码、文档、测试 |
| `SHA256SUMS.txt` | 本仓库文件校验和 |

## 设备与刷机

- 固件与本地 WiFi 版共用同一份 v1.7 固件；`firmware/firmware.bin` 用于升级已有 ESP32-S3 板子（保留设备配置）。
- 新板整机烧录、接线图、串口说明详见 `docs/02_刷机指南.md` 与 `docs/01_使用说明书.md`。
- 设备与服务器：和风天气（`mk6pgb9y5e.re.qweatherapi.com`）、农历黄历（`api.tiax.cn`）、NTP 同步（UTC+8），开机及 00:00 / 07:00 / 12:30 / 18:00 自动同步。

## 使用步骤

1. 手机（Android Chrome）或电脑（Chrome / Edge）打开在线地址。
2. 首次：点「搜索附近设备」→ 弹窗选 `ESP32S3-EPaper-XXXX`（XXXX 为该板 MAC 后 4 位）→ 自动连接，免配对码。
3. 在「我的设备」里给每台设备「重命名」为位置备注；多台设备切换时选中目标后点「切换连接」。
4. 页面刷新或关闭会断开蓝牙，重新打开后会自动尝试重连上次设备；也可点「连接蓝牙 / 连接所选设备」。
5. 要点：设备列表、备注、蓝牙授权保存在**当前浏览器当前域名**的本地存储里，换手机/换域名需重新「搜索附近设备」授权一次。

## 限制

- 托管版**仅支持蓝牙直连**：浏览器不允许 HTTPS 页面访问局域网 `http://192.168.x.x`，所以本页不含 WiFi 扫描/配网入口；需要 WiFi 管理请用 `archive/local_wifi_ble_v1.7/`（电脑本机代理版）。
- 蓝牙有效距离约 10 米（隔墙更短）；同一时间一块板子只接受 1 个蓝牙连接。
- 需要 **iOS** 时无解（Safari 不支持 Web Bluetooth），请改用电脑浏览器或本地 WiFi 版。
- 本页不含任何 WiFi 密码与天气 Key；配置只保存在设备与当前浏览器中。

## 修改与同步

- 项目根目录的 `release/hosted/index.html` 是 `index.html` 的源文件；改完后运行项目根的
  `tools/sync_to_github.bat`（即 `python tools/sync_github.py`）即可把最新页面、固件、源码、文档同步到本仓库并提交推送。
- 固件或文档更新后同样运行该脚本即可，仓库根 `SHA256SUMS.txt` 会自动重算。
