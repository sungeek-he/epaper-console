# 用 GitHub Pages 上线控制台（详细步骤）

`release/hosted/index.html` 是**单文件纯静态页面**（约 38 KB，无外部依赖），上传到 GitHub Pages 后即可得到
`https://<你的GitHub用户名>.github.io/epaper-console/` 这样的 HTTPS 地址。GitHub Pages 自动提供 HTTPS，
满足 Web Bluetooth 的安全上下文要求。

> 页面为**仅蓝牙精简版**：去掉了原 WiFi 页签、WiFi/蓝牙切换开关、WiFi 状态卡与配网按钮，换成「蓝牙」页签（连接状态/当前设备/蓝牙标识/已记住设备 + 搜索/连接/断开）。

推荐做法：GitHub 仓库不仅放 `index.html`，同时放**固件、固件源码、文档与本地双通道版存档**，以后改完用项目的一键同步脚本推送，保证 GitHub 与本地始终一致。

---

## 0. 开始前确认

| 项目 | 要求 |
|---|---|
| GitHub 账号 | 已有即可；记住**登录用户名**（右上角头像 → 用户名，不是显示昵称） |
| 仓库可见性 | 必须 **Public**（免费账号的私有仓库不支持 Pages） |
| 仓库根文件 | `index.html` 必须在仓库**根目录**（GitHub Pages 从 `/root` 发布） |
| 浏览器 | 手机用 **Android Chrome**；电脑用 Chrome / Edge。**iPhone Safari 不支持 Web Bluetooth** |
| 不需要 | 不需要构建命令、不需要 Node、不需要服务器、不需要域名 |

---

## 方法一：一键同步脚本（推荐：仓库含托管页 + 固件 + 源码 + 文档）

项目已准备好本地仓库 `github/epaper-console/`（首次同步已自动建好并提交）与同步脚本 `tools/sync_github.py`。

### 第 1 步：在 GitHub 新建空仓库
1. 打开 <https://github.com> 并登录。
2. 右上角 **＋ → New repository**：Repository name 填 `epaper-console`，选 **Public**，
   **不要**勾 "Add a README file"（保持空仓库），点 **Create repository**。

### 第 2 步：填一次 GitHub 用户名
编辑 `tools/github_config.json`，把 `user` 填成你的登录用户名：
```json
{
  "user": "你的GitHub用户名",
  "repo": "epaper-console",
  "branch": "main"
}
```

### 第 3 步：双击同步并推送
双击项目根的 `tools/sync_to_github.bat`（或命令行 `python tools/sync_github.py`）。
首次推送会弹出浏览器让你登录/授权 GitHub（Git Credential Manager），授权一次后以后免登录。
成功后会打印：
```
同步完成！
  GitHub 仓库 : https://github.com/<用户名>/epaper-console
  在线控制台  : https://<用户名>.github.io/epaper-console/
```

### 第 4 步：开启 GitHub Pages（只需一次）
仓库 **Settings → Pages**：
- **Source**：`Deploy from a branch`
- **Branch**：`main`，目录 `/ (root)` → **Save**
等 1～3 分钟，页面顶部出现 `Your site is live at https://<用户名>.github.io/epaper-console/`。

### 以后每次修改
改完项目里的 `release/hosted/index.html`（或固件、文档、源码）后，**再双击一次 `tools/sync_to_github.bat`** 即可：
脚本会覆盖更新 `github/epaper-console/` 里的：`index.html`、`firmware/`、`source/s3_fw/`、`docs/`、
`archive/local_wifi_ble_v1.7/`，重算 `SHA256SUMS.txt`，自动 `git commit` + `git push`。
没有文件变化时不会产生空提交；`--no-push` 只同步并提交不推送，`-m "说明"` 自定义提交信息。
仓库根 `README.md` 与 `.nojekyll` 由仓库自己维护，不会被覆盖。

### 同步后仓库内容
```
index.html                 托管版控制台（GitHub Pages 站点入口）
README.md                  仓库说明（项目/功能/固件/使用方法）
SHA256SUMS.txt             全部文件校验和（每次同步自动重算）
.nojekyll                  关闭 Jekyll 处理（GitHub Pages）
docs/                      托管版说明、上线步骤、使用说明书、刷机指南
firmware/                  firmware.bin(v1.7) + flash_layout.txt
source/s3_fw/              固件完整 PlatformIO 源码（main.cpp、字体、uzlib、platformio.ini）
archive/local_wifi_ble_v1.7/   本地双通道版存档（WiFi 代理 + 蓝牙全功能版）
```

---

## 方法二：网页上传（只放页面，最快上线）

1. 新建 Public 仓库 `epaper-console`（同上，不勾 README）。
2. 在 Quick setup 页面点 **uploading an existing file**，把 `release\hosted\index.html` 拖进上传区
   （要让 `index.html` 位于仓库**根目录**；可同时上传 `README.md`），点 **Commit changes**。
3. **Settings → Pages**：Source = `Deploy from a branch`，Branch = `main` + `/ (root)` → **Save**，等 1～3 分钟。

> 网页上传只包含页面，不含固件与源码；后续更新需重新上传，或改用方法一。

