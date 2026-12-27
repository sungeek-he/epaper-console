# 用 GitHub Pages 上线控制台（详细步骤）

本目录的 `index.html` 是**单文件纯静态页面**（约 50 KB，无任何外部 JS/CSS/字体依赖），上传到 GitHub Pages 后即可得到
`https://<你的GitHub用户名>.github.io/epaper-console/` 这样的 HTTPS 地址。GitHub Pages 自动提供 HTTPS 证书，
而 Web Bluetooth 必须运行在 HTTPS 安全上下文里，所以正好满足要求。

> 手机（Android Chrome）或电脑（Chrome / Edge）打开该地址 → 页面自动识别为「托管版 · 蓝牙直连」→
> 点「搜索附近设备」→ 选 `ESP32S3-EPaper-XXXX` → 免配对码直接连接。多台板子按 MAC 尾 4 位区分，
> 可在「我的设备」里重命名备注。

---

## 0. 开始前确认

| 项目 | 要求 |
|---|---|
| GitHub 账号 | 已有即可；记住**登录用户名**（右上角头像 → 用户名，不是显示昵称） |
| 仓库可见性 | 必须 **Public**（免费账号的私有仓库不支持 Pages） |
| 上传的文件 | 只上传 `index.html`（`README.md` 可选，仅供仓库首页展示说明） |
| 浏览器 | 手机用 **Android Chrome**；电脑用 Chrome / Edge。**iPhone Safari 不支持 Web Bluetooth** |
| 不需要 | 不需要构建命令、不需要 Node、不需要服务器、不需要域名 |

---

## 方法一：网页上传（不用命令行，推荐首次使用）

### 第 1 步：新建仓库
1. 打开 <https://github.com> 并登录。
2. 点右上角 **＋** → **New repository**。
3. 填写：
   - **Repository name**：`epaper-console`
   - 选 **Public**
   - **不要**勾选 "Add a README file"（保持空仓库，后续上传最干净）
4. 点 **Create repository**。

### 第 2 步：上传文件
1. 新建完会看到 "Quick setup" 页面，点击蓝色链接 **uploading an existing file**。
2. 打开电脑上的 `release\hosted\` 文件夹，把 **`index.html`** 拖进网页的上传区域
   （也可把 `README.md` 一起拖进去；**不要**上传整个文件夹或 `GITHUB_PAGES.md`，要保证 `index.html` 在仓库根目录）。
3. 等文件列表显示 `index.html` 后，页面底部 "Commit changes" 填写 `add console page`，点绿色 **Commit changes**。

### 第 3 步：开启 GitHub Pages
1. 仓库顶部菜单 → **Settings**（设置）。
2. 左侧栏 → **Pages**。
3. **Build and deployment** 下：
   - **Source**：`Deploy from a branch`
   - **Branch**：`main` → 后面目录选 `/ (root)` → 点 **Save**。
4. 等待约 1～3 分钟，刷新本页，顶部会出现：
   `Your site is live at https://<你的用户名>.github.io/epaper-console/`
5. 点击 **Visit site**（或直接访问该地址）。

### 第 4 步：验证
1. 电脑 Chrome 打开 `https://<你的用户名>.github.io/epaper-console/`：
   - 应看到标题「ESP32S3-EPaper 统一控制台」；
   - 顶部**没有** WiFi/蓝牙切换开关（静态版只有蓝牙），标签显示「托管版 · 蓝牙直连」；
   - 页面下方「我的设备」→ 点 **搜索附近设备**。
2. 手机（Android，打开开发者选项位置服务后）用 Chrome 打开同一地址，点 **搜索附近设备**，
   弹窗里选择 `ESP32S3-EPaper-11C4`（尾号是板子 MAC 后 4 位，见固件 STATUS `NAME=`）→ 自动连接。
3. 连接成功后，「设备状态」应显示固件版本、IP、页面、天气等。

---

## 方法二：Git 命令行（适合后续频繁更新）

> 本机已安装 Git（`git version 2.55`）。Windows 下用 **Git Bash** 执行。首次推送会弹出 GitHub 登录窗口（Git Credential Manager），
> 在浏览器里点授权即可；若命令行要求输入密码，请用 **Personal Access Token** 代替账号密码（GitHub → Settings → Developer settings → Personal access tokens → Fine-grained tokens，勾选目标仓库 Contents 读写）。

### 首次推送
```bash
# 1) 先在 GitHub 网页新建空仓库 epaper-console（Public，不勾 README），得到仓库地址
mkdir -p ~/projects && cd ~/projects
git clone https://github.com/<你的用户名>/epaper-console.git
cd epaper-console

# 2) 复制页面与说明（把 hosted 的文件放到仓库根目录）
cp /c/Users/Administrator/Documents/esp8266/release/hosted/index.html .
cp /c/Users/Administrator/Documents/esp8266/release/hosted/README.md README.md

# 3) 提交并推送
git add index.html README.md
git commit -m "add epaper console page"
git push -u origin main
```
然后回到 GitHub 仓库 → **Settings → Pages** → Branch 选 `main` + `/ (root)` → **Save**，等 1～3 分钟。

### 以后更新（改了 index.html 后）
```bash
cp /c/Users/Administrator/Documents/esp8266/release/hosted/index.html ~/projects/epaper-console/index.html
cd ~/projects/epaper-console
git add index.html
git commit -m "update console page"
git push
```
约 1 分钟后生效；手机上需要**下拉刷新/关掉页面重开**才能拿到新版本（GitHub Pages 有几分钟 CDN 缓存）。

---

## 方法三（可选）：自定义域名

1. GitHub 仓库 → **Settings → Pages → Custom domain**，填入你的域名（如 `console.example.com`）并保存。
2. 到你域名的 DNS 服务商处添加一条 **CNAME** 记录：主机记录 `console` → 记录值 `<你的用户名>.github.io`。
3. 等 DNS 生效（几分钟到几小时），在 GitHub Pages 页面勾选 **Enforce HTTPS**。
4. 自定义域名等于**新的网站来源（origin）**，之前存好的设备列表和蓝牙授权不通用，需要在新地址上重新点一次「搜索附近设备」。

---

## 常见问题与排障

| 现象 | 原因 | 处理 |
|---|---|---|
| 打开是 404 | Pages 未开启 / 分支目录选错 / 文件不在根目录 | 重查 Settings → Pages：Branch=`main`、目录=`/ (root)`；确认仓库根能看到 `index.html` |
| 页面能开，但一进就提示"NO LINK / 检查代理"之类 | 上传的不是最新 `index.html` | 用 `release/hosted/index.html` 重新上传/推送 |
| 页面顶部还出现 WiFi/蓝牙切换开关 | 打开的是本机 `http://` 地址而不是 GitHub Pages 地址 | 确认地址是 `https://<用户名>.github.io/epaper-console/` |
| 「搜索附近设备」按钮点了没反应 / 报错 "Web Bluetooth is not supported" | 用了 iPhone Safari / 微信内置浏览器 / 非 HTTPS | 换 Android Chrome 或电脑 Chrome/Edge；确认地址是 `https://` |
| 页面打开但**看不到"搜索附近设备"按钮** | 手机浏览器版本旧，或页面被判断为代理模式 | 关掉重开；用 Chrome 最新版；确认用的是托管版地址 |
| 搜不到 `ESP32S3-EPaper-XXXX` | 手机蓝牙没开 / 距离远 / 板子已被另一台设备占用连接 | 开蓝牙与定位；距板子 10 米内；先断开其他已连手机/电脑（板子同一时间只接受 1 个蓝牙连接） |
| 连上后状态里中文又变成 `?`/乱码 | 用了旧版页面 | 换 `release/hosted/index.html`（v1.7，已修复 UTF-8 分包） |
| 手机/电脑上打不开 `*.github.io`（超时、解析失败） | 部分网络对 github.io 访问不稳定 | ① 换手机流量或换 WiFi 重试；② 改用下文 **Cloudflare Pages** 部署同一文件，得到 `*.pages.dev` 域名 |
| 电脑以前连过 8765 代理版，现在连这个地址显示不一致 | 这是两套页面：本机代理版可管 WiFi，托管版只能蓝牙 | 想管 WiFi 用电脑本机 `start_ble_console.bat`；出门在外/异地用托管版蓝牙直连 |

---

## 备选：Cloudflare Pages（国内访问通常更稳）

同一份 `index.html` 原样可用，步骤更短：
1. 注册/登录 <https://dash.cloudflare.com>；
2. 左侧 **Workers & Pages → Create → Pages → Upload assets**（直接上传）→ 项目名填 `epaper-console`；
3. 把 `release/hosted/` 文件夹拖进去（只放 `index.html` 即可）→ **Deploy site**；
4. 得到 `https://epaper-console.pages.dev/`，同样 HTTPS、同样蓝牙直连。

---

## 托管版的边界（重要）

- **托管版只有蓝牙通道**：页面在别人域名的 HTTPS 下无法访问你家里 `192.168.x.x` 的设备，所以 WiFi 扫描/重连/配网入口会自动隐藏。需要改 WiFi 配置时，回到电脑本机运行 `tools/start_ble_console.bat` 用 8765 代理版，或让设备自己保持联网。
- **蓝牙作用距离约 10 米**（隔墙更短），同一时间板子只接受 1 个连接；"异地控制多台设备"是指每台设备身边有人时用手机蓝牙直连，不是远程穿透。
- **设备列表 / 备注 / 蓝牙授权只存在当前浏览器当前 origin 的 localStorage**，不上传服务器；换手机、换浏览器、换域名（含换 GitHub 仓库名）都要重新点一次「搜索附近设备」。
- 页面里**不含任何 WiFi 密码、天气 Key**；这些配置在板子固件里。仓库里也不要上传 `data/wifi.cfg`、`weather.cfg` 等设备配置。
- GitHub Pages 免费额度：站点 ≤1 GB、每月 100 GB 流量；本页 50 KB，无需担心。

---

## 一句话流程

新建 Public 仓库 `epaper-console` → 上传 `hosted/index.html` → Settings → Pages 选 `main / (root)` 保存 →
等 2 分钟 → 得到 `https://<用户名>.github.io/epaper-console/` → Android Chrome 打开 → 搜索附近设备 → 连接 `ESP32S3-EPaper-XXXX`。