---

## 方法三：Git 命令行手动推送（不使用脚本时）

仓库已初始化在 `github/epaper-console/`（含完整文件与首次提交）。设置远程并推送：
```bash
cd /c/Users/Administrator/Documents/esp8266/github/epaper-console
git remote add origin https://github.com/<你的用户名>/epaper-console.git
git push -u origin main
```
以后手动更新时，把改动文件拷入 `github/epaper-console/` 后 `git add -A && git commit -m "update" && git push`（或在项目根直接运行同步脚本）。

---

## 方法四（可选）：自定义域名

1. 仓库 **Settings → Pages → Custom domain**，填入域名（如 `console.example.com`）并保存。
2. 在域名 DNS 服务商添加 **CNAME** 记录：主机记录 `console` → 记录值 `<你的用户名>.github.io`。
3. DNS 生效后在 Pages 页面勾选 **Enforce HTTPS**。
4. 自定义域名是**新的 origin**，之前存的设备列表与蓝牙授权不通用，需要在新地址上重新点一次「搜索附近设备」。

---

## 常见问题与排障

| 现象 | 原因 | 处理 |
|---|---|---|
| 打开是 404 | Pages 未开启 / 分支目录选错 / 文件不在根目录 | 重查 Settings → Pages：Branch=`main`、目录=`/ (root)`；确认仓库根能看到 `index.html` |
| 页面顶部还会出现 WiFi/蓝牙切换或 WiFi 页签 | 打开的是旧版 `index.html`（旧版托管页） | 同步/上传最新 `release/hosted/index.html`（精简版页签为 总览/蓝牙/配置/课表） |
| 页面能开但一进就提示"检查代理/环境异常" | 打开的是本机 `http://` 地址而不是 GitHub Pages 地址 | 确认地址是 `https://<用户名>.github.io/epaper-console/` |
| 「搜索附近设备」点了没反应 / 报不支持 Web Bluetooth | 用了 iPhone Safari / 微信内置浏览器 / 非 HTTPS | 换 Android Chrome 或电脑 Chrome/Edge；确认地址是 `https://` |
| 搜不到 `ESP32S3-EPaper-XXXX` | 手机蓝牙没开 / 距离远 / 板子已被其它设备占用连接 | 开蓝牙与定位；距板子 10 米内；先断开其它已连手机/电脑（板子同一时间只接受 1 个蓝牙连接） |
| 连上后中文城市/课表又变成 `?` | 用了旧版页面 | 换最新 `release/hosted/index.html`（v1.6 起已修复 UTF-8 分包） |
| 同步脚本提示推送失败 | 仓库没建 / 名字或用户名不对 / 未完成授权 | 按提示确认 GitHub 上已建空仓库 `epaper-console`（Public），检查 `tools/github_config.json`，重新运行并在弹窗完成登录 |
| 手机/电脑打不开 `*.github.io`（超时、解析失败） | 部分网络对 github.io 访问不稳定 | 换手机流量或换 WiFi 重试；或改用下文 Cloudflare Pages |
| 手机浏览器能连但刷新后断开 | Web Bluetooth 的 GATT 连接随页面卸载断开（浏览器机制） | 页面会自动重连上次设备；也可点「连接蓝牙 / 连接所选设备」 |

---

## 备选：Cloudflare Pages（国内访问通常更稳）

同一份 `index.html` 原样可用：
1. 登录 <https://dash.cloudflare.com> → **Workers & Pages → Create → Pages → Upload assets**；
2. 项目名填 `epaper-console`，把 `release/hosted/index.html` 拖进去 → **Deploy site**；
3. 得到 `https://epaper-console.pages.dev/`，同样 HTTPS、同样蓝牙直连。

---

## 托管版的边界（重要）

- **托管版只有蓝牙通道**：HTTPS 页面不能请求局域网 `http://192.168.x.x`，所以没有 WiFi 扫描/配网入口；需要 WiFi 管理请用电脑本机代理版 `tools/start_ble_console.bat`（或存档 `archive/local_wifi_ble_v1.7/`）。
- **蓝牙约 10 米**（隔墙更短），同一时间板子只接受 1 个连接。
- **设备列表 / 备注 / 蓝牙授权只存在当前浏览器当前 origin 的 localStorage**，不上传服务器；换手机、换浏览器、换域名后需重新点一次「搜索附近设备」。
- 页面**不含 WiFi 密码、天气 Key**；仓库里也不要放 `data/wifi.cfg`、`weather.cfg` 等设备配置。
- GitHub Pages 免费额度：站点 ≤1 GB、每月 100 GB 流量；本页 38 KB，无需担心。

---

## 一句话流程

新建 Public 空仓库 `epaper-console` → 填 `tools/github_config.json` 的 `user` → 双击 `tools/sync_to_github.bat` →
Settings → Pages 选 `main / (root)` 保存 → 等 2 分钟 → `https://<用户名>.github.io/epaper-console/` →
Android Chrome 打开 → 搜索附近设备 → 连接 `ESP32S3-EPaper-XXXX`。以后改完再双击同步脚本即可。
