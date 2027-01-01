// ============================================================
// 中文显示固件 (U8g2 直驱)
// ------------------------------------------------------------
// 默认(ssd1683): 预渲染图片方式 (原方案, 保留)
// 定义 U8G2_TEST:  U8g2 字体直接渲染到内存画布 + 自联网动态数据
//
// 当前 U8G2_TEST 分支:
//   - 首次启动 SoftAP 配网 (ESP32C3-EPaper -> 192.168.4.1)
//   - WiFi 凭证存 LittleFS, 之后上电自动连 WiFi
//   - NTP 对时 (UTC+8), 本地 nongli 库算农历/干支, 倒计时本地算
//   - STA 管理页: 浏览器打开设备 IP, 编辑课程表(/schedule.txt)、手动切页面(/view.cfg)
//   - 页面切换: 工作日 06:00-08:59 自动显示课表, 其余显示天气; 管理页可强制覆盖
//   - 黑画布: 网格/农历/忌/天气文字/分隔线
//   - 红画布: 日期/大号七段日期数字/倒计时/宜/进度条
//   - 不显示时钟; 每天 0 点跨天全刷一次, 刷完 hibernate 省电 (放弃局刷, 无残影)
//   - 中文字体: 参考 jcalendar_750C 的 u8g2 原生点阵方案(单遍直绘, 无合成加粗/缩放):
//     文泉驿点阵宋 14px(正文/标题) + wqy12(次要信息) + FreeSans Bold(大数字) + t0_16(英文数字符号)
//   - 留言区: 单行居中, x=158..381, 基线 y=38, 14px 黑色, 字距 1px
//     (内容取 /custom.txt 多行合并或默认常量, 硬性上限 14 字 + 按宽度硬截断并串口报告容量)
//   - 七段日期数字不紧缩 2.2x 放大居中; 右侧信息按参考项目混排
//   - 字体进 Flash(.irom.text.<name>), pgm_read 对齐安全读
// ============================================================
#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#define ENABLE_GxEPD2_GFX 1
#include <GxEPD2_3C.h>

using Panel = GxEPD2_420c_GDEY042Z98;
// ESP32-C3 SuperMini 接线: SCK=GPIO6 MOSI=GPIO7 CS1=GPIO10 DC=GPIO4 RST=GPIO5 BUSY=GPIO3
// (GPIO6/7/10 为 C3 FSPI 硬件引脚, CS2 悬空; 避开 GPIO2/8/9 strapping 与 GPIO20/21 串口)
static const uint8_t PIN_SCK=6, PIN_MOSI=7;
static const uint8_t EPD_CS=10, EPD_DC=4, EPD_RST=5, EPD_BUSY=3;
// page buffer 用 HEIGHT/4: 与 s3_min 点亮测试一致(9.2s 全刷稳定), C3 沿用
GxEPD2_3C<Panel, Panel::HEIGHT/4> display(Panel(EPD_CS,EPD_DC,EPD_RST,EPD_BUSY));

// ESP32 用硬件看门狗, 无需手动喂狗; 保留空宏避免大改调用点
#define system_soft_wdt_feed() ((void)0)

#include <Adafruit_GFX.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <WiFiClientSecure.h>
#include "lan_console.h"
#include <ArduinoJson.h>
#include <time.h>
#include <nongli.h>
#include "uzlib/uzlib.h"   // uzlib gzip 解压(和风 API 强制返回 gzip)

// 字库方案完整参考 jcalendar_750C: 中文一律用 u8g2 原生 1bpp 点阵字(单遍直绘, 不做合成加粗/缩放),
// 层次靠字号与颜色: 文泉驿点阵宋14px 正文 / wqy12 次要 / FreeSans Bold 数字 / t0_16 英文数字符号。
extern const uint8_t u8g2_font_wenquanyi_16[];
#define FONT_TEXT       u8g2_font_wenquanyi_16      // 中文正文/标题
#define FONT_SUB        u8g2_font_wqy12_t_gb2312    // 中文次要(农历/宜忌/周数/单位)
#define FONT_SMALL_EN   u8g2_font_fub14_tn          // 强调数字(倒计时天数)
#define FONT_WEATHER_EN u8g2_font_t0_16_tf          // 英文/数字/符号

static const int W = 400, H = 300;
// 画布按需分配: GFXcanvas1 全局对象会在构造时 malloc 4 个 buffer 共 ~32KB,
// 导致 setup 前堆只剩 384B, LittleFS.open() 申请 64B 即 OOM 重启。
// 改为指针, 只在绘制期间分配、画完立即释放, 让配网/WebServer/LittleFS 阶段堆充足。
//
// 关键修复(红色消失): 连续两次 new GFXcanvas1(400,300) 在 WiFi 连接后的碎片堆上,
// 第二次 15KB malloc 会失败 -> 红画布 buffer=null -> 底层 writeImage 跳过红色平面。
// 解决: 一次性 malloc 一整块连续内存, 切分给 4 个画布(每个用外部 buffer, 不自己 malloc)。
// ExtCanvas1: 用外部 buffer 的 GFXcanvas1 子类, buffer_owned=false 析构不释放。
class ExtCanvas1 : public GFXcanvas1 {
public:
  ExtCanvas1(uint16_t w, uint16_t h, uint8_t* buf)
    : GFXcanvas1(w, h, false) { buffer = buf; }
};
static GFXcanvas1* pCvBlack = nullptr;
static GFXcanvas1* pCvRed   = nullptr;
static GFXcanvas1* pSegCv   = nullptr;
#define cvBlack  (*pCvBlack)
#define cvRed    (*pCvRed)
#define segCv    (*pSegCv)
static U8G2_FOR_ADAFRUIT_GFX u8g2;

// ESP32-C3 内存充足(可用堆 ~340KB), 绘制期间无需关闭 WiFi, 也不再需要重启恢复网络
static bool apMode = false;   // 配网模式标志(提前定义, 供绘制路径判断)

// 只分配当前绘制实际需要的画布, 避免把堆压见底。
// withRed=true 分配红画布, withSeg=true 分配七段日期小画布。
// 一次性分配两块全屏画布 + 1块小画布, 避免碎片堆上分配失败。
static uint8_t* canvasPool = nullptr;
static const size_t SZ_FULL  = (size_t)(W/8) * H;         // 15000
// seg(天气页七段日期 160x42, 七段字高 42)
static const size_t SZ_SMALL = (size_t)((160+7)/8) * 42;  // 840
static const size_t SZ_POOL = SZ_FULL*2 + SZ_SMALL;  // 30840
// 开机时(WiFi 未连、堆最干净)一次性分配画布池并常驻, 避免连 WiFi 后堆碎片导致分配失败
static void initCanvasPool()
{
  if (!canvasPool) {
    // 重试3次: 堆碎片/后台任务偶发占用时第二次常能成功
    for (int attempt=0; attempt<3 && !canvasPool; attempt++) {
      canvasPool = (uint8_t*)malloc(SZ_POOL);
      if (!canvasPool) { delay(20); yield(); }
    }
    if (canvasPool) memset(canvasPool, 0xFF, SZ_POOL);
  }
}
static void allocCanvases(bool withRed=true, bool withSeg=false)
{
  initCanvasPool();   // 已常驻则秒返回
  if (canvasPool) {
    uint8_t* p = canvasPool;
    pCvBlack  = new ExtCanvas1(W, H, p);               p += SZ_FULL;
    pCvRed    = new ExtCanvas1(W, H, p);               p += SZ_FULL;
    uint8_t* small = p;
    if (withSeg && !pSegCv) pSegCv = new ExtCanvas1(160, 42, small);
  } else {
    Serial.printf("canvas pool ALLOC FAILED heap=%u\n", (unsigned)ESP.getFreeHeap());
  }
  Serial.printf("pool=%p heap=%u\n", canvasPool, (unsigned)ESP.getFreeHeap());
  Serial.flush();
}
static void freeCanvases()
{
  // 全屏画布 buffer 来自 canvasPool, 析构不释放; seg 的 buffer 也来自池, 只 delete 对象
  // 注意: canvasPool 改为开机(BLE 启动前)一次性分配并永久常驻, 不再随绘制释放:
  // BLE 启动后堆被 NimBLE 切碎, 释放后再 malloc 30KB 连续块会失败(实测 heap=58KB 仍失败),
  // 导致切页/刷新静默跳过、屏幕不动。常驻后 allocCanvases 必定成功。
  delete pCvBlack;  pCvBlack  = nullptr;
  delete pCvRed;    pCvRed    = nullptr;
  delete pSegCv;    pSegCv    = nullptr;
}

// ---------------- WiFi 配网 ----------------
struct WiFiCfg { char ssid[32]; char pass[64]; };
static WiFiCfg wifiCfg;
static const char* WIFI_CFG_PATH = "/wifi.cfg";
static WebServer server(80);
static DNSServer dnsServer;
static const byte DNS_PORT = 53;
static bool timeReady = false;
static int lastDrawDay = -1;        // 上次完整绘制的本地日期序号
static long lastFetchKey = -1;      // 上次联网取数的 日期+时段 序号(/lastfetch)
static uint32_t lastNtpTry = 0;

// ---------------- 课程表 / 页面切换 ----------------
static const int  SCH_MAX_ROWS = 10, SCH_COLS = 5;
static int schRows = 8;                         // 实际行数, 网页可增删
static const char* PERIODS_DEFAULT[SCH_MAX_ROWS] = {"第一节","第二节","第三节","第四节","午辅","第五节","第六节","第七节","第八节","第九节"};
static const char* HEAD_DEFAULT[6] = {"节次","一","二","三","四","五"};
static char PERIODS[SCH_MAX_ROWS][16];  // 节次列(可编辑)
static char HEAD[6][16];      // 星期表头(可编辑)
#define SCH_TITLE_DEFAULT "四(2)班 上学期课程表"
static char SCH_TITLE[40] = SCH_TITLE_DEFAULT;  // 课程表红字标题(可编辑)
static const char* SCHED_DEFAULT[8][5] = {
  {"道德法治","语文","数学","语文","数学"},
  {"数学","科学","语文","校本课程","语文"},
  {"语文","数学","道德法治","足球","劳动"},
  {"排球","综合实践","音乐","地方课程","美术"},
  {"数学","数学","单/双","语文","张暑昀"},
  {"科学","语文书法","外语","音乐","外语"},
  {"美术","信息科技","校本课程","语文","篮球"},
  {"做中学","AI普识","社团活动","体育活动","体育活动"},
};
static char sched[SCH_MAX_ROWS][SCH_COLS][16];  // 最多10节×5天, 每格最多15字节(5汉字)
static const char* SCHED_PATH = "/schedule.txt";
static const char* VIEW_PATH  = "/view.cfg";
// 图片页数据: 固定 400x300 三色位图, /image.bin = 黑平面15000B + 红平面15000B
// 1bpp 按行 MSB 优先(每行50B), 位 0=着墨(黑/红)、位 1=底色, 与 GFXcanvas1/GxEPD2 缓冲一致
static const char* IMAGE_PATH = "/image.bin";
static const char* IMAGE_TMP_PATH = "/image.tmp";
static const uint16_t IMG_W = 400, IMG_H = 300;
static const size_t IMG_PLANE = (size_t)(IMG_W/8) * IMG_H;   // 15000
static const size_t IMG_TOTAL = IMG_PLANE * 2;               // 30000

// ---------------- 天气配置 (和风天气) ----------------
// /weather.cfg 两行: 第一行 API Key, 第二行 城市名
// Host 内置用户专属域名; 城市名内置常见城市经纬度映射 (用户只需填 Key+城市)
struct WeatherCfg { char key[80]; char city[32]; };
static WeatherCfg weatherCfg;
static const char* WEATHER_CFG_PATH = "/weather.cfg";
static const char* QW_HOST = "mk6pgb9y5e.re.qweatherapi.com";

struct CityCoord { const char* name; const char* lat; const char* lon; };
// 常见城市经纬度 (和风 current 接口需要 lat/lon)
static const CityCoord CITY_COORDS[] = {
  {"昆明","25.0389","102.7183"}, {"北京","39.9042","116.4074"},
  {"上海","31.2304","121.4737"}, {"广州","23.1291","113.2644"},
  {"深圳","22.5431","114.0579"}, {"成都","30.5728","104.0668"},
  {"重庆","29.5630","106.5516"}, {"杭州","30.2741","120.1551"},
  {"南京","32.0603","118.7969"}, {"武汉","30.5928","114.3055"},
  {"西安","34.3416","108.9398"}, {"天津","39.3434","117.3616"},
  {"苏州","31.2989","120.5853"}, {"长沙","28.2282","112.9388"},
  {"郑州","34.7466","113.6254"}, {"青岛","36.0671","120.3826"},
  {"大理","25.6065","100.2676"}, {"曲靖","25.5013","103.7971"},
  {"玉溪","24.3500","102.5450"}, {"丽江","26.8721","100.2323"},
};
static const int CITY_COUNT = (int)(sizeof(CITY_COORDS)/sizeof(CITY_COORDS[0]));
static int findCityIndex(const char* name)
{
  for (int i=0; i<CITY_COUNT; i++)
    if (strstr(name, CITY_COORDS[i].name) || strstr(CITY_COORDS[i].name, name)) return i;
  return -1;
}

static void loadWeatherCfg()
{
  strncpy(weatherCfg.key, "", sizeof(weatherCfg.key)-1);
  strncpy(weatherCfg.city, "昆明", sizeof(weatherCfg.city)-1);
  File f = LittleFS.open(WEATHER_CFG_PATH, "r");
  if (!f) return;
  String l1 = f.readStringUntil('\n'); l1.trim();
  String l2 = f.readStringUntil('\n'); l2.trim();
  f.close();
  if (l1.length()) strncpy(weatherCfg.key, l1.c_str(), sizeof(weatherCfg.key)-1);
  if (l2.length()) strncpy(weatherCfg.city, l2.c_str(), sizeof(weatherCfg.city)-1);
}
static int  viewMode = 0;           // 0=自动时段 1=强制课表 2=强制天气 3=强制图片
static int  curPage  = -1;          // 0=天气日历 1=课程表 2=图片
static const char* pageName(int p) { return p==1 ? "课程表" : (p==2 ? "图片" : "天气日历"); }
static const char* viewLabel(int v) { return v==0 ? "自动时段" : (v==1 ? "课程表" : (v==2 ? "天气" : "图片")); }
static bool forceRedraw = false;    // 管理页操作后请求立即全刷
static volatile bool wifiReconnectReq = false;  // BLE/Web 触发立即重连 WiFi
static volatile uint32_t wifiReconnectReqAt = 0;
// ---- 独立全刷任务: 17 秒全刷期间主循环持续服务 Web/BLE ----
// 画布池与 GxEPD2 SPI 仅由 edpDrawTask 访问, 无并发冲突; 多次请求自动合并为最近一次
static portMUX_TYPE edpMux = portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t edpSem = nullptr;
static volatile bool edpPending = false;
static volatile bool edpBusy = false;
static uint32_t lastPoolRetry = 0;   // 画布池兜底重试计时
static struct tm edpReqTm;
static time_t edpReqNow = 0;
static int edpReqWant = 0;
static void requestDraw(int want, struct tm* ti, time_t now)
{
  taskENTER_CRITICAL(&edpMux);
  edpReqWant = want; edpReqTm = *ti; edpReqNow = now;
  edpPending = true;
  taskEXIT_CRITICAL(&edpMux);
  if (edpSem) xSemaphoreGive(edpSem);
}
static bool edpIsBusy() { return edpBusy || edpPending; }
static bool webServerActive = false;
static char deviceIp[16] = "0.0.0.0";   // 绘制前会关 WiFi, 提前缓存设备 IP
static const int SCH_START_H = 6, SCH_END_H = 8;   // 工作日 06:00-08:59 自动显示课表

static bool loadWiFiCfg()
{
  File f = LittleFS.open(WIFI_CFG_PATH, "r");
  if (!f || f.size() < sizeof(WiFiCfg)) return false;
  f.readBytes((char*)&wifiCfg, sizeof(WiFiCfg));
  f.close();
  return wifiCfg.ssid[0] != 0;
}

static void saveWiFiCfg(const String& ssid, const String& pass)
{
  memset(&wifiCfg, 0, sizeof(wifiCfg));
  strncpy(wifiCfg.ssid, ssid.c_str(), sizeof(wifiCfg.ssid)-1);
  strncpy(wifiCfg.pass, pass.c_str(), sizeof(wifiCfg.pass)-1);
  File f = LittleFS.open(WIFI_CFG_PATH, "w");
  if (f) {
    f.write((const uint8_t*)&wifiCfg, sizeof(wifiCfg));
    f.close();
  }
}

static String htmlEscape(const String& s)
{
  String out;
  out.reserve(s.length() + 16);
  for (unsigned int i=0; i<s.length(); i++) {
    char c = s.charAt(i);
    switch (c) {
      case '&':  out += "&amp;";  break;
      case '<':  out += "&lt;";   break;
      case '>':  out += "&gt;";   break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;";  break;
      default:   out += c;
    }
  }
  return out;
}

struct ScanNet { String ssid; int rssi; bool enc; };
static ScanNet scanNets[12];
static int scanCount = 0;
static bool scanPending = false;
static bool bleScanPending = false;

// 从 scanNetworks()/scanComplete() 的返回值收集结果 (本函数不发起扫描)
static void collectScanResults(int n)
{
  scanCount = 0;
  if (n > 0) {
    for (int i=0; i<n && scanCount<12; i++) {
      String ssid = WiFi.SSID(i);
      if (ssid.length() == 0) continue;
      bool dup = false;
      for (int k=0; k<scanCount; k++) if (scanNets[k].ssid == ssid) { dup = true; break; }
      if (dup) continue;
      scanNets[scanCount].ssid = ssid;
      scanNets[scanCount].rssi = WiFi.RSSI(i);
      scanNets[scanCount].enc  = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
      scanCount++;
    }
  }
  for (int i=0; i<scanCount; i++) for (int j=i+1; j<scanCount; j++) {
    if (scanNets[j].rssi > scanNets[i].rssi) {
      ScanNet t = scanNets[i]; scanNets[i] = scanNets[j]; scanNets[j] = t;
    }
  }
  WiFi.scanDelete();
}

static void beginHtml();            // 前置声明(定义在管理页区)
static bool saveWeatherCache(time_t stamp); // 前置声明(定义在天气缓存区)
static void handleCmdApi();          // 前置声明(定义在 BLE 命令处理之后)
static void handleScanJson();        // WiFi 扫描 JSON 接口(控制台 WiFi 通道使用)
static char custText[64];           // 前置声明(定义在留言区)
static const char* FW_VER = "v2.3";  // 固件版本(设备状态页显示); v2.3: BLE 图片直传(WriteNR + MTU + IMGBEGIN/IMGEND)
static String bleDevName = "ESP32C3-EPaper";   // 蓝牙广播名(实际带 MAC 后 4 位, bleInit 中生成)

// 天气数据结构(上移到此处, 供配网主页的天气数据输入框与联网取数共用)
struct WeatherNow {
  int temp = 13, feels = 10, humidity = 39, wind = 3, aqi = 24;
  char text[16] = "晴";
  char city[32] = "昆明";
  char aqiText[16] = "优";
  char moon[16] = "亏凸月";
  char yi[40] = "祭祀 祈福 开市";
  char ji[40] = "求医 出行 剃头";
};
static WeatherNow wnow;

// 配网向导: 只保留 1. WiFi + 2. 和风天气(可选); 课程表/留言交给在线控制台
static void handleRoot()
{
  beginHtml();
  server.sendContent("<div class='head'><h2>配网向导</h2><p>分两步：连 WiFi → 保存重启</p></div>");
  server.sendContent("<div class='stepper'><div></div><div></div></div>");
  server.sendContent("<form action='/setup/save' method='POST'>");

  // ---- 1. 选择 WiFi ----
  server.sendContent("<div class='card'><h3>1. 选择 WiFi</h3>");
  if (scanCount > 0) {
    for (int i=0; i<scanCount; i++) {
      String safe = htmlEscape(scanNets[i].ssid);
      server.sendContent("<label class='opt'><input type='radio' name='ssid' value='");
      server.sendContent(safe);
      server.sendContent("'");
      if (wifiCfg.ssid[0] && scanNets[i].ssid == String(wifiCfg.ssid)) server.sendContent(" checked");
      server.sendContent("><span>");
      server.sendContent(safe);
      server.sendContent("</span><span class='sig'>");
      server.sendContent(String(scanNets[i].rssi));
      server.sendContent(" dBm · ");
      server.sendContent(scanNets[i].enc ? "加密" : "开放");
      server.sendContent("</span></label>");
    }
  } else {
    server.sendContent("<p class='hint' style='margin-top:0'>没有扫描到 WiFi，请在下方手动输入名称（区分大小写），或点“重新扫描”。</p>");
  }
  server.sendContent("<a class='btn small ghost' href='/rescan' style='margin-top:4px'>重新扫描</a>");
  server.sendContent("<div class='field'><span>WiFi 名称（可手动输入；填写时优先于上方选择）</span>"
                     "<input name='ssid_manual' maxlength='63' autocapitalize='off' autocomplete='off'></div>");
  server.sendContent("<div class='field'><span>WiFi 密码（开放网络留空）</span>"
                     "<input name='pass' type='password' maxlength='63'></div>");
  if (wifiCfg.ssid[0]) {
    server.sendContent("<p class='hint'>已保存：");
    server.sendContent(htmlEscape(wifiCfg.ssid));
    server.sendContent("</p>");
  }
  server.sendContent("</div>");

  // ---- 2. 和风天气(可选) ----
  server.sendContent("<div class='card'><h3>2. 和风天气（可选）</h3>");
  server.sendContent("<div class='field'><span>API Key</span>"
                     "<input name='key' maxlength='79' autocomplete='off' placeholder='");
  server.sendContent(weatherCfg.key[0] ? "已保存 Key：留空沿用，填写则更新" : "可留空，稍后在在线控制台填写");
  server.sendContent("'></div>");
  server.sendContent("<div class='field'><span>城市</span><input name='city' maxlength='31' value='");
  if (weatherCfg.city[0]) server.sendContent(htmlEscape(weatherCfg.city));
  server.sendContent("'></div>");
  server.sendContent("<p class='hint'>支持昆明 / 北京 / 上海 / 广州 / 深圳 / 成都 / 重庆 / 杭州 / 南京 / 武汉 等 20 个城市；留空沿用当前配置。</p></div>");

  server.sendContent("<button class='btn primary' type='submit' style='margin-top:2px'>保存并重启</button>");
  server.sendContent("</form>");
  server.sendContent("<p class='hint' style='text-align:center'>课程表、留言等设置请在联网后通过在线控制台修改。</p>");
  server.sendContent("");
}

static void handleRescan()
{
  // 异步扫描: 立即返回, 结果在 loop() 里轮询 scanComplete(), 避免同步扫描阻塞/干扰 AP
  if (!scanPending) {
    WiFi.scanNetworks(true);   // true = async
    scanPending = true;
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html; charset=utf-8",
    "<!doctype html><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<meta http-equiv='refresh' content='3;url=/'>"
    "<body style='font-family:sans-serif;background:#f7f9fc;color:#1c2430;padding:24px'>"
    "<h2>正在扫描 WiFi...</h2><p>3 秒后自动返回配网向导</p></body>");
}

// 配网向导保存: 保存 WiFi + 可选的和风天气(留空沿用当前配置), 然后重启
static void handleSetupSave()
{
  // 1) WiFi: 手动输入优先, 否则用扫描单选
  String ssid = server.hasArg("ssid_manual") ? server.arg("ssid_manual") : "";
  ssid.trim();
  if (ssid.length() == 0 && server.hasArg("ssid")) ssid = server.arg("ssid");
  ssid.trim();
  String pass = server.hasArg("pass") ? server.arg("pass") : "";

  // 2) 天气 Key + 城市(均可选)
  String key  = server.hasArg("key")  ? server.arg("key")  : "";
  String city = server.hasArg("city") ? server.arg("city") : "";
  key.trim(); city.trim();

  // WiFi 名称为空: 不写任何配置, 直接提示
  if (ssid.length() == 0) {
    beginHtml();
    server.sendContent("<div class='card'><h2 class='err'>WiFi 名称为空</h2>"
                       "<p>请返回填写，或选择扫描到的网络。</p>"
                       "<a class='btn' href='/'>返回配网向导</a></div>");
    server.sendContent("");
    return;
  }

  // 3) WiFi 落盘
  saveWiFiCfg(ssid, pass);

  // 4) 天气配置(可选): 只更新非空项, 留空沿用已保存配置
  if (key.length() || city.length()) {
    if (key.length()) { strncpy(weatherCfg.key, key.c_str(), sizeof(weatherCfg.key)-1); weatherCfg.key[sizeof(weatherCfg.key)-1] = 0; }
    if (city.length()) { strncpy(weatherCfg.city, city.c_str(), sizeof(weatherCfg.city)-1); weatherCfg.city[sizeof(weatherCfg.city)-1] = 0; }
    File f = LittleFS.open(WEATHER_CFG_PATH, "w");
    if (f) { f.println(weatherCfg.key); f.println(weatherCfg.city); f.close(); }
  }

  // 清除标志迫使下次开机重新联网取数并重绘
  LittleFS.remove("/manual.flag");
  LittleFS.remove("/draw.flag");

  // 5) 保存后提示页(配网完成反馈)
  beginHtml();
  server.sendContent("<div class='card'><div class='done'>"
    "<div class='check'><svg width='28' height='28' viewBox='0 0 24 24' fill='none' stroke='#22c55e' stroke-width='2.4' "
    "stroke-linecap='round' stroke-linejoin='round'><path d='M5 12.5l4.2 4.2L19 7'/></svg></div>"
    "<h2>已保存，设备正在重启…</h2>"
    "<p>WiFi：<b>");
  server.sendContent(htmlEscape(wifiCfg.ssid));
  server.sendContent("</b> · 设备会自动连接并重新取数、全刷屏幕</p>");
  server.sendContent("<div class='steps'>"
    "<div class='step'><span class='no'>1</span><span>手机连回同一 WiFi「");
  server.sendContent(htmlEscape(wifiCfg.ssid));
  server.sendContent("」，等待约 20–40 秒</span></div>"
    "<div class='step'><span class='no'>2</span><span>手机连回同一 WiFi 后，用任意浏览器打开设备 IP（路由器设备列表可查），进入状态页后点「局域网完整控制台」</span></div>"
    "<div class='step'><span class='no'>3</span><span>日常控制：手机蓝牙打开在线控制台，连接 <b>");
  server.sendContent(htmlEscape(bleDevName));
  server.sendContent("</b></span></div></div>"
    "<p class='hint' style='margin-top:12px'>若配网失败：重启设备后再次连接热点 ESP32C3-EPaper 重试。</p>"
    "</div></div>");
  server.sendContent("");
  delay(900);
  ESP.restart();
}

// ---------------- 课程表表头 LittleFS 存储 ----------------
// /head.cfg: 第1行=8个节次名(|分隔), 第2行=6个表头(|分隔), 第3行=课程表红字标题
static const char* HEAD_PATH = "/head.cfg";
static void loadHeadCfg()
{
  for (int i=0;i<SCH_MAX_ROWS;i++) PERIODS[i][0] = 0;
  for (int i=0;i<SCH_MAX_ROWS;i++) strncpy(PERIODS[i], PERIODS_DEFAULT[i], sizeof(PERIODS[i])-1);
  for (int i=0;i<6;i++) strncpy(HEAD[i], HEAD_DEFAULT[i], sizeof(HEAD[i])-1);
  strncpy(SCH_TITLE, SCH_TITLE_DEFAULT, sizeof(SCH_TITLE)-1);
  File f = LittleFS.open(HEAD_PATH, "r");
  if (!f) return;
  int r=0;
  String line1 = f.readStringUntil('\n'); line1.trim();
  int start=0;
  while (r<schRows) {
    int bar = line1.indexOf('|', start);
    String cell = (bar<0) ? line1.substring(start) : line1.substring(start,bar);
    cell.trim();
    if (cell.length()) { strncpy(PERIODS[r], cell.c_str(), sizeof(PERIODS[r])-1); PERIODS[r][sizeof(PERIODS[r])-1] = 0; }
    else PERIODS[r][0] = 0;
    if (bar<0) break;
    start = bar+1; r++;
  }
  String line2 = f.readStringUntil('\n'); line2.trim();
  start=0;
  for (int c=0;c<6;c++) {
    int bar = line2.indexOf('|', start);
    String cell = (bar<0) ? line2.substring(start) : line2.substring(start,bar);
    cell.trim();
    if (cell.length()) { strncpy(HEAD[c], cell.c_str(), sizeof(HEAD[c])-1); HEAD[c][sizeof(HEAD[c])-1] = 0; }
    else HEAD[c][0] = 0;
    if (bar<0) break;
    start = bar+1;
  }
  String line3 = f.readStringUntil('\n'); line3.trim();
  if (line3.length()) strncpy(SCH_TITLE, line3.c_str(), sizeof(SCH_TITLE)-1);
  f.close();
}

// 表头落盘: Web 与 BLE 共用, 避免两套逻辑分叉
static void saveHeadFiles()
{
  File f = LittleFS.open(HEAD_PATH, "w");
  if (!f) return;
  for (int r=0;r<schRows;r++) {
    if (r) f.print('|');
    f.print(PERIODS[r]);
  }
  f.print('\n');
  for (int c=0;c<6;c++) {
    if (c) f.print('|');
    f.print(HEAD[c]);
  }
  f.print('\n');
  f.print(SCH_TITLE); f.print('\n');
  f.close();
}
// ---------------- 课程表 LittleFS 存储 ----------------
// 格式: 第一行 ROWS=n, 之后每行一节, 5 个科目用 '|' 分隔; 兼容旧版无 ROWS 行
static void parseSchLine(const String& line, int r)
{
  int c = 0, start = 0;
  while (c < SCH_COLS) {
    int bar = line.indexOf('|', start);
    String cell = (bar < 0) ? line.substring(start) : line.substring(start, bar);
    cell.trim();
    char* d = sched[r][c];
    // 空段也要清掉: 否则整行留空/某格被清除后, 重载会残留默认课表或旧值
    if (cell.length()) { strncpy(d, cell.c_str(), sizeof(sched[r][c])-1); d[sizeof(sched[r][c])-1] = 0; }
    else d[0] = 0;
    if (bar < 0) break;
    start = bar + 1; c++;
  }
}
static void loadSchedule()
{
  schRows = 8;
  for (int r=0; r<SCH_MAX_ROWS; r++)
    for (int c=0; c<SCH_COLS; c++)
      sched[r][c][0] = 0;
  for (int r=0; r<8; r++)
    for (int c=0; c<SCH_COLS; c++)
      strncpy(sched[r][c], SCHED_DEFAULT[r][c], sizeof(sched[r][c])-1);

  File f = LittleFS.open(SCHED_PATH, "r");
  if (!f) return;
  String first = f.readStringUntil('\n'); first.trim();
  int r = 0;
  if (first.startsWith("ROWS=")) {
    int n = first.substring(5).toInt();
    if (n >= 1 && n <= SCH_MAX_ROWS) schRows = n;
  } else {
    parseSchLine(first, r++);   // 旧格式: 第一行即第1节
  }
  while (f.available() && r < schRows) parseSchLine(f.readStringUntil('\n'), r++);
  f.close();
}

// 课程表落盘: Web 与 BLE 共用
static void saveScheduleFiles()
{
  File f = LittleFS.open(SCHED_PATH, "w");
  if (f) {
    f.printf("ROWS=%d\n", schRows);
    for (int r=0; r<schRows; r++) {
      for (int c=0; c<SCH_COLS; c++) {
        if (c) f.print('|');
        f.print(sched[r][c]);
      }
      f.print('\n');
    }
    f.close();
  }
}
static void loadViewCfg()
{
  File f = LittleFS.open(VIEW_PATH, "r");
  if (!f) return;
  int v = f.readStringUntil('\n').toInt();
  f.close();
  if (v >= 0 && v <= 3) viewMode = v;
}

static void saveViewCfg()
{
  File f = LittleFS.open(VIEW_PATH, "w");
  if (f) { f.println(viewMode); f.close(); }
}

// 自动时段: 工作日 06:00-08:59 显示课表, 其余显示天气
static int desiredPage(struct tm* ti)
{
  if (viewMode == 1) return 1;
  if (viewMode == 2) return 0;
  if (viewMode == 3) return 2;
  int wd = ti->tm_wday;   // 0=周日
  if (wd >= 1 && wd <= 5 &&
      ((ti->tm_hour >= SCH_START_H && ti->tm_hour <= SCH_END_H) ||
       (ti->tm_hour >= 19 && ti->tm_hour <= 21))) return 1;
  return 0;
}

static const char PAGE_CSS[] =
  "*{box-sizing:border-box}"
  "body{margin:0 auto;padding:14px;max-width:460px;background:#f7f9fc;color:#1c2430;"
  "font-family:-apple-system,'Segoe UI','Microsoft YaHei','PingFang SC',sans-serif;font-size:14px;line-height:1.5}"
  "h2{margin:0 0 4px;font-size:18px;font-weight:600}"
  "h3{margin:0 0 8px;font-size:14px;font-weight:600}"
  "p{margin:6px 0}"
  ".head{padding:2px 2px 12px}.head p{margin:2px 0 0;font-size:12px;color:#5b6776}"
  ".card{background:#fff;border:1px solid #e3e8ef;border-radius:12px;padding:12px;margin-bottom:10px}"
  ".online{display:inline-flex;align-items:center;gap:6px;font-size:12px;font-weight:600;color:#15803d;"
  "background:#e9f9ee;border:1px solid #b9ebc9;border-radius:999px;padding:3px 9px}"
  ".online i{width:7px;height:7px;border-radius:50%;background:#22c55e;display:inline-block}"
  ".kv{display:flex;justify-content:space-between;gap:10px;padding:7px 0;border-top:1px solid #eef1f5;font-size:13px}"
  ".kv:first-of-type{border-top:0}.kv span:first-child{color:#5b6776}"
  ".kv span:last-child{font-weight:600;text-align:right;word-break:break-all}"
  ".mono{font-family:ui-monospace,Consolas,monospace;font-size:12px}"
  ".btn{display:flex;align-items:center;justify-content:center;width:100%;height:42px;border-radius:10px;"
  "border:1px solid #d5dbe4;background:#fff;color:#1c2430;font-size:13px;font-weight:600;margin-top:8px;"
  "text-decoration:none;cursor:pointer}"
  ".btn.primary{background:#2563eb;border-color:#2563eb;color:#fff}"
  ".btn.danger{background:#fff;border-color:#f0b4b4;color:#c62828}"
  ".btn.ghost{background:#f4f6f9;border-color:#e3e8ef}"
  ".btn.small{height:34px;font-size:12px;margin-top:0}"
  ".btnrow{display:flex;gap:8px}.btnrow .btn{margin-top:0;flex:1}"
  ".hint{margin:8px 0 0;font-size:11px;color:#6b7684;line-height:1.55}.hint a{color:#2563eb}"
  ".console{border-color:#bfd4fb;background:#f5f9ff}.console h3{color:#1d4ed8}"
  ".lan{border-color:#b7e4c7;background:#f3fbf5}.lan h3{color:#166534}.lan .url{margin-top:8px;font-size:11px;color:#15803d;word-break:break-all}"
  ".console .url{margin-top:8px;font-size:11px;color:#1d4ed8;word-break:break-all}"
  ".warn{border-color:#f3dfb5;background:#fffaf0}.warn h3{color:#8a5a00}"
  ".foot{padding:4px 4px 0;font-size:11px;color:#7a8694;line-height:1.6}"
  "label.opt{display:flex;align-items:center;gap:8px;padding:9px 10px;border:1px solid #e3e8ef;"
  "border-radius:10px;margin-bottom:6px;font-size:13px}"
  "label.opt input{accent-color:#2563eb;margin:0}"
  "label.opt .sig{margin-left:auto;font-size:11px;color:#6b7684}"
  ".field{margin-top:8px}.field span{display:block;font-size:12px;color:#5b6776;margin-bottom:4px}"
  "input:not([type=radio]){width:100%;height:40px;border:1px solid #d5dbe4;border-radius:10px;padding:0 10px;"
  "font-size:13px;background:#fff}"
  ".stepper{display:flex;gap:6px;margin-bottom:10px}.stepper div{flex:1;height:4px;border-radius:2px;background:#2563eb}"
  ".done{display:flex;flex-direction:column;align-items:center;text-align:center;padding:18px 6px 6px}"
  ".check{width:56px;height:56px;border-radius:50%;background:#e9f9ee;border:1px solid #b9ebc9;"
  "display:flex;align-items:center;justify-content:center;margin-bottom:12px}"
  ".done h2{margin:0 0 6px;font-size:17px}.done p{margin:0;font-size:12px;color:#5b6776;line-height:1.6}"
  ".steps{text-align:left;margin-top:12px;width:100%}"
  ".step{display:flex;gap:8px;padding:7px 0;font-size:12px;line-height:1.55;color:#34404e}"
  ".step .no{flex:0 0 18px;height:18px;border-radius:50%;background:#eef2f8;color:#2563eb;font-size:11px;"
  "font-weight:600;display:inline-flex;align-items:center;justify-content:center;margin-top:1px}"
  ".err{color:#c62828}";

// ---------------- STA 管理页 ----------------
// 分块发送, 避免大 String 拼接(堆仅剩 ~2KB, 必须碎片最小化)
static void beginHtml()
{
  server.sendHeader("Connection", "close");
  // 禁用浏览器缓存: 否则重连热点后手机/电脑可能展示旧版页面
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  server.sendHeader("Pragma", "no-cache");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html; charset=utf-8", "");
  server.sendContent("<!doctype html><meta charset='utf-8'>"
    "<meta http-equiv='Cache-Control' content='no-store'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>ESP32-C3 墨水屏</title><style>");
  server.sendContent(PAGE_CSS);
  server.sendContent("</style>");
}

static void handleManageRoot()
{
  beginHtml();
  server.sendContent("<div class='head'><h2>ESP32-C3 墨水屏</h2><p>设备状态 · 仅当前局域网可访问</p></div>");

  // ---- 状态卡 ----
  server.sendContent("<div class='card'><span class='online'><i></i>设备在线</span>");
  server.sendContent("<div class='kv'><span>当前显示</span><span>");
  server.sendContent(pageName(curPage));
  server.sendContent("</span></div><div class='kv'><span>显示模式</span><span>");
  server.sendContent(viewLabel(viewMode));
  server.sendContent("</span></div><div class='kv'><span>WiFi</span><span>");
  if (wifiCfg.ssid[0]) {
    server.sendContent(htmlEscape(wifiCfg.ssid));
    if (WiFi.status() == WL_CONNECTED) {
      server.sendContent(" · ");
      server.sendContent(String((int)WiFi.RSSI()));
      server.sendContent(" dBm");
    } else {
      server.sendContent(" · 未连接");
    }
  } else {
    server.sendContent("未配置");
  }
  server.sendContent("</span></div><div class='kv'><span>设备 IP</span><span class='mono'>");
  server.sendContent(WiFi.localIP().toString());
  server.sendContent("</span></div><div class='kv'><span>蓝牙名</span><span class='mono'>");
  server.sendContent(htmlEscape(bleDevName));
  server.sendContent("</span></div><div class='kv'><span>固件版本</span><span>");
  server.sendContent(FW_VER);
  server.sendContent("</span></div></div>");

  // ---- 快捷操作 ----
  server.sendContent("<div class='card'><h3>快捷操作</h3>"
    "<div class='btnrow'>"
    "<a class='btn small' href='/view?m=2'>切到天气页</a>"
    "<a class='btn small' href='/view?m=1'>切到课表页</a>"
    "<a class='btn small' href='/view?m=3'>切到图片页</a>"
    "</div>"
    "<a class='btn small ghost' style='margin-top:8px' href='/refresh'>立即刷新并重新取数</a>"
    "<p class='hint'>刷新会重启设备重新联网取数，全刷约 20–40 秒。</p></div>");

  // ---- 局域网完整控制台入口(任意手机浏览器, 无需蓝牙) ----
  server.sendContent("<div class='card lan'><h3>局域网完整控制台 · 任意浏览器</h3>"
    "<p class='hint' style='margin-top:0;color:#34404e'>改课表、改天气 Key / 城市、<b>上传图片</b>、留言、换 WiFi；手机与设备连同一 WiFi 即可，<b>不需要蓝牙</b>。</p>"
    "<a class='btn primary' href='/console'>打开局域网控制台</a>"
    "<div class='url'>http://");
  server.sendContent(WiFi.localIP().toString());
  server.sendContent("/console</div>"
    "<p class='hint'>iPhone Safari、安卓自带浏览器、微信内置浏览器都能用；其他手机用上面的地址打开。</p></div>");

  // ---- 在线控制台入口 ----
  server.sendContent("<div class='card console'><h3>手机控制台 · 蓝牙直连</h3>"
    "<p class='hint' style='margin-top:0;color:#34404e'>改课表、改天气 Key / 城市、切页、刷新；支持多台设备。</p>"
    "<a class='btn primary' href='https://sungeek-he.github.io/epaper-console/' target='_blank' rel='noopener'>打开在线控制台</a>"
    "<div class='url'>https://sungeek-he.github.io/epaper-console/</div>"
    "<p class='hint'>仅支持 Web Bluetooth 的浏览器（Android Chrome / 电脑 Chrome / Edge），距设备约 10 米内；浏览器不支持蓝牙时请用上方局域网控制台。</p></div>");

  // ---- 重新配网 ----
  server.sendContent("<div class='card warn'><h3>更换 WiFi / 重新配网</h3>"
    "<p class='hint' style='margin-top:0'>会清除已保存的 WiFi 并重启，手机连接热点 <b>ESP32C3-EPaper</b> 后访问 192.168.4.1 配置。</p>"
    "<a class='btn danger' href='/reconfig' onclick=\"return confirm('确定重新配网？设备将清除已保存的 WiFi、重启并打开热点 ESP32C3-EPaper')\">重新配网…</a></div>");

  server.sendContent("<div class='foot'>课表、天气、图片与 WiFi 设置在「局域网完整控制台」中修改（蓝牙在线控制台可改课表/天气/切页）；本页保留状态、快捷操作与入口。</div>");
  server.sendContent("");
}

// 局域网完整控制台: 任意手机/电脑浏览器直连, 数据接口为 /cmd 与 /scan.json
static void handleLanConsole()
{
  server.sendHeader("Connection", "close");
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  server.sendHeader("Pragma", "no-cache");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html; charset=utf-8", "");
  uint8_t buf[1024];
  size_t off = 0;
  while (off < LAN_CONSOLE_HTML_LEN) {
    size_t n = LAN_CONSOLE_HTML_LEN - off;
    if (n > sizeof(buf)) n = sizeof(buf);
    memcpy_P(buf, LAN_CONSOLE_HTML + off, n);
    server.sendContent((const char*)buf, n);
    off += n;
  }
  server.sendContent("");
}

// ---------------- 图片页上传接口: POST /api/image (multipart, 字段名 img, 30000 字节) ----------------
// 浏览器端把图片转成 400x300 三色点阵后上传; 设备边收边写 /image.tmp, 收齐校验大小后替换 /image.bin
static File imgUpFile;
static bool imgUpActive = false, imgUpOk = false;
static size_t imgUpBytes = 0;

static void handleImageUploadStream()
{
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    if (imgUpActive) { imgUpOk = false; return; }   // 只接受一个文件字段
    imgUpActive = true; imgUpOk = false; imgUpBytes = 0;
    LittleFS.remove(IMAGE_TMP_PATH);
    imgUpFile = LittleFS.open(IMAGE_TMP_PATH, "w");
    imgUpOk = (bool)imgUpFile;
    Serial.printf("image upload start: %s\n", up.filename.c_str()); Serial.flush();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (imgUpOk && imgUpFile) {
      if (imgUpBytes + up.currentSize <= IMG_TOTAL) {
        size_t w = imgUpFile.write(up.buf, up.currentSize);
        if (w == up.currentSize) imgUpBytes += w; else imgUpOk = false;
      } else imgUpOk = false;   // 超过 30KB 直接作废, 不写多余数据
    }
  } else if (up.status == UPLOAD_FILE_END) {
    if (imgUpFile) imgUpFile.close();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (imgUpFile) imgUpFile.close();
    imgUpOk = false; imgUpActive = false;
    LittleFS.remove(IMAGE_TMP_PATH);
  }
}

static void handleImageUploadDone()
{
  bool ok = imgUpActive && imgUpOk && imgUpBytes == IMG_TOTAL;
  if (imgUpFile) imgUpFile.close();
  if (ok) {
    LittleFS.remove(IMAGE_PATH);
    ok = LittleFS.rename(IMAGE_TMP_PATH, IMAGE_PATH);
  }
  if (ok) {
    File chk = LittleFS.open(IMAGE_PATH, "r");
    ok = chk && chk.size() == IMG_TOTAL;
    if (chk) chk.close();
  }
  if (!ok) LittleFS.remove(IMAGE_TMP_PATH);
  Serial.printf("image upload done ok=%d bytes=%u\n", (int)ok, (unsigned)imgUpBytes); Serial.flush();
  imgUpActive = false; imgUpOk = false;
  server.sendHeader("Cache-Control", "no-store");
  if (ok) {
    viewMode = 3; saveViewCfg(); forceRedraw = true;   // 上传成功自动切到图片页并全刷
    server.send(200, "application/json; charset=utf-8", "{\"ok\":true,\"size\":30000,\"view\":3}");
  } else {
    server.send(400, "application/json; charset=utf-8", "{\"ok\":false,\"err\":\"image must be 30000 bytes\"}");
  }
}

static void handleView()
{
  if (server.hasArg("m")) {
    int m = server.arg("m").toInt();
    if (m >= 0 && m <= 3) { viewMode = m; saveViewCfg(); forceRedraw = true; }
  }
  server.sendHeader("Location", "/"); server.send(303);
}

static void handleRefresh()
{
  // 重启后堆最干净, 保证画布池一次分配成功, 避免运行期碎片导致刷新无效
  beginHtml();
  server.sendContent("<div class='card'><h2>正在刷新屏幕...</h2><p>设备重启后重新取数并全刷，约 20–40 秒。</p></div>");
  server.sendContent("");
  delay(300);
  ESP.restart();
}

// 重新配网: 删除 WiFi 凭证后重启进 AP 模式
static void handleReconfig()
{
  LittleFS.remove(WIFI_CFG_PATH);
  beginHtml();
  server.sendContent("<div class='card'><h2>已进入重新配网流程</h2>"
    "<p>设备正在重启并打开热点 <b>ESP32C3-EPaper</b>，请用手机连接该热点后访问 <b>192.168.4.1</b> 完成配网。</p></div>");
  server.sendContent("");
  delay(600);
  ESP.restart();
}

static String jsonEscape(const String& s)
{
  String o;
  o.reserve(s.length() + 8);
  for (unsigned int i=0; i<s.length(); i++) {
    unsigned char c = (unsigned char)s[i];
    if (c=='"' || c=='\\') { o += '\\'; o += (char)c; }
    else if (c=='\n') o += "\\n";
    else if (c=='\r') o += "\\r";
    else if (c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", (unsigned)c); o += b; }
    else o += (char)c;
  }
  return o;
}

// 管理页 WiFi 扫描接口: /scan.json?start=1 发起扫描, 之后轮询 /scan.json 取结果
// 修复: 旧 BLE 扫描误用被动模式 0ms/信道 导致扫不到任何 WiFi
static void handleScanJson()
{
  if (server.hasArg("start") && !scanPending) {
    if (!bleScanPending) {
      WiFi.scanDelete();
      Serial.println("HTTP WiFi scan start"); Serial.flush();
      WiFi.scanNetworks(true, false, false, 150);   // 主动扫描, 每信道 150ms
      scanCount = 0;
    }
    scanPending = true;
  }
  String out;
  if (scanPending) {
    int n = WiFi.scanComplete();   // -1 进行中, -2 失败
    if (n >= 0 || n == -2) {
      scanPending = false;
      if (n >= 0) collectScanResults(n);
      else { scanCount = 0; WiFi.scanDelete(); }
      Serial.printf("HTTP WiFi scan done n=%d\n", n); Serial.flush();
      out = "{\"state\":\"done\",\"nets\":[";
      for (int i=0; i<scanCount; i++) {
        if (i) out += ',';
        out += "{\"ssid\":\"" + jsonEscape(scanNets[i].ssid) + "\",\"rssi\":" + String(scanNets[i].rssi)
             + ",\"enc\":" + (scanNets[i].enc ? "1" : "0") + "}";
      }
      out += "]}";
    } else {
      out = "{\"state\":\"scanning\"}";
    }
  } else {
    out = "{\"state\":\"done\",\"nets\":[";
    for (int i=0; i<scanCount; i++) {
      if (i) out += ',';
      out += "{\"ssid\":\"" + jsonEscape(scanNets[i].ssid) + "\",\"rssi\":" + String(scanNets[i].rssi)
           + ",\"enc\":" + (scanNets[i].enc ? "1" : "0") + "}";
    }
    out += "]}";
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json; charset=utf-8", out);
}

static void startManagePortal()
{
  server.on("/", handleManageRoot);
  server.on("/console", HTTP_GET, handleLanConsole);
  server.on("/console/", HTTP_GET, handleLanConsole);
  server.on("/view", HTTP_GET, handleView);
  server.on("/refresh", HTTP_GET, handleRefresh);
  server.on("/reconfig", HTTP_GET, handleReconfig);
  server.on("/setup/save", HTTP_POST, handleSetupSave);
  server.on("/scan.json", HTTP_GET, handleScanJson);
  server.on("/cmd", HTTP_GET, handleCmdApi);
  server.on("/api/image", HTTP_POST, handleImageUploadDone, handleImageUploadStream);
  server.onNotFound(handleManageRoot);
  server.begin();
  webServerActive = true;
}

static void startConfigPortal()
{
  apMode = true;
  // 1) 纯 STA 模式扫描: AP+STA 同开时同步扫描在 ESP8266 上易失败且干扰 AP 稳定
  WiFi.mode(WIFI_STA);
  delay(100);
  collectScanResults(WiFi.scanNetworks());   // 同步扫描, 完成后即 scanDelete

  // 2) 扫描完成再切 AP+STA 并开启热点, 保证 AP 稳定
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("ESP32C3-EPaper");
  dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
  // 配网向导路由: 主页一个表单(WiFi + 可选和风天气), 保存重启; 课程表/留言由在线控制台管理
  server.on("/", handleRoot);
  server.on("/setup/save", HTTP_POST, handleSetupSave);
  server.on("/rescan", HTTP_GET, handleRescan);
  server.onNotFound(handleRoot);
  server.begin();
}

static int wifiFailReason = 0;  // 0=无 1=未保存配置 2=连接超时(密码/信号问题)

static void updateDeviceIp()
{
  IPAddress ip = WiFi.localIP();
  if (ip[0] == 0) return;
  char tmp[16];
  snprintf(tmp, sizeof(tmp), "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
  if (strcmp(tmp, deviceIp) != 0) {
    strncpy(deviceIp, tmp, sizeof(deviceIp)-1);
    deviceIp[sizeof(deviceIp)-1] = 0;
    Serial.printf("WiFi IP: %s\n", deviceIp); Serial.flush();
  }
}

// 运行期 WiFi 掉线自动重连: 交替调用 WiFi.reconnect() 与 WiFi.begin(); 8 秒一次
// 重连成功后刷新 deviceIp, 供 BLE STATUS 与网页状态显示
static uint32_t wifiLastTry = 0;
static int wifiRetryCount = 0;
static void wifiWatchdog()
{
  if (apMode || !wifiCfg.ssid[0]) return;
  uint32_t now = millis();
  // 手动/远程重连请求: 延后 600ms 执行, 让 HTTP/BLE 回执先发出去
  if (wifiReconnectReq && now - wifiReconnectReqAt >= 600) {
    wifiReconnectReq = false;
    wifiRetryCount = 1;
    wifiLastTry = millis();
    Serial.println("WiFi manual reconnect"); Serial.flush();
    WiFi.disconnect(false, false);
    delay(20);
    WiFi.begin(wifiCfg.ssid, wifiCfg.pass);
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    if (wifiRetryCount) { Serial.println("WiFi reconnected"); Serial.flush(); }
    wifiRetryCount = 0;
    updateDeviceIp();
    return;
  }
  if (wifiLastTry != 0 && now - wifiLastTry < 8000) return;
  wifiLastTry = now;
  wifiRetryCount++;
  Serial.printf("WiFi reconnect try %d (status=%d)\n", wifiRetryCount, (int)WiFi.status()); Serial.flush();
  if (wifiRetryCount % 2 == 1) {
    WiFi.reconnect();
  } else {
    WiFi.disconnect(false, false);
    WiFi.begin(wifiCfg.ssid, wifiCfg.pass);
  }
}

static bool connectWiFi()
{
  if (!loadWiFiCfg()) { wifiFailReason = 1; return false; }
  wifiFailReason = 0;
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiCfg.ssid, wifiCfg.pass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis()-t0 < 20000) delay(250);
  if (WiFi.status() != WL_CONNECTED) {
    wifiFailReason = 2;
    Serial.printf("WiFi connect FAILED: ssid=%s status=%d\n", wifiCfg.ssid, WiFi.status()); Serial.flush();
  }
  return WiFi.status() == WL_CONNECTED;
}

static bool syncTime()
{
  configTime(8*3600, 0, "ntp1.aliyun.com", "pool.ntp.org");
  uint32_t t0 = millis();
  while (time(nullptr) < 1700000000L && millis()-t0 < 12000) delay(250);
  return time(nullptr) >= 1700000000L;
}

// ---------------- 和风天气联网取数 ----------------
// 直连和风 HTTPS API (新版 /weather/v1/current/{lat}/{lon}), X-QW-Api-Key 认证。
// 堆紧张: 用 WiFiClientSecure + setInsecure() 跳过证书校验(省内存), 复用静态 JSON buffer。
// 每天绘制前取一次; 失败保留上次/默认示例值, 不阻断显示。
// WeatherNow 结构体与 wnow 定义已上移到前置声明区(供联网缓存与绘制共用)。

// 天气缓存: 取数(堆完整时)与绘制(画布池占用时)分时, 中间用本文件传递数据, 避免争内存。
// 格式: temp|feels|humidity|wind|aqi|text|city|aqiText|moon|yi|ji|stamp(epoch)
static const char* WEATHER_CACHE_PATH = "/weather.cache";
static bool saveWeatherCache(time_t stamp)
{
  File f = LittleFS.open(WEATHER_CACHE_PATH, "w");
  if (!f) return false;
  f.printf("%d|%d|%d|%d|%d|%s|%s|%s|%s|%s|%s|%ld",
           wnow.temp, wnow.feels, wnow.humidity, wnow.wind, wnow.aqi,
           wnow.text, wnow.city, wnow.aqiText, wnow.moon, wnow.yi, wnow.ji, (long)stamp);
  f.close();
  return true;
}
static bool loadWeatherCache(time_t now)
{
  File f = LittleFS.open(WEATHER_CACHE_PATH, "r");
  if (!f) return false;
  String s = f.readString(); f.close();
  int p[12];
  p[0] = -1;
  for (int i=1; i<12; i++) { p[i] = s.indexOf('|', p[i-1]+1); if (p[i] < 0) return false; }
  long stamp = s.substring(p[11]+1).toInt();
  if (now - stamp > 12*3600L) return false;
  wnow.temp     = s.substring(0,p[1]).toInt();
  wnow.feels    = s.substring(p[1]+1,p[2]).toInt();
  wnow.humidity = s.substring(p[2]+1,p[3]).toInt();
  wnow.wind     = s.substring(p[3]+1,p[4]).toInt();
  wnow.aqi      = s.substring(p[4]+1,p[5]).toInt();
  s.substring(p[5]+1,p[6]).toCharArray(wnow.text, sizeof(wnow.text));
  s.substring(p[6]+1,p[7]).toCharArray(wnow.city, sizeof(wnow.city));
  s.substring(p[7]+1,p[8]).toCharArray(wnow.aqiText, sizeof(wnow.aqiText));
  s.substring(p[8]+1,p[9]).toCharArray(wnow.moon, sizeof(wnow.moon));
  s.substring(p[9]+1,p[10]).toCharArray(wnow.yi, sizeof(wnow.yi));
  s.substring(p[10]+1,p[11]).toCharArray(wnow.ji, sizeof(wnow.ji));
  return true;
}

// 手写 HTTP/HTTPS GET, 响应体读进临时 buffer, 全程零大 String 分配 (省堆)
// buffer 由 fetchWeather 运行时 malloc/释放, 不常驻, 避免压低开机堆导致画布池分配失败
// 注意: httpBody 是指针, 必须用固定容量常量, 不能用 sizeof(httpBody)(=4 字节!) 否则 JSON 被截断
static char* httpBody = nullptr;
static const int HTTP_BODY_CAP = 4096;

// 和风 API 强制 gzip(Content-Encoding: gzip, 忽略 identity), 需解压后才能 JSON 解析
static void gunzipBody(int len)
{
  if (len < 2 || (uint8_t)httpBody[0] != 0x1f || (uint8_t)httpBody[1] != 0x8b) return;
  char* dec = (char*)malloc(HTTP_BODY_CAP);
  if (!dec) return;
  TINF_DATA d;
  uzlib_uncompress_init(&d, NULL, 0);
  d.source = (const unsigned char*)httpBody;
  d.source_limit = (const unsigned char*)httpBody + len - 4;  // 末尾去 CRC/ISIZE
  d.source_read_cb = NULL;
  int res = uzlib_gzip_parse_header(&d);
  if (res == TINF_OK) {
    d.dest_start = d.dest = (unsigned char*)dec;
    d.dest_limit = (unsigned char*)dec + HTTP_BODY_CAP - 1;
    res = uzlib_uncompress_chksum(&d);
    int outLen = (int)(d.dest - (unsigned char*)dec);
    if ((res == TINF_OK || res == TINF_DONE) && outLen > 0) {
      dec[outLen] = 0;
      memcpy(httpBody, dec, outLen + 1);   // 解压结果覆盖回 httpBody
    }
  }
  free(dec);
}

// 读状态行/响应头与 body 到 httpBody; 按 Content-Length 精确读, 以支持 Keep-Alive 连接复用
static int readHttpResponse(Client& c)
{
  int code = 0, contentLen = -1, len = 0, idle = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < 5000) {
    if (!c.available()) {
      if (!c.connected()) break;
      delay(2); if (++idle >= 100) { idle = 0; system_soft_wdt_feed(); }
      continue;
    }
    idle = 0;
    String line = c.readStringUntil('\n');
    if (line.length() <= 1) break;
    if (!code) { int sp = line.indexOf(' '); if (sp >= 0) code = line.substring(sp+1, sp+4).toInt(); }
    else if (line.startsWith("Content-Length:") || line.startsWith("content-length:"))
      contentLen = line.substring(15).toInt();
    t0 = millis();
  }
  t0 = millis(); idle = 0;
  while (millis() - t0 < 5000) {
    if (contentLen >= 0 && len >= contentLen) break;
    if (c.available()) {
      int b = c.read();
      if (b < 0) break;
      if (len < HTTP_BODY_CAP-1) httpBody[len++] = (char)b;
      else { c.stop(); break; }   // 溢出, 断开连接避免污染 Keep-Alive 流
      idle = 0; t0 = millis();
    } else {
      if (!c.connected()) break;
      delay(2); if (++idle >= 100) { idle = 0; system_soft_wdt_feed(); }
    }
  }
  httpBody[len] = 0;
  if (code == 200) gunzipBody(len);
  system_soft_wdt_feed();
  return code;
}

// HTTPS GET; reuse=true 时复用已连接的 TLS(和风 3 接口共用 1 次握手+1 次 DNS)
// 握手超时由 BearSSL 私有 _timeout=2000 控制(2s < Soft WDT)
static int httpsGetJson(WiFiClientSecure& client, const char* host, const char* path, const char* key, bool reuse)
{
  if (!httpBody) return -2;
  system_soft_wdt_feed();
  if (!client.connected()) {
    if (!client.connect(host, 443)) { Serial.println("TLS connect failed"); return -1; }
    system_soft_wdt_feed();
  }
  client.print("GET "); client.print(path); client.println(" HTTP/1.1");
  client.print("Host: "); client.println(host);
  if (key && key[0]) { client.print("X-QW-Api-Key: "); client.println(key); }
  client.println("Accept: application/json");
  client.println("Accept-Encoding: identity");
  client.println(reuse ? "Connection: keep-alive" : "Connection: close");
  client.println();
  int code = readHttpResponse(client);
  if (!reuse) client.stop();
  return code;
}

// 明文 HTTP GET(黄历 api.tiax.cn 支持 80 端口, 0.1s/200), 省掉一次 TLS 握手
static int httpGetJson(WiFiClient& client, const char* host, const char* path)
{
  if (!httpBody) return -2;
  system_soft_wdt_feed();
  if (!client.connect(host, 80)) { Serial.println("HTTP connect failed"); return -1; }
  client.print("GET "); client.print(path); client.println(" HTTP/1.1");
  client.print("Host: "); client.println(host);
  client.println("Accept: application/json");
  client.println("Connection: close");
  client.println();
  int code = readHttpResponse(client);
  client.stop();
  return code;
}

// 黄历数据源: api.tiax.cn 免费万年历(免 Key、无 UA 限制), 返回 "宜"/"忌"
static const char* ALMANAC_HOST = "api.tiax.cn";
// tiax 同义俗称前缀, 跳过后取标准 2 字词(结婚 嫁娶 -> 嫁娶)
static const char* ALMANAC_ALIAS = "|结婚|成人|祭拜|旅行|出游|买车|提车|生子|求子|收养|搬家|搬迁|乔迁|新宅|新居|开业|开幕|祈祷|订婚|";

// 把宜/忌压缩成最多4项、每项最多2汉字, 空格分隔, 适配屏幕宽度
static void pickYiJi(const char* src, char* dst, int cap)
{
  char clean[96];
  int cl = 0;
  for (int i = 0; src[i] && cl < 95; ) {
    // 中文顿号 "、" (E3 80 81) 归一为 ','
    if ((uint8_t)src[i]==0xE3 && (uint8_t)src[i+1]==0x80 && (uint8_t)src[i+2]==0x81) {
      clean[cl++] = ','; i += 3;
    } else clean[cl++] = src[i++];
  }
  clean[cl] = 0;
  src = clean;

  dst[0] = 0;
  int used = 0, items = 0;
  while (*src && items < 4) {
    while (*src == ',' || *src == ' ') src++;
    if (!*src) break;
    const char* e = src;
    while (*e && *e != ',' && *e != ' ') e++;
    int nb = 0, nc = 0;
    while (src + nb < e && nc < 2) { nb += ((uint8_t)src[nb] < 0x80) ? 1 : 3; nc++; }
    if (nb >= 6) {
      char tok[7], pat[10];
      memcpy(tok, src, nb); tok[nb] = 0;
      snprintf(pat, sizeof(pat), "|%s|", tok);
      if (strstr(ALMANAC_ALIAS, pat)) { src = *e ? e + 1 : e; continue; }
    }
    if (used + nb + (items ? 1 : 0) + 1 > cap) break;
    if (items) dst[used++] = ' ';
    memcpy(dst + used, src, nb); used += nb; dst[used] = 0;
    items++;
    src = *e ? e + 1 : e;
  }
}

// 联网取月相(和风 /v7/astronomy/moon, 复用同一 TLS)和宜忌(api.tiax.cn 明文 HTTP), 失败保留默认值
static void fetchMoonAndAlmanac(WiFiClientSecure& qwClient, const char* lat, const char* lon, const char* dCompact, const char* dDash)
{
  char path[160];
  snprintf(path, sizeof(path), "/v7/astronomy/moon?location=%s,%s&date=%s", lon, lat, dCompact);
  if (httpsGetJson(qwClient, QW_HOST, path, weatherCfg.key, true) == 200) {
    const char* p = strstr(httpBody, "\"name\":\"");
    if (p) {
      p += 8;
      const char* e = strchr(p, '"');
      int n = e ? (int)(e - p) : 0;
      if (n > 0 && n < (int)sizeof(wnow.moon)) {
        memcpy(wnow.moon, p, n); wnow.moon[n] = 0;
      }
    }
  }
  int ay = 0, am = 0, ad = 0;
  sscanf(dDash, "%d-%d-%d", &ay, &am, &ad);
  snprintf(path, sizeof(path), "/almanac/?year=%04d&month=%d&day=%d", ay, am, ad);
  WiFiClient http;
  if (httpGetJson(http, ALMANAC_HOST, path) == 200) {
    const char* s = strstr(httpBody, "\"宜\":\"");
    if (s) { s += 7; char buf[96]; int n = 0;
      while (s[n] && s[n] != '"' && n < 95) { buf[n] = s[n]; n++; } buf[n] = 0;
      pickYiJi(buf, wnow.yi, sizeof(wnow.yi)); }
    const char* t = strstr(httpBody, "\"忌\":\"");
    if (t) { t += 7; char buf[96]; int n = 0;
      while (t[n] && t[n] != '"' && n < 95) { buf[n] = t[n]; n++; } buf[n] = 0;
      pickYiJi(buf, wnow.ji, sizeof(wnow.ji)); }
  }
}

static bool fetchWeather()
{
  if (!weatherCfg.key[0] || WiFi.status() != WL_CONNECTED) {
    Serial.println("fetchWeather skip: no key or no WiFi"); Serial.flush();
    return false;
  }
  int ci = findCityIndex(weatherCfg.city);
  if (ci < 0) {
    Serial.printf("fetchWeather skip: unknown city %s\n", weatherCfg.city); Serial.flush();
    return false;
  }
  const char* lat = CITY_COORDS[ci].lat;
  const char* lon = CITY_COORDS[ci].lon;
  strncpy(wnow.city, CITY_COORDS[ci].name, sizeof(wnow.city)-1);

  // 临时分配 HTTP body buffer (用完即释放, 不常驻, 避免压低开机堆)
  httpBody = (char*)malloc(HTTP_BODY_CAP);
  if (!httpBody) { Serial.println("fetchWeather skip: no heap for httpBody"); Serial.flush(); return false; }

  WiFiClientSecure client;
  client.setInsecure();                 // 跳过证书校验, 省 RAM
  client.setTimeout(6000);   // 读响应超时(ms); ESP32 握手超时用 setHandshakeTimeout

  // 请求1: 实时天气 (建立 1 条 TLS 连接并复用给后续和风请求)
  char path[160];
  snprintf(path, sizeof(path), "/weather/v1/current/%s/%s?lang=zh&localTime=true", lat, lon);
  int code = httpsGetJson(client, QW_HOST, path, weatherCfg.key, true);
  bool ok = false;
  if (code == 200) {
    StaticJsonDocument<3072> doc;
    DeserializationError err = deserializeJson(doc, httpBody);
    if (!err) {
      float tf = doc["temperature"]["value"] | -999.0f;
      float ff = doc["feelsLike"]["value"] | -999.0f;
      float hum = doc["humidity"] | -1.0f;
      int ws = doc["wind"]["scale"] | -1;
      const char* txt = doc["condition"]["text"] | "";
      int t = (int)(tf + (tf>=0 ? 0.5f : -0.5f));   // API 返回浮点(如15.07), 四舍五入
      int fl = (int)(ff + (ff>=0 ? 0.5f : -0.5f));
      if (tf > -900 && ff > -900 && hum >= 0 && ws >= 0 && txt[0]) {
        wnow.temp = t; wnow.feels = fl; wnow.humidity = (int)(hum*100+0.5f);
        wnow.wind = ws; strncpy(wnow.text, txt, sizeof(wnow.text)-1);
        ok = true;
      }
    } else {
      Serial.printf("weather JSON err: %s\n", err.c_str());
    }
  }
  Serial.flush();

  // 请求2: 空气质量 (cn-mee), 失败不影响天气
  snprintf(path, sizeof(path), "/airquality/v1/current/%s/%s?lang=zh", lat, lon);
  int code2 = httpsGetJson(client, QW_HOST, path, weatherCfg.key, true);
  if (code2 == 200) {
    StaticJsonDocument<3072> doc2;
    DeserializationError err2 = deserializeJson(doc2, httpBody);
    if (!err2) {
      JsonArray idx = doc2["indexes"];
      for (JsonObject o : idx) {
        const char* cc = o["code"] | "";
        if (strcmp(cc, "cn-mee") == 0) {
          wnow.aqi = o["aqi"] | -1;
          const char* ct = o["category"] | "";
          if (ct[0]) strncpy(wnow.aqiText, ct, sizeof(wnow.aqiText)-1);
          break;
        }
      }
    }
  }
  // 附加联网: 当日月相(和风天文) + 宜忌(api.tiax.cn 黄历)
  time_t now = time(nullptr);
  struct tm dt = *localtime(&now);
  char dCompact[16], dDash[16];
  snprintf(dCompact, sizeof(dCompact), "%04d%02d%02d", dt.tm_year+1900, dt.tm_mon+1, dt.tm_mday);
  snprintf(dDash, sizeof(dDash), "%04d-%02d-%02d", dt.tm_year+1900, dt.tm_mon+1, dt.tm_mday);
  fetchMoonAndAlmanac(client, lat, lon, dCompact, dDash);
  client.stop();
  Serial.printf("weather: %d°C %s %s humidity=%d wind=%d aqi=%d %s | moon=%s yi=%s ji=%s\n",
                wnow.temp, wnow.text, wnow.city, wnow.humidity, wnow.wind, wnow.aqi, wnow.aqiText,
                wnow.moon, wnow.yi, wnow.ji);
  Serial.flush();
  free(httpBody); httpBody = nullptr;   // 释放临时 buffer, 供随后画布池分配
  return ok;
}

// ---------------- 历法小工具 ----------------
static const char* STEM[10]    = {"甲","乙","丙","丁","戊","己","庚","辛","壬","癸"};
static const char* BRANCH[12]  = {"子","丑","寅","卯","辰","巳","午","未","申","酉","戌","亥"};
static const char* CN_NUM[10]  = {"一","二","三","四","五","六","七","八","九","十"};
static const char* LUNAR_MON[12] = {"正","二","三","四","五","六","七","八","九","十","冬","腊"};
static const char* WEEK[7] = {"星期日","星期一","星期二","星期三","星期四","星期五","星期六"};

static const char* lunarDayName(int d)
{
  static char buf[8];
  if (d < 10)       snprintf(buf, sizeof(buf), "初%s", CN_NUM[d-1]);
  else if (d == 10) snprintf(buf, sizeof(buf), "初十");
  else if (d < 20)  snprintf(buf, sizeof(buf), "十%s", CN_NUM[d-11]);
  else if (d == 20) snprintf(buf, sizeof(buf), "二十");
  else if (d < 30)  snprintf(buf, sizeof(buf), "廿%s", CN_NUM[d-21]);
  else              snprintf(buf, sizeof(buf), "三十");
  return buf;
}

static const char* solarTerm(struct tm* ti)
{
  int jq[24];
  nl_year_jq(ti->tm_year + 1900, jq);
  int doy = ti->tm_yday + 1;
  for (int i=0; i<24; i++) if (jq[i] == doy) return nl_jq_text[i];
  return "";
}

// 日柱索引(0=甲子): 按本地年月日求儒略日, 偏移 49 后取 60 干支序
// (原实现用 now/86400 为 UTC 日, 北京时间 00:00-07:59 会错成前一天)
static int dayGanzhiIndex(struct tm* ti)
{
  int y = ti->tm_year + 1900, m = ti->tm_mon + 1, d = ti->tm_mday;
  int a = (14 - m) / 12;
  long yy = y + 4800L - a;
  int mm = m + 12 * a - 3;
  long jdn = d + (153L * mm + 2) / 5 + 365L * yy + yy / 4 - yy / 100 + yy / 400 - 32045;
  return (int)((jdn + 49L) % 60);
}

static int daysInYear(int y)
{
  return (y%4==0 && y%100!=0) || y%400==0 ? 366 : 365;
}

// 本地日期序号(按 localtime 的年月日算), 用于判断"跨天"
// 注意不能用 now/86400: time() 是 UTC 秒, 会在北京时间早 8 点跨界
static int localDayIndex(struct tm* ti)
{
  return (ti->tm_year + 1900) * 366 + ti->tm_yday;
}

// 每天早/中/晚三次联网取数: 07:00 / 12:30 / 18:00 (本地时间)
// 返回 0=凌晨未到首个时段, 1=早, 2=中, 3=晚
static int fetchSlot(struct tm* ti)
{
  int m = ti->tm_hour * 60 + ti->tm_min;
  if (m >= 18*60) return 3;
  if (m >= 12*60+30) return 2;
  if (m >= 7*60) return 1;
  return 0;
}
static long fetchKey(struct tm* ti)
{
  return (long)localDayIndex(ti) * 4 + fetchSlot(ti);
}

static int isoWeek(struct tm* ti)
{
  struct tm t = *ti;
  t.tm_hour=0; t.tm_min=0; t.tm_sec=0;
  mktime(&t);
  int wday = (ti->tm_wday==0) ? 7 : ti->tm_wday;   // Mon=1 .. Sun=7
  t.tm_mday += 4 - wday;
  time_t thursday = mktime(&t);
  struct tm* th = localtime(&thursday);
  // ISO 周: 该周周四所在的年内序号(0 基) / 7 + 1; 不能用距 1月4日 的天数整除(会少一周)
  return th->tm_yday / 7 + 1;
}

static void nextTermInfo(struct tm* ti, const char** name, int* days)
{
  int year = ti->tm_year + 1900;
  int doy = ti->tm_yday + 1;
  int jq[24];
  nl_year_jq(year, jq);
  for (int i=0; i<24; i++) {
    if (jq[i] > doy) { *name = nl_jq_text[i]; *days = jq[i]-doy; return; }
  }
  int nj[24];
  nl_year_jq(year+1, nj);
  *name = nl_jq_text[0];
  *days = daysInYear(year) - doy + nj[0];
}

static int daysUntilNewYear(time_t now, struct tm* ti)
{
  struct tm t = {};
  t.tm_year = ti->tm_year;
  t.tm_mon = 0; t.tm_mday = 1;
  t.tm_hour = 0; t.tm_min = 0; t.tm_sec = 0;
  time_t ny = mktime(&t);
  if (ny <= now) { t.tm_year++; ny = mktime(&t); }
  return (int)((ny - now + 86399) / 86400);
}

// ---------------- 画布绘制小工具 ----------------
// 从源画布扫描墨迹bbox, 按 scale 缩放搬到目标
// align: 0=左对齐(ax为左边缘), 1=居中(ax,ay为中心), 2=右对齐(ax为右边缘)
static void blitScale(GFXcanvas1& src, int sw, int sh, GFXcanvas1& dst,
                      int ax, int ay, float scale, uint16_t fg, int align)
{
  int minX=sw, minY=sh, maxX=-1, maxY=-1;
  for (int y=0; y<sh; y++) for (int x=0; x<sw; x++) {
    if (src.getPixel(x,y)==0) {
      if (x<minX) minX=x;
      if (x>maxX) maxX=x;
      if (y<minY) minY=y;
      if (y>maxY) maxY=y;
    }
  }
  if (maxX<0) return;
  int w=(int)((maxX-minX+1)*scale+0.5f);
  int h=(int)((maxY-minY+1)*scale+0.5f);
  int dx = (align==1) ? ax-w/2 : ((align==2) ? ax-w : ax);
  int dy = (align==1) ? ay-h/2 : ay;
  for (int y=0; y<h; y++) {
    int sy=minY+(int)(y/scale); if (sy>maxY) sy=maxY;
    for (int x=0; x<w; x++) {
      int sx=minX+(int)(x/scale); if (sx>maxX) sx=maxX;
      if (src.getPixel(sx,sy)==0) dst.drawPixel(dx+x, dy+y, fg);
    }
  }
}

// 七段字体为等宽, 逐字绘制并压缩步进, tighten=每次前进减少的像素
static void drawTightUTF8(int x, int y, const char* t, int tighten)
{
  for (const char* p=t; *p; ++p) {
    char ch[2] = {*p, 0};
    u8g2.drawUTF8(x, y, ch);
    x += u8g2.getUTF8Width(ch) - tighten;
  }
}

// ---------------- UTF-8 工具 ----------------
static int utf8Decode(const uint8_t* p, uint32_t& u)
{
  uint8_t c = p[0];
  if (c < 0x80) { u = c; return 1; }
  if ((c & 0xE0) == 0xC0) { u = ((uint32_t)(c & 0x1F) << 6) | (p[1] & 0x3F); return 2; }
  if ((c & 0xF0) == 0xE0) { u = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F); return 3; }
  if ((c & 0xF8) == 0xF0) { u = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) | ((uint32_t)(p[2] & 0x3F) << 6) | (p[3] & 0x3F); return 4; }
  u = '?'; return 1;
}

// 取下一个 UTF-8 字符的字节数 (中文 3 字节, ASCII 1 字节)
static int utf8Len(uint8_t c)
{
  if (c < 0x80) return 1;
  if (c >= 0xC0 && c < 0xE0) return 2;
  if (c >= 0xE0 && c < 0xF0) return 3;
  return 4;
}

// ---------------- 文字绘制(全部走 U8g2 原生点阵字库, 单遍直绘) ----------------
// 边缘补偿: 面板四边驱动偏弱, 天气页四角文字(左上日期/右上留言/左下年周数/右下IP)
// 用横向 +1px 重绘做轻度加粗(方案A), 抵消边缘笔画发虚; 其余内容保持单遍直绘不加粗
static bool gBoldCorner = false;

static void setupFont(GFXcanvas1& cv, const uint8_t* f)
{
  u8g2.begin(cv);
  u8g2.setFont(f);
  u8g2.setForegroundColor(0);
  u8g2.setBackgroundColor(1);
  u8g2.setFontMode(1);
}

// 绘制一段 UTF-8 文字; gBoldCorner 打开时在 (x+1,y) 横向重绘 1px 形成轻度加粗(方案A)
static inline void drawUTF8Ex(int x, int y, const char* t)
{
  u8g2.drawUTF8(x, y, t);
  if (gBoldCorner) {
    u8g2.drawUTF8(x + 1, y, t);
  }
}

// 指定字库/颜色绘制一段文字, 返回结束 x
static int drawRun(GFXcanvas1& cv, int x, int y, const char* t, const uint8_t* f, uint16_t col)
{
  setupFont(cv, f);
  u8g2.setForegroundColor(col);
  drawUTF8Ex(x, y, t);
  return x + u8g2.getUTF8Width(t);
}

// 仅测宽度(不绘制)
static int strWidth(const uint8_t* f, const char* t)
{
  u8g2.setFont(f);
  return u8g2.getUTF8Width(t);
}

static void centerText(int cx, int y, const char* t)
{
  int tw = u8g2.getUTF8Width(t);
  u8g2.drawUTF8(cx - tw/2, y, t);
}

// 逐 UTF-8 字符绘制, 每字后追加 gap 像素间距
static void drawSpaced(int x, int y, const char* t, int gap)
{
  const uint8_t* p = (const uint8_t*)t;
  while (*p) {
    int n = utf8Len(*p);
    char ch[5] = {0};
    for (int k = 0; k < n && p[k]; k++) ch[k] = (char)p[k];
    drawUTF8Ex(x, y, ch);
    x += u8g2.getUTF8Width(ch) + gap;
    p += n;
  }
}

// 文字按 gap 逐字排开后的总宽度(含字间距), 用于居中定位
static int spacedWidth(const char* t, int gap)
{
  const uint8_t* p = (const uint8_t*)t;
  int w = 0, cnt = 0;
  while (*p) {
    int n = utf8Len(*p);
    char ch[5] = {0};
    for (int k = 0; k < n && p[k]; k++) ch[k] = (char)p[k];
    w += u8g2.getUTF8Width(ch);
    cnt++;
    p += n;
  }
  if (cnt > 1) w += (cnt - 1) * gap;
  return w;
}

// 在 [x0,x1] 宽度内逐字绘制, 放不下立即截断; 返回实际绘制字符数
static int drawInBox(int x0, int x1, int y, const char* t, int gap, int maxChars = 0)
{
  const uint8_t* p = (const uint8_t*)t;
  int x = x0, cnt = 0;
  while (*p) {
    if (maxChars > 0 && cnt >= maxChars) break;
    int n = utf8Len(*p);
    char ch[5] = {0};
    for (int k = 0; k < n && p[k]; k++) ch[k] = (char)p[k];
    int w = u8g2.getUTF8Width(ch);
    if (x + w > x1) break;
    drawUTF8Ex(x, y, ch);
    cnt++;
    x += w + gap;
    p += n;
  }
  return cnt;
}

// 中文混排: ASCII 与 ° 用 FONT_WEATHER_EN, 中文用指定字库(同参考项目 FONT_SUB/FONT_WEATHER_EN 混排)
static int drawAuto(GFXcanvas1& cv, int x, int y, const char* t, const uint8_t* cjk, uint16_t col)
{
  const uint8_t* p = (const uint8_t*)t;
  while (*p) {
    uint32_t u; int n = utf8Decode(p, u);
    char ch[5] = {0};
    for (int k = 0; k < n && p[k]; k++) ch[k] = (char)p[k];
    const uint8_t* f = (u < 0x80 || u == 0xB0) ? FONT_WEATHER_EN : cjk;
    setupFont(cv, f);
    u8g2.setForegroundColor(col);
    drawUTF8Ex(x, y, ch);
    x += u8g2.getUTF8Width(ch);
    p += n;
  }
  return x;
}

// 与 drawAuto 相同的中英混排宽度(不绘制)
static int autoWidth(const char* t, const uint8_t* cjk)
{
  const uint8_t* p = (const uint8_t*)t;
  int w = 0;
  while (*p) {
    uint32_t u; int n = utf8Decode(p, u);
    char ch[5] = {0};
    for (int k = 0; k < n && p[k]; k++) ch[k] = (char)p[k];
    const uint8_t* f = (u < 0x80 || u == 0xB0) ? FONT_WEATHER_EN : cjk;
    u8g2.setFont(f);
    w += u8g2.getUTF8Width(ch);
    p += n;
  }
  return w;
}

static void refreshEPD()
{
  display.setRotation(0);
  display.setFullWindow();
  display.drawImage(cvBlack.getBuffer(), cvRed.getBuffer(), 0, 0, W, H, false, false, false);
  display.hibernate();   // 每天只刷一次, 刷完深度休眠最省电、最稳定
  freeCanvases();        // 画完立即释放 ~32KB 堆, 供 LittleFS/WebServer/扫描使用
}

// 全刷后唤醒屏幕: drawImage 自带刷新, hibernate 后需重新 init 才能再刷
static void wakeEPD()
{
  display.init(115200);
  display.epd2.selectFastFullUpdate(false);  // 干净全刷波形(0xF7)防残影
}

// ============ 自定义留言区 (红框整条区域, 原时钟位置) ============
// 几何约束: x=[CUST_X0,CUST_X1], 单行基线 CUST_Y, 位于分隔线 46/47 上方
// 字体 14px 黑色 + 四角加粗补偿, 逐字加 CUST_GAP 间距, 单行居中
// 自定义内容: 改下方默认字符串, 或在 LittleFS 放 /custom.txt (多行会合并成一行)
static const int  CUST_X0 = 156, CUST_X1 = 379;
static const int  CUST_Y  = 32;
static const int  CUST_GAP = 1;
// 硬性字数上限 14 (物理宽度实测可塞 15 字, 但撑满太挤; 14 字宽约 232/252 留 20px 余量)
static const int  CUST_MAX_CHARS = 14;
static const char* CUST_DEFAULT_TEXT = "生活明朗万物可爱未来可期顺遂";   // 14 字
// custText 定义已上移到前置声明区(供配网主页输入框使用)

static void loadCustomText()
{
  strncpy(custText, CUST_DEFAULT_TEXT, sizeof(custText)-1);
  File f = LittleFS.open("/custom.txt", "r");
  if (f) {
    String s;
    while (f.available()) {
      String line = f.readStringUntil('\n');
      line.trim();
      if (line.length()) s += line;      // 多行合并为一排
    }
    f.close();
    if (s.length()) strncpy(custText, s.c_str(), sizeof(custText)-1);
  }
}

// 单行居中绘制留言区并串口报告容量/实际字数 (约束: 放不下的字直接截断, 绝不越界)
static void drawCustomZone()
{
  setupFont(cvBlack, FONT_TEXT);
  int cw    = u8g2.getUTF8Width("汉");                       // 单汉字步进(14px)
  int zoneW = CUST_X1 - CUST_X0;
  int phys  = (zoneW + CUST_GAP) / (cw + CUST_GAP);          // 物理宽度估算上限
  int cap   = CUST_MAX_CHARS;                                 // 业务硬上限
  int tw    = spacedWidth(custText, CUST_GAP);
  int x0    = (tw <= zoneW) ? CUST_X0 + (zoneW - tw)/2 : CUST_X0;
  gBoldCorner = true;    // 右上角: 边缘补偿加粗
  drawInBox(x0, CUST_X1, CUST_Y, custText, CUST_GAP, CUST_MAX_CHARS);
  gBoldCorner = false;
  (void)cap; (void)phys;
}

static void drawStatusPage(const char* l1, const char* l2)
{
  allocCanvases(true, false);   // 状态页: 黑+红
  // 分配失败兜底: 堆不足时绝不空指针绘制(否则 Exception28 死循环重启)
  if (!pCvBlack || !pCvBlack->getBuffer() || !pCvRed || !pCvRed->getBuffer()) {
    Serial.println("drawStatusPage SKIPPED: canvas alloc failed, WiFi portal still works");
    Serial.flush();
    freeCanvases();
    return;
  }
  cvBlack.fillScreen(1);
  cvRed.fillScreen(1);
  setupFont(cvBlack, FONT_TEXT);
  centerText(200, 130, l1);
  setupFont(cvBlack, FONT_SUB);
  centerText(200, 162, l2);
  refreshEPD();
}

// ---------------- 课程表页 (复用定稿布局) ----------------
static void drawSchedulePage()
{
  allocCanvases(true, false);    // 课表页: 黑+红
  if (!pCvBlack || !pCvBlack->getBuffer() || !pCvRed || !pCvRed->getBuffer()) {
    Serial.println("drawSchedulePage SKIPPED: canvas alloc failed"); Serial.flush();
    freeCanvases();
    return;
  }
  // 按 4.2" 屏黑框内 380x280 统一重排: 内容区 x=20..379, y=20..279 (黑框内缩 10px)
  const int XL[7] = {20, 80, 140, 199, 259, 319, 378};   // 右框线 378/379
  const int yHead = 42, headH = 28, yBot = 278, yTop = yHead + headH;  // 底框线 278/279, 8 行 pitch=26

  // 黑画布: 白底 + 网格(2px) + 节次名 + 科目名
  // 字体方案同参考项目 jcalendar_750C: 中文统一用文泉驿点阵宋 14px 单遍直绘(不加粗不缩放),
  // 4 字科目与 2-3 字科目同字号, 条宽不足的极端情况退到 wqy12。
  cvBlack.fillScreen(1);
  cvBlack.drawFastHLine(XL[0], yHead, XL[6]-XL[0]+2, 0);
  cvBlack.drawFastHLine(XL[0], yHead+1, XL[6]-XL[0]+2, 0);
  for (int i=0; i<=schRows; i++) {
    int y = yTop + i*(yBot-yTop)/schRows;
    cvBlack.drawFastHLine(XL[0], y, XL[6]-XL[0]+2, 0);
    cvBlack.drawFastHLine(XL[0], y+1, XL[6]-XL[0]+2, 0);
  }
  for (int i=0; i<7; i++) {
    cvBlack.drawFastVLine(XL[i], yHead, yBot-yHead+2, 0);
    cvBlack.drawFastVLine(XL[i]+1, yHead, yBot-yHead+2, 0);
  }
  for (int r=0; r<schRows; r++) {
    int y0 = yTop + r*(yBot-yTop)/schRows;
    int y1 = yTop + (r+1)*(yBot-yTop)/schRows;
    int base = (y0+y1)/2 + 6;    // 14px 字形墨迹高 12px: 基线 = 行中心 + 6 垂直居中
    setupFont(cvBlack, FONT_TEXT);
    // 节次名改为可自定义(最多 5 字): 列宽不够时退到 12px, 避免压到相邻列
    if (u8g2.getUTF8Width(PERIODS[r]) > XL[1]-XL[0]-2) setupFont(cvBlack, FONT_SUB);
    centerText((XL[0]+XL[1])/2, base, PERIODS[r]);
    for (int c=0; c<SCH_COLS; c++) {
      const char* s = sched[r][c];
      int colw = XL[c+2]-XL[c+1]-2;      // 去掉两侧 2px 网格线
      setupFont(cvBlack, FONT_TEXT);
      int tw = u8g2.getUTF8Width(s);
      if (tw > colw) { setupFont(cvBlack, FONT_SUB); tw = u8g2.getUTF8Width(s); }
      int bx = (XL[c+1]+XL[c+2])/2 - tw/2;
      u8g2.drawUTF8(bx, base, s);
    }
  }

  // 红画布: 白底 + 红字标题(14px) + 红字表头(12px 次要字号), 靠字号与颜色分层
  cvRed.fillScreen(1);
  setupFont(cvRed, FONT_TEXT);
  centerText(200, 32, SCH_TITLE);       // 14px 墨迹 20..32, 距内容区上沿 20
  setupFont(cvRed, FONT_SUB);
  int headBase = yHead + headH/2 + 5;   // 42+14+5=61, 12px 墨迹 51..61 在 42..70 行内居中
  for (int i=0; i<6; i++) centerText((XL[i]+XL[i+1])/2, headBase, HEAD[i]);

  refreshEPD();
}

// ---------------- 图片页: 直接读取 /image.bin 两个平面到画布并全刷 ----------------
static void drawImagePage()
{
  allocCanvases(true, false);    // 黑+红两平面
  if (!pCvBlack || !pCvBlack->getBuffer() || !pCvRed || !pCvRed->getBuffer()) {
    Serial.println("drawImagePage SKIPPED: canvas alloc failed"); Serial.flush();
    freeCanvases();
    return;
  }
  File f = LittleFS.open(IMAGE_PATH, "r");
  bool ok = false;
  if (f && f.size() == IMG_TOTAL) {
    size_t n1 = f.read(pCvBlack->getBuffer(), IMG_PLANE);
    size_t n2 = f.read(pCvRed->getBuffer(), IMG_PLANE);
    ok = (n1 == IMG_PLANE && n2 == IMG_PLANE);
  }
  if (f) f.close();
  if (!ok) {
    // 未上传图片/文件损坏: 显示占位提示, 避免把花屏推上屏
    cvBlack.fillScreen(1);
    cvRed.fillScreen(1);
    setupFont(cvBlack, FONT_TEXT);
    centerText(200, 142, "未上传图片");
    setupFont(cvBlack, FONT_SUB);
    centerText(200, 168, "请到局域网控制台「图片」页上传 400×300 图片");
    Serial.println("drawImagePage: no image, placeholder shown"); Serial.flush();
  } else {
    Serial.println("drawImagePage: image loaded"); Serial.flush();
  }
  refreshEPD();
  Serial.println("finished."); Serial.flush();
}

// ---------------- 动态天气日历页 ----------------
static void drawPage(struct tm* ti, time_t now)
{
  allocCanvases(true, true);           // 天气页: 黑+红+七段日期小画布
  if (!pCvBlack || !pCvBlack->getBuffer() || !pCvRed || !pCvRed->getBuffer() ||
      !pSegCv || !pSegCv->getBuffer()) {
    Serial.println("drawPage SKIPPED: canvas alloc failed"); Serial.flush();
    freeCanvases();
    return;
  }
  int year = ti->tm_year + 1900;
  int mon  = ti->tm_mon + 1;
  int day  = ti->tm_mday;

  char dateStr[40], timeStr[16], dayNum[8];
  char lunarStr[40], ganzhiStr[40];
  snprintf(dateStr, sizeof(dateStr), "%04d年%02d月%02d日", year, mon, day);
  const char* term = solarTerm(ti);
  snprintf(timeStr, sizeof(timeStr), "%02d:%02d", ti->tm_hour, ti->tm_min);
  snprintf(dayNum, sizeof(dayNum), "%02d", day);
  (void)timeStr;  // 仅用于串口调试日志, 不再上屏

  int lunar[31];
  nl_month_days(year, mon, lunar);
  int lv = lunar[day-1];
  bool leap = (lv < 0);
  if (leap) lv = -lv;
  int lm = lv / 100, ld = lv % 100;
  int ly = year;
  if (mon == 1 && lm == 12) ly = year - 1;   // 春节前仍算上一农历年
  snprintf(lunarStr, sizeof(lunarStr), "农历%s%s%s",
           leap?"闰":"", LUNAR_MON[lm-1], lunarDayName(ld));

  int dzDay = dayGanzhiIndex(ti);
  snprintf(ganzhiStr, sizeof(ganzhiStr), "%s%s年 %s%s日",
           nl_tg_text[nl_tg(ly)], nl_dz_text[nl_dz(ly)],
           STEM[dzDay%10], BRANCH[dzDay%12]);

  int cd = daysUntilNewYear(now, ti);

  uint32_t t0 = millis();
  cvBlack.fillScreen(1);
  cvRed.fillScreen(1);

  // ---------- 顶部 ----------
  // 左上角: 红色年月日, 逐字 1px 间距, 基线 32 与右侧留言一致 (墨迹 20..32)
  setupFont(cvRed, FONT_TEXT);
  gBoldCorner = true;    // 左上角: 边缘补偿加粗
  drawSpaced(20, 32, dateStr, 1);
  gBoldCorner = false;
  // 留言区: 黑色 14px, 单行居中
  drawCustomZone();
  cvBlack.drawFastHLine(20, 46, 360, 0);
  cvBlack.drawFastHLine(20, 47, 360, 0);

  // ---------- 左侧: 超大红色七段日期数字 ----------
  segCv.fillScreen(1);
  setupFont(segCv, u8g2_font_7Segments_26x42_mn);
  drawTightUTF8(0, 42, dayNum, 0);          // 不紧缩, 笔画不粘连
  blitScale(segCv, 160, 42, cvRed, 90, 140, 2.2f, 0, 1);   // 左列居中
  // 周几: 大日期上方居中, 红色
  {
    const char* wd = WEEK[ti->tm_wday];
    setupFont(cvRed, FONT_TEXT);
    int ww = spacedWidth(wd, 2);
    drawSpaced(90 - ww/2, 84, wd, 2);
  }
  // 节气名: 大日期下方居中, 黑色
  {
    const char* tm = term ? term : "今日";
    setupFont(cvBlack, FONT_TEXT);
    centerText(90, 211, tm);
  }

  // ---------- 右侧 ----------
  // 元旦倒计时: 12px 黑 + 节日 14px 红 + 天数 FreeSans Bold 红 (同参考项目混排)
  {
    char dstr[8];
    snprintf(dstr, sizeof(dstr), "%d", cd);
    int x = 176;
    x = drawRun(cvBlack, x, 68, "距 ", FONT_SUB, 0);
    x = drawRun(cvRed,   x, 68, "元旦", FONT_TEXT, 0);
    x = drawRun(cvBlack, x, 68, " 还有 ", FONT_SUB, 0);
    x = drawRun(cvRed,   x, 68, dstr, FONT_SMALL_EN, 0);
    x = drawRun(cvBlack, x, 68, " 天", FONT_SUB, 0);
  }
  // 农历 / 干支: 次要信息 12px
  drawRun(cvBlack, 176, 86, lunarStr, FONT_SUB, 0);
  drawRun(cvBlack, 355 - strWidth(FONT_SUB, ganzhiStr), 86, ganzhiStr, FONT_SUB, 0);   // 干支行左移两格(24px), 右沿 355

  // 宜 / 忌: 20px 圆内白字, 右侧细项 12px
  cvRed.fillCircle(187, 110, 10, 0);
  drawRun(cvRed, 181, 115, "宜", FONT_SUB, 1);
  drawRun(cvBlack, 212, 115, wnow.yi, FONT_SUB, 0);

  cvBlack.fillCircle(187, 130, 10, 0);
  drawRun(cvBlack, 181, 135, "忌", FONT_SUB, 1);
  drawRun(cvBlack, 212, 135, wnow.ji, FONT_SUB, 0);

  cvBlack.drawFastHLine(176, 148, 204, 0);

  cvRed.fillCircle(192, 171, 14, 0);
  cvRed.fillCircle(199, 166, 14, 1);
  char wLine1[48], wLine2[48], wLine3[48];
  snprintf(wLine1, sizeof(wLine1), "%d°C %s %s", wnow.temp, wnow.text, wnow.city);
  snprintf(wLine2, sizeof(wLine2), "体感%d°  湿度%d%%", wnow.feels, wnow.humidity);
  snprintf(wLine3, sizeof(wLine3), "风力%d级  空气%s%d", wnow.wind, wnow.aqiText, wnow.aqi);
  drawAuto(cvBlack, 212, 167, wLine1, FONT_TEXT, 0);   // 主行: 中文 14px + 数字符号 t0_16
  drawAuto(cvBlack, 212, 187, wLine2, FONT_SUB, 0);
  drawAuto(cvBlack, 212, 204, wLine3, FONT_SUB, 0);

  cvBlack.drawFastHLine(176, 216, 204, 0);
  char dayOfYearStr[40];
  snprintf(dayOfYearStr, sizeof(dayOfYearStr), "%d年 第%d天", year, ti->tm_yday+1);
  drawAuto(cvBlack, 176, 232, dayOfYearStr, FONT_SUB, 0);
  {
    char progressStr[32];
    snprintf(progressStr, sizeof(progressStr), "已过 %d%%", (ti->tm_yday+1)*100/daysInYear(year));
    int pw = autoWidth(progressStr, FONT_SUB);
    drawAuto(cvRed, 379 - pw, 232, progressStr, FONT_SUB, 0);
  }
  cvBlack.drawRect(176, 238, 204, 8, 0);
  {
    int pct = (ti->tm_yday + 1) * 100 / daysInYear(year);
    int barW = 202 * pct / 100;
    if (barW < 0) barW = 0;
    if (barW > 202) barW = 202;
    cvRed.fillRect(177, 239, barW, 6, 0);   // 按真实进度百分比填充
  }

  // ---------- 底部 ----------
  cvBlack.drawFastHLine(20, 254, 360, 0);
  char weekNumStr[40];
  snprintf(weekNumStr, sizeof(weekNumStr), "%s%s%s年 第%d周",
           nl_tg_text[nl_tg(ly)], nl_dz_text[nl_dz(ly)], nl_sx_text[nl_dz(ly)], isoWeek(ti));
  gBoldCorner = true;    // 左下角: 边缘补偿加粗
  drawAuto(cvBlack, 20, 279, weekNumStr, FONT_SUB, 0);
  gBoldCorner = false;
  cvBlack.drawCircle(194, 268, 11, 0);
  // 月相图形: 按和风返回的中文月相名绘制亮部偏移
  static const char* MOON_NAMES[8] = {"新月","蛾眉月","上弦月","盈凸月","满月","亏凸月","下弦月","残月"};
  static const int   MOON_DX[8]    = {99, 14, 11, 6, 0, -6, -11, -14};
  int mi = 4;
  for (int i=0; i<8; i++) if (strcmp(wnow.moon, MOON_NAMES[i]) == 0) { mi = i; break; }
  cvBlack.fillCircle(194, 268, 11, 0);
  if (mi != 0) cvBlack.fillCircle(194 + MOON_DX[mi], 268, (mi == 4 ? 10 : 11), 1);
  drawRun(cvBlack, 212, 279, wnow.moon, FONT_SUB, 0);
  // 下个节气倒计时: 混排同参考项目, 左半区(18..170)居中
  {
    const char* nextName = "";
    int nextDays = 0;
    nextTermInfo(ti, &nextName, &nextDays);
    char dstr[8];
    snprintf(dstr, sizeof(dstr), "%d", nextDays);
    int tw = strWidth(FONT_SUB, "离") + strWidth(FONT_TEXT, nextName) +
             strWidth(FONT_SUB, " 还有 ") + strWidth(FONT_SMALL_EN, dstr) +
             strWidth(FONT_SUB, " 天");
    int x = 20 + ((tw < 148) ? (148 - tw)/2 : 0);
    x = drawRun(cvBlack, x, 246, "离", FONT_SUB, 0);
    x = drawRun(cvRed,   x, 246, nextName, FONT_TEXT, 0);
    x = drawRun(cvBlack, x, 246, " 还有 ", FONT_SUB, 0);
    x = drawRun(cvRed,   x, 246, dstr, FONT_SMALL_EN, 0);
    x = drawRun(cvBlack, x, 246, " 天", FONT_SUB, 0);
  }
  gBoldCorner = true;    // 右下角: 边缘补偿加粗
  drawRun(cvBlack, 379 - strWidth(FONT_WEATHER_EN, deviceIp), 279, deviceIp, FONT_WEATHER_EN, 0);
  gBoldCorner = false;

  Serial.print("draw done in "); Serial.print(millis()-t0); Serial.println(" ms");
  Serial.flush();
  refreshEPD();
  Serial.println("finished.");
  Serial.flush();
}

// 联网取数并记录本时段已取(单阶段: ESP32 内存充足, 取完直接绘制, 无需重启)
static void doFetch(struct tm* ti, time_t now)
{
  if (!weatherCfg.key[0] || WiFi.status() != WL_CONNECTED) return;
  bool ok = fetchWeather();
  if (ok) saveWeatherCache(now);
  lastFetchKey = fetchKey(ti);
  File f = LittleFS.open("/lastfetch", "w");
  if (f) { f.print(lastFetchKey); f.close(); }
  Serial.printf("fetch done ok=%d key=%ld\n", (int)ok, lastFetchKey);
  Serial.flush();
}

// 全刷任务: 与 WebServer/BLE 主循环并行, 解决 17 秒全刷阻塞导致的蓝牙断连/无回执
static void edpDrawTask(void*)
{
  for (;;) {
    if (!edpSem || xSemaphoreTake(edpSem, portMAX_DELAY) != pdTRUE) continue;
    int want; struct tm today; time_t now;
    taskENTER_CRITICAL(&edpMux);
    if (!edpPending) { taskEXIT_CRITICAL(&edpMux); continue; }
    want = edpReqWant; today = edpReqTm; now = edpReqNow;
    edpPending = false; edpBusy = true;
    taskEXIT_CRITICAL(&edpMux);
    Serial.println("EDP task: full refresh start"); Serial.flush();
    wakeEPD();
    if (want == 1) drawSchedulePage();
    else if (want == 2) drawImagePage();
    else { loadWeatherCache(now); drawPage(&today, now); }
    taskENTER_CRITICAL(&edpMux);
    curPage = want; lastDrawDay = localDayIndex(&today);
    edpBusy = false;
    taskEXIT_CRITICAL(&edpMux);
    Serial.println("EDP task: full refresh done"); Serial.flush();
  }
}

// ---------------- BLE GATT 后台控制 (手机蓝牙直连, 与 Web 后台共用配置) ----------------
// ESP32-C3 仅支持 BLE 5.0 (无经典蓝牙 SPP): 自定义 GATT 服务收发文本命令。
// 配对: 无配对码, Just Works 直连即用 (特征免认证开放读写), 手机不再弹配对码输入。
// 帧格式: RX 写命令(以 \n 结束, 支持分片), TX Notify 返回结果(20B/片, 12ms 间隔)。
#include <BLE.h>
static const BLEUUID BLE_SVC_UUID("e8f10001-5a3c-4b7e-9d21-8c6f0a1b2c3d");
static const BLEUUID BLE_RX_UUID("e8f10002-5a3c-4b7e-9d21-8c6f0a1b2c3d");
static const BLEUUID BLE_TX_UUID("e8f10003-5a3c-4b7e-9d21-8c6f0a1b2c3d");
// v2.3 图片直传: 新增 WriteNR 数据特征, 手机把 30000B 点阵分块写入这里(不经文本命令行)
static const BLEUUID BLE_IMG_UUID("e8f10004-5a3c-4b7e-9d21-8c6f0a1b2c3d");
#define BLE_RX_PERM BLEPermission::WriteOpen
#define BLE_TX_PERM BLEPermission::ReadOpen
static BLECharacteristic bleRxChr, bleTxChr, bleImgChr;
// C3 只有 320KB SRAM: 30KB 图片接收缓冲直接复用常驻画布池 canvasPool(30840B >= 30000B),
// 不再额外 malloc, 避免 BLE 启动后堆碎片化导致 30KB 连续块分配失败
static bool imgBleActive = false, imgBleOverflow = false;
static size_t imgBlePos = 0;
static BLEServer bleServer;
static SemaphoreHandle_t bleMutex = nullptr;
static bool bleReady = false;
static bool bleClientConnected = false;
static String bleRxBuf, bleTxBuf;
static uint32_t bleTxLastMs = 0;
static bool bleScanStart = false;
static bool bleRestartPending = false;
static uint32_t bleRestartAt = 0;

static void bleLock()   { if (bleMutex) xSemaphoreTake(bleMutex, portMAX_DELAY); }
static void bleUnlock() { if (bleMutex) xSemaphoreGive(bleMutex); }
static String* cmdOut = nullptr;   // HTTP /cmd 捕获输出；为空时写入 BLE 发送缓冲
static void bleReplyRaw(const String& s)
{
  if (cmdOut) { cmdOut->concat(s); cmdOut->concat('\n'); return; }
  bleTxBuf += s; bleTxBuf += '\n';
  if (bleTxBuf.length() > 4096) bleTxBuf = bleTxBuf.substring(bleTxBuf.length() - 4096);
}
static void bleReply(const String& s)
{
  bleLock(); bleReplyRaw(s); bleUnlock();
}
static void bleFlushChunks();
static String bleUpper(const String& s)
{
  String o = s;
  for (unsigned int i=0; i<o.length(); i++) o[i] = (char)toupper((unsigned char)o[i]);
  return o;
}
// 标准 CRC32 (IEEE 802.3, 多项式 0xEDB88320, 与小程序 utils/protocol.js crc32 一致)
static uint32_t crc32Buf(const uint8_t* data, size_t len)
{
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int k = 0; k < 8; k++) crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
  }
  return crc ^ 0xFFFFFFFFu;
}
// 整行覆盖语义: 第 i 段为空则清空该槽位, 不足 maxN 段的尾部同样清空
// (否则清掉某格/删行后旧内容会残留)
static void bleSplitPipe(const String& s, char* dst, int maxN, int cellSize)
{
  int start = 0;
  for (int i = 0; i < maxN; i++) {
    int bar = s.indexOf('|', start);
    String c = (bar < 0) ? s.substring(start) : s.substring(start, bar);
    c.trim();
    char* d = dst + i*cellSize;
    if (c.length()) { strncpy(d, c.c_str(), cellSize-1); d[cellSize-1] = 0; }
    else d[0] = 0;
    if (bar < 0) {
      for (int j = i+1; j < maxN; j++) dst[j*cellSize] = 0;
      break;
    }
    start = bar + 1;
  }
}
static void bleHandleLine(String line)
{
  line.trim();
  if (!line.length()) return;
  String up = bleUpper(line);
  int sp = up.indexOf(' ');
  String op = (sp < 0) ? up : up.substring(0, sp);
  String rest = (sp < 0) ? "" : line.substring(sp+1);
  rest.trim();
  char buf[160];

  if (op == "PING")   { bleReplyRaw("PONG"); return; }
  if (op == "HELP") {
    bleReplyRaw("OK commands:");
    bleReplyRaw("HELP|STATUS|PING|SCAN");
    bleReplyRaw("WIFI <ssid> <pass>|WIFIRECONN");
    bleReplyRaw("WEATHER <key> <city>|CITY <name>");
    bleReplyRaw("VIEW 0|1|2|3|CUSTOM <text>");
    bleReplyRaw("REFRESH|RECONFIG|IMAGE|IMGDEL");
    bleReplyRaw("SCHDUMP|SCHROWS <n>|SCHTITLE <t>");
    bleReplyRaw("SCHHEAD <h1|..|h6>|SCHPER <r> <name>");
    bleReplyRaw("SCHROW <r> <s1|..|s5>|SCHCELL <r> <c> <t>|SCHSAVE|SCHLOAD");
    bleReplyRaw("IMGBEGIN 30000|IMGEND <crc32>");   // v2.3: 数据走 e8f10004 WriteNR 特征
    return;
  }
  if (op == "STATUS") {
    bleReplyRaw("OK STATUS");
    snprintf(buf, sizeof(buf), "NAME=%s PAIR=0", bleDevName.c_str()); bleReplyRaw(buf);
    snprintf(buf, sizeof(buf), "WIFI=%d SSID=%s RSSI=%d", (int)(WiFi.status()==WL_CONNECTED),
             wifiCfg.ssid, (int)(WiFi.status()==WL_CONNECTED ? WiFi.RSSI() : 0)); bleReplyRaw(buf);
    snprintf(buf, sizeof(buf), "IP=%s", deviceIp); bleReplyRaw(buf);
    snprintf(buf, sizeof(buf), "PAGE=%s VIEW=%d BUSY=%d", pageName(curPage), viewMode, (int)edpIsBusy()); bleReplyRaw(buf);
    snprintf(buf, sizeof(buf), "CITY=%s KEYSET=%d", weatherCfg.city, (int)(weatherCfg.key[0]!=0)); bleReplyRaw(buf);
    snprintf(buf, sizeof(buf), "TIME=%d LASTFETCH=%ld", (int)timeReady, (long)lastFetchKey); bleReplyRaw(buf);
    snprintf(buf, sizeof(buf), "FLASH_KB=%u HEAP_KB=%u", (unsigned)(ESP.getFlashChipSize()/1024), (unsigned)(ESP.getFreeHeap()/1024)); bleReplyRaw(buf);
    return;
  }
  if (op == "SCAN") {
    if (!bleScanPending) { bleScanPending = true; bleScanStart = true; }
    bleReplyRaw("OK SCANNING"); return;
  }
  if (op == "WIFIRECONN") {
    wifiReconnectReqAt = millis();
    wifiReconnectReq = true;
    bleReplyRaw("OK WiFi reconnecting"); return;
  }
  if (op == "REFRESH") { bleReplyRaw("OK restarting & fetching"); bleRestartAt=millis()+700; bleRestartPending=true; return; }
  if (op == "RECONFIG") {
    LittleFS.remove(WIFI_CFG_PATH);
    bleReplyRaw("OK AP mode, restarting");
    bleRestartAt=millis()+700; bleRestartPending=true; return;
  }
  if (op == "WIFI") {
    int s = rest.indexOf(' ');
    String ssid = (s < 0) ? rest : rest.substring(0, s);
    String pass = (s < 0) ? "" : rest.substring(s+1);
    ssid.trim();
    if (!ssid.length()) { bleReplyRaw("ERR usage: WIFI <ssid> <pass>"); return; }
    saveWiFiCfg(ssid, pass);
    bleReplyRaw("OK WIFI saved; restarting");
    bleRestartAt=millis()+700; bleRestartPending=true; return;
  }
  if (op == "WEATHER") {
    int s = rest.indexOf(' ');
    if (s < 1) { bleReplyRaw("ERR usage: WEATHER <key> <city>"); return; }
    String key = rest.substring(0, s); String city = rest.substring(s+1); city.trim();
    File f = LittleFS.open(WEATHER_CFG_PATH, "w");
    if (f) { f.println(key); f.println(city); f.close(); }
    strncpy(weatherCfg.key, key.c_str(), sizeof(weatherCfg.key)-1);
    if (city.length()) strncpy(weatherCfg.city, city.c_str(), sizeof(weatherCfg.city)-1);
    bleReplyRaw("OK weather cfg saved; use REFRESH to fetch"); return;
  }
  if (op == "CITY") {
    if (!rest.length()) { bleReplyRaw("ERR usage: CITY <name>"); return; }
    File f = LittleFS.open(WEATHER_CFG_PATH, "w");
    if (f) { f.println(weatherCfg.key); f.println(rest); f.close(); }
    strncpy(weatherCfg.city, rest.c_str(), sizeof(weatherCfg.city)-1);
    bleReplyRaw("OK city saved; use REFRESH to fetch"); return;
  }
  if (op == "VIEW") {
    int m = rest.toInt();
    if (m<0 || m>3) { bleReplyRaw("ERR view must be 0/1/2/3"); return; }
    viewMode = m; saveViewCfg(); forceRedraw = true;
    snprintf(buf, sizeof(buf), "OK view=%d", m); bleReplyRaw(buf); return;
  }
  if (op == "IMAGE") {
    File f = LittleFS.open(IMAGE_PATH, "r");
    bool ok = f && f.size() == IMG_TOTAL;
    if (f) f.close();
    if (ok) { snprintf(buf, sizeof(buf), "IMAGE=OK SIZE=%u", (unsigned)IMG_TOTAL); bleReplyRaw(buf); }
    else bleReplyRaw("IMAGE=NONE");
    return;
  }
  if (op == "IMGDEL") {
    LittleFS.remove(IMAGE_PATH);
    if (viewMode == 3) { viewMode = 2; saveViewCfg(); }
    forceRedraw = true;
    bleReplyRaw("OK image deleted");
    return;
  }
  // ---- v2.3 图片直传: IMGBEGIN 30000 -> 手机往 IMG 特征写 30000B -> IMGEND <CRC32> ----
  if (op == "IMGBEGIN") {
    long total = rest.toInt();
    if (total != (long)IMG_TOTAL) {
      snprintf(buf, sizeof(buf), "ERR IMGBEGIN expects %u", (unsigned)IMG_TOTAL); bleReplyRaw(buf); return;
    }
    if (!canvasPool) initCanvasPool();   // 兜底: 极端情况下开机分配失败则再试一次
    if (!canvasPool) {
      snprintf(buf, sizeof(buf), "ERR no memory (%u free)", (unsigned)ESP.getFreeHeap()); bleReplyRaw(buf); return;
    }
    if (edpIsBusy()) { bleReplyRaw("ERR busy refreshing, retry"); return; }  // 画布池正被绘制占用
    bleLock();
    imgBlePos = 0; imgBleOverflow = false; imgBleActive = true;
    bleUnlock();
    snprintf(buf, sizeof(buf), "OK IMGBEGIN %u", (unsigned)IMG_TOTAL); bleReplyRaw(buf); return;
  }
  if (op == "IMGEND") {
    String hexIn = rest; hexIn.trim(); hexIn.toUpperCase();
    size_t got; bool active, overflow;
    bleLock();
    got = imgBlePos; active = imgBleActive; overflow = imgBleOverflow;
    imgBleActive = false;   // 先停收, 缓冲内容此后固定, 可安全在锁外校验/写盘
    bleUnlock();
    if (!active) { bleReplyRaw("ERR IMGEND without IMGBEGIN"); return; }
    if (overflow || got != IMG_TOTAL) {
      snprintf(buf, sizeof(buf), "ERR image size %u/%u", (unsigned)got, (unsigned)IMG_TOTAL); bleReplyRaw(buf); return;
    }
    if (!canvasPool) { bleReplyRaw("ERR image buffer missing"); return; }
    uint32_t crc = crc32Buf(canvasPool, IMG_TOTAL);
    char crcHex[16];
    snprintf(crcHex, sizeof(crcHex), "%08lX", (unsigned long)crc);
    if (hexIn.length() && hexIn != String(crcHex)) {
      snprintf(buf, sizeof(buf), "ERR crc mismatch calc=%s got=%s", crcHex, hexIn.c_str()); bleReplyRaw(buf);
      Serial.printf("BLE image crc mismatch calc=%s got=%s\n", crcHex, hexIn.c_str()); Serial.flush();
      return;
    }
    bool ok = false;
    LittleFS.remove(IMAGE_TMP_PATH);
    File f = LittleFS.open(IMAGE_TMP_PATH, "w");
    if (f) {
      size_t w = f.write(canvasPool, IMG_TOTAL);
      f.close();
      ok = (w == IMG_TOTAL);
    }
    if (ok) {
      LittleFS.remove(IMAGE_PATH);
      ok = LittleFS.rename(IMAGE_TMP_PATH, IMAGE_PATH);
    }
    if (ok) {
      File chk = LittleFS.open(IMAGE_PATH, "r");
      ok = chk && chk.size() == IMG_TOTAL;
      if (chk) chk.close();
    }
    if (!ok) {
      LittleFS.remove(IMAGE_TMP_PATH);
      bleReplyRaw("ERR image save failed"); return;
    }
    viewMode = 3; saveViewCfg(); forceRedraw = true;   // 与网页上传一致: 切图片页并全刷
    snprintf(buf, sizeof(buf), "OK image saved %u crc=%s", (unsigned)IMG_TOTAL, crcHex);
    bleReplyRaw(buf);
    Serial.printf("BLE image saved %u bytes crc=%s\n", (unsigned)IMG_TOTAL, crcHex); Serial.flush();
    return;
  }
  if (op == "CUSTOM") {
    File f = LittleFS.open("/custom.txt", "w");
    if (f) { f.println(rest); f.close(); }
    strncpy(custText, rest.c_str(), sizeof(custText)-1);
    forceRedraw = true; bleReplyRaw("OK custom saved"); return;
  }
  if (op == "SCHDUMP") {
    snprintf(buf, sizeof(buf), "TITLE %s", SCH_TITLE); bleReplyRaw(buf);
    String hs; for (int c=0;c<6;c++) { if(c) hs+='|'; hs+=HEAD[c]; }
    bleReplyRaw("HEAD " + hs);
    String ps; for (int r=0;r<schRows;r++) { if(r) ps+='|'; ps+=PERIODS[r]; }
    bleReplyRaw("PERIODS " + ps);
    snprintf(buf, sizeof(buf), "ROWS %d", schRows); bleReplyRaw(buf);
    for (int r=0;r<schRows;r++) {
      String row;
      for (int c=0;c<SCH_COLS;c++) { if(c) row+='|'; row+=sched[r][c]; }
      snprintf(buf, sizeof(buf), "ROW %d ", r); bleReplyRaw(String(buf) + row);
    }
    bleReplyRaw("SCHDUMP_END"); return;
  }
  if (op == "SCHLOAD") { loadSchedule(); loadHeadCfg(); bleReplyRaw("OK reloaded"); return; }
  if (op == "SCHSAVE") { saveScheduleFiles(); saveHeadFiles(); forceRedraw = true; bleReplyRaw("OK schedule saved & redraw"); return; }
  if (op == "SCHROWS") {
    int n = rest.toInt();
    if (n<1 || n>SCH_MAX_ROWS) { bleReplyRaw("ERR rows 1..10"); return; }
    schRows = n; bleReplyRaw("OK rows set (not saved)"); return;
  }
  if (op == "SCHTITLE") {
    String v = rest; v.trim();
    if (!v.length()) v = SCH_TITLE_DEFAULT;   // 留空恢复默认标题, 避免屏幕上标题空白
    strncpy(SCH_TITLE, v.c_str(), sizeof(SCH_TITLE)-1);
    bleReplyRaw("OK title set (not saved)"); return;
  }
  if (op == "SCHHEAD") { bleSplitPipe(rest, HEAD[0], 6, 16); bleReplyRaw("OK head set (not saved)"); return; }
  if (op == "SCHPER") {
    int s = rest.indexOf(' ');
    if (s < 1) { bleReplyRaw("ERR usage: SCHPER <r> <name>"); return; }
    int r = rest.substring(0, s).toInt();
    if (r<0 || r>=SCH_MAX_ROWS) { bleReplyRaw("ERR row 0..9"); return; }
    strncpy(PERIODS[r], rest.substring(s+1).c_str(), sizeof(PERIODS[r])-1);
    bleReplyRaw("OK period set (not saved)"); return;
  }
  if (op == "SCHROW") {
    int s = rest.indexOf(' ');
    if (s < 1) { bleReplyRaw("ERR usage: SCHROW <r> <s1|..|s5>"); return; }
    int r = rest.substring(0, s).toInt();
    if (r<0 || r>=schRows) { bleReplyRaw("ERR row out of range"); return; }
    bleSplitPipe(rest.substring(s+1), sched[r][0], SCH_COLS, 16);
    bleReplyRaw("OK row set (not saved)"); return;
  }
  if (op == "SCHCELL") {
    int s1 = rest.indexOf(' ');
    if (s1 < 1) { bleReplyRaw("ERR usage: SCHCELL <r> <c> <text>"); return; }
    int r = rest.substring(0, s1).toInt();
    String tail = rest.substring(s1+1);
    int s2 = tail.indexOf(' ');
    if (s2 < 1) { bleReplyRaw("ERR usage: SCHCELL <r> <c> <text>"); return; }
    int c = tail.substring(0, s2).toInt();
    String v = tail.substring(s2+1); v.trim();
    if (r<0 || r>=schRows || c<0 || c>=SCH_COLS) { bleReplyRaw("ERR cell out of range"); return; }
    strncpy(sched[r][c], v.c_str(), sizeof(sched[r][c])-1);
    bleReplyRaw("OK cell set (not saved)"); return;
  }
  bleReplyRaw("ERR unknown cmd; HELP");
}
// 注意: 这里只做收包缓存, 不解析/执行命令。
// 命令执行(写 LittleFS/刷新屏幕/改课表)统一放到主循环 bleLoop() 里执行,
// 避免在 NimBLE 回调任务里写文件导致栈溢出/崩溃重启。
static void bleOnWrite(BLECharacteristic c, const BLEConnInfo &conn)
{
  String v = c.getStringValue();
  bleLock();
  bleRxBuf += v;
  if (bleRxBuf.length() > 4096) bleRxBuf = "";
  bleUnlock();
}
// 图片数据特征(e8f10004)写入回调: 只把分块 memcpy 进 30KB 缓冲, 不做任何解析/写盘,
// 避免在 NimBLE 回调任务里长时间阻塞。
static void bleImgOnWrite(BLECharacteristic c, const BLEConnInfo &conn)
{
  size_t len = 0;
  const uint8_t* p = c.getValue(&len);
  if (!p || !len) return;
  bleLock();
  if (imgBleActive && canvasPool && !imgBleOverflow) {
    if (imgBlePos + len <= IMG_TOTAL) {
      memcpy(canvasPool + imgBlePos, p, len);
      imgBlePos += len;
    } else {
      imgBleOverflow = true;
    }
  }
  bleUnlock();
}
// 在主循环上下文解析并执行已收到的 BLE 命令
static void bleProcessRx()
{
  if (!bleClientConnected) return;
  for (int n=0; n<4; n++) {
    String line;
    bleLock();
    int p = bleRxBuf.indexOf('\n');
    if (p < 0) { bleUnlock(); break; }
    line = bleRxBuf.substring(0, p);
    bleRxBuf.remove(0, p+1);
    bleUnlock();
    bleHandleLine(line);
  }
}
// 多设备区分: 广播名带芯片基础 MAC 后 4 位(十六进制大写, 与 USB 序列号/STA MAC 一致),
// 例如 MAC 84:C7:BB:56:11:C4 -> ESP32C3-EPaper-11C4; 20 字节, 可完整放入扫描响应(≤29)。
// 注意 getEfuseMac() 低 48 位按小端存放: [84,C7,BB,56,11,C4] -> 0xC41156BBC784,
// 所以第 5、6 字节在 bit32..39 与 bit40..47, 需交换后按 MAC 字符串顺序输出。
static String makeBleDeviceName()
{
  uint64_t mac = ESP.getEfuseMac();
  unsigned tail = (unsigned)(((mac >> 32) & 0xFF) << 8 | ((mac >> 40) & 0xFF));
  char b[32];
  snprintf(b, sizeof(b), "ESP32C3-EPaper-%04X", tail);
  return String(b);
}
static void bleInit()
{
  bleMutex = xSemaphoreCreateMutex();
  bleDevName = makeBleDeviceName();
  BTStatus st = BLE.begin(bleDevName);
  if (!st) { Serial.printf("BLE begin FAILED: %s\n", st.toString()); Serial.flush(); return; }
  // v2.3: 优先协商 247 字节 ATT MTU(手机 wx.setBLEMTU(247) 发起交换), 图片数据每包可达 244B
  BTStatus mtuSt = BLE.setMTU(247);
  Serial.printf("BLE setMTU(247): %s\n", mtuSt ? "ok" : mtuSt.toString()); Serial.flush();
  // 免配对直连: 特征均为开放读写(WriteOpen/ReadOpen), 中心设备不会触发配对/配对码弹窗;
  // 保留原有 SMP 能力声明(仅当对端强制发起配对时才用到, 正常连接不涉及)。
  BLESecurity sec = BLE.getSecurity();
  sec.setStaticPassKey(123456);
  sec.setIOCapability(BLEIOCapability::DisplayOnly);
  sec.setAuthenticationMode(true, true, true);
  bleServer = BLE.createServer();
  if (!bleServer) { Serial.println("BLE createServer FAILED"); Serial.flush(); return; }
  bleServer.onConnect([](BLEServer s, const BLEConnInfo &conn) {
    bleClientConnected = true;
    bleLock(); bleRxBuf = ""; bleTxBuf = ""; imgBleActive = false; imgBlePos = 0; imgBleOverflow = false; bleUnlock();
    Serial.printf("BLE connected: %s\n", conn.getAddress().toString().c_str()); Serial.flush();
  });
  bleServer.onDisconnect([](BLEServer s, const BLEConnInfo &conn, uint8_t reason) {
    bleClientConnected = false;
    bleLock(); bleRxBuf = ""; bleTxBuf = ""; imgBleActive = false; imgBlePos = 0; imgBleOverflow = false; bleUnlock();
    Serial.printf("BLE disconnected reason=0x%02X\n", reason); Serial.flush();
    s.startAdvertising();
  });
  BLEService svc = bleServer.createService(BLE_SVC_UUID);
  if (!svc) { Serial.println("BLE createService FAILED"); Serial.flush(); return; }
  bleRxChr = svc.createCharacteristic(BLE_RX_UUID, BLEProperty::Write, BLE_RX_PERM);
  // Core 4.x 要求 Notify 特征同时声明 Read 属性, 否则 CCCD 校验失败
  bleTxChr = svc.createCharacteristic(BLE_TX_UUID, BLEProperty::Read | BLEProperty::Notify, BLE_TX_PERM);
  // v2.3 图片数据特征: 同时声明 WriteNR(无响应写, 高速) 与 Write(有响应写), 手机端按能力选用
  bleImgChr = svc.createCharacteristic(BLE_IMG_UUID, BLEProperty::WriteNR | BLEProperty::Write, BLE_RX_PERM);
  if (!bleRxChr || !bleTxChr || !bleImgChr) {
    Serial.printf("BLE createCharacteristic FAILED rx=%d tx=%d img=%d\n", (int)(bool)bleRxChr, (int)(bool)bleTxChr, (int)(bool)bleImgChr);
    Serial.flush(); return;
  }
  bleRxChr.onWrite(bleOnWrite);
  bleImgChr.onWrite(bleImgOnWrite);
  st = bleServer.start();
  if (!st) { Serial.printf("BLE server start FAILED: %s\n", st.toString()); Serial.flush(); return; }
  BLEAdvertising adv = BLE.getAdvertising();
  adv.addServiceUUID(BLE_SVC_UUID);
  st = adv.start();
  if (!st) { Serial.printf("BLE adv start FAILED: %s\n", st.toString()); Serial.flush(); return; }
  bleReady = true;
  Serial.printf("BLE ready: %s (no pairing code)\n", bleDevName.c_str()); Serial.flush();
}
static void bleFlushChunks()
{
  if (!bleReady || !bleClientConnected || !bleTxChr || bleTxChr.getSubscribedCount() == 0) return;
  if (millis() - bleTxLastMs < 12) return;
  bleLock();
  if (!bleTxBuf.length()) { bleUnlock(); return; }
  // 默认 ATT MTU 23 -> 通知负载 20 字节。不能把 UTF-8 多字节字符(中文 3 字节)截成两半:
  // 手机端逐包解码时断在中间的字符会变成 "�"(如 昆明→��明、语文→�文)。
  // 若第 20 字节落在某个字符的延续字节(10xxxxxx)上, 就回退到该字符起始处再切。
  int n = (bleTxBuf.length() < 20) ? (int)bleTxBuf.length() : 20;
  if (n < (int)bleTxBuf.length()) {
    while (n > 1 && (((uint8_t)bleTxBuf[n]) & 0xC0) == 0x80) n--;
  }
  String part = bleTxBuf.substring(0, n);
  bleTxBuf.remove(0, n);
  bleUnlock();
  bleTxChr.setValue(part);
  bleTxChr.notify();
  bleTxLastMs = millis();
}
static void bleLoop()
{
  if (bleRestartPending && millis() >= bleRestartAt) ESP.restart();
  if (!bleReady) return;
  bleProcessRx();   // 主循环执行 BLE 命令(文件写入等必须在主循环任务里做)
  // 主动扫描(broadcast=false, passive=false, 150ms/信道)。
  // 旧代码 scanNetworks(true,false,1,false) 把 1 当成 passive、false 当成 0ms/信道,
  // 相当于只被动监听了 0 毫秒, 结果永远扫不到任何 WiFi。
  if (bleScanPending && bleScanStart) {
    if (!scanPending) {
      bleScanStart = false;
      WiFi.scanDelete();
      Serial.println("BLE WiFi scan start"); Serial.flush();
      WiFi.scanNetworks(true, false, false, 150);
    }
  }
  if (bleScanPending) {
    int n = WiFi.scanComplete();   // -1 进行中, -2 失败
    if (n >= 0 || n == -2) {
      bleScanPending = false;
      Serial.printf("BLE WiFi scan done n=%d\n", n); Serial.flush();
      int cnt = (n > 12) ? 12 : (n < 0 ? 0 : n);
      for (int i=0; i<cnt; i++) {
        String ssid = WiFi.SSID(i);
        if (!ssid.length()) continue;
        char b[128];
        snprintf(b, sizeof(b), "NET %d|%s|%ld|%d", i, ssid.c_str(), (long)WiFi.RSSI(i),
                 (int)(WiFi.encryptionType(i) != WIFI_AUTH_OPEN));
        bleReply(b);
      }
      if (n == -2) bleReply("SCAN_ERR failed");
      bleReply("SCAN_DONE");
      WiFi.scanDelete();
    }
  }
  bleFlushChunks();
}

// 管理页通用命令接口: /cmd?c=STATUS 等, 与 BLE 命令共用同一套解析与回执
static void handleCmdApi()
{
  String cmd = server.hasArg("c") ? server.arg("c") : "";
  cmd.trim();
  String out;
  if (cmd.length()) {
    bleLock();
    cmdOut = &out;
    bleHandleLine(cmd);
    cmdOut = nullptr;
    bleUnlock();
  } else {
    out = "ERR empty cmd";
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain; charset=utf-8", out);
}

void setup()
{
  Serial.begin(115200); delay(200);
  Serial.println("=== U8G2 WEATHER CALENDAR (ESP32-C3) ==="); Serial.flush();
  Serial.printf("chip=%s flash=%uMB heap=%u\n", ESP.getChipModel(),
                (unsigned)(ESP.getFlashChipSize() >> 20), (unsigned)ESP.getFreeHeap());
  Serial.flush();

  SPI.begin(PIN_SCK, -1, PIN_MOSI, EPD_CS);   // MISO 不接, 显式指定 C3 引脚
  display.init(115200);
  display.epd2.selectFastFullUpdate(false);  // 干净全刷波形(0xF7)防残影

  if (!LittleFS.begin()) { LittleFS.format(); LittleFS.begin(); }
  loadCustomText();   // 右上角保留区内容: /custom.txt, 不存在则用默认
  loadSchedule();     // 课程表: /schedule.txt, 不存在则用默认 (先读行数)
  loadHeadCfg();      // 课程表表头: /head.cfg, 不存在则用默认
  loadViewCfg();      // 页面模式: /view.cfg
  loadWeatherCfg();   // 天气: /weather.cfg (Key+城市)
  { File lf = LittleFS.open("/lastfetch", "r");
    if (lf) { lastFetchKey = lf.readString().toInt(); lf.close(); } }
  Serial.printf("heap after FS/cfg: %u\n", (unsigned)ESP.getFreeHeap()); Serial.flush();
  // 独立全刷任务常驻: 全刷期间主循环持续服务 Web/BLE; 开机首刷仍由 setup 同步完成
  edpSem = xSemaphoreCreateBinary();
  xTaskCreate(edpDrawTask, "edp_draw", 8192, nullptr, 1, nullptr);   // C3 单核

  // C3 内存顺序: 先 WiFi + 取数, 再启动 BLE.
  // NimBLE 常驻要吃掉 ~95KB 堆, 若先开 BLE 再 TLS 握手, 剩余 ~65KB 会让和风 HTTPS 连接超时
  // (实测 connect 31s 后 failed); 在 BLE 启动前取数堆有 ~160KB, TLS 可正常握手。
  bool wifiOk = connectWiFi();
  bool synced = false;
  time_t now = 0;
  struct tm today;
  if (wifiOk) {
    Serial.print("WiFi connected: "); Serial.println(WiFi.localIP()); Serial.printf("heap after WiFi: %u\n", (unsigned)ESP.getFreeHeap()); Serial.flush();
    updateDeviceIp();
    startManagePortal();   // STA 管理页: 192.168.x.x (编辑课表/切换页面)
    synced = syncTime();
    if (synced) {
      timeReady = true;
      now = time(nullptr);
      today = *localtime(&now);   // 值拷贝, 避免共享 buffer 污染
      curPage = desiredPage(&today);
      // 开机联网取数一次(和风天气+AQI+月相 + tiax 宜忌), 写入 /weather.cache
      doFetch(&today, now);
      Serial.printf("heap after fetch: %u\n", (unsigned)ESP.getFreeHeap()); Serial.flush();
    }
  }

  // 画布池常驻: 必须在 BLE 启动前分配(此后堆被 NimBLE 切碎, 30KB 连续块可能拿不到)
  initCanvasPool();
  Serial.printf("canvas pool=%p heap=%u\n", (void*)canvasPool, (unsigned)ESP.getFreeHeap()); Serial.flush();
  bleInit();    // BLE 常开: 配网阶段也可用手机蓝牙配置, 失败则降级为仅 Web 后台
  Serial.printf("heap after BLE: %u\n", (unsigned)ESP.getFreeHeap()); Serial.flush();

  if (wifiOk) {
    if (synced) {
      lastDrawDay = localDayIndex(&today);
      if (curPage == 1) {
        drawSchedulePage();
      } else if (curPage == 2) {
        drawImagePage();
      } else {
        loadWeatherCache(now);
        drawPage(&today, now);
      }
    } else {
      drawStatusPage("NTP 同步失败", "60 秒后重试");
    }
  } else {
    // 屏幕显示具体失败原因, 便于用户判断是没保存配置还是密码/信号问题
    if (wifiFailReason == 2) drawStatusPage("WiFi连接失败", "检查密码 或重配网");
    else                     drawStatusPage("等待配网", "AP: ESP32C3-EPaper");
    startConfigPortal();     // 开热点配网(AP+STA) + 扫描
  }
}

void loop()
{
  if (apMode) {
    dnsServer.processNextRequest();
    server.handleClient();
    if (scanPending) {
      int n = WiFi.scanComplete();
      if (n >= 0) {              // 扫描完成
        scanPending = false;
        collectScanResults(n);
      } else if (n == -2) {      // 扫描失败, 恢复页面让用户手动输入
        scanPending = false;
      }
      // n == -1 表示仍在扫描, 继续等待
    }
    bleLoop();
    delay(20);
    return;
  }

  if (webServerActive) server.handleClient();   // STA 管理页请求
  bleLoop();
  wifiWatchdog();   // WiFi 掉线自动重连, 并同步最新 IP

  if (!timeReady && WiFi.status()==WL_CONNECTED && millis()-lastNtpTry > 60000) {
    lastNtpTry = millis();
    if (syncTime()) timeReady = true;
  }

  if (timeReady) {
    time_t now = time(nullptr);
    struct tm today = *localtime(&now);   // 值拷贝, 避免共享静态 buffer 被绘制内的 localtime 污染
    int want = desiredPage(&today);
    int day  = localDayIndex(&today);
    bool dirty = false;

    // 每天 07:00 / 12:30 / 18:00 联网取数一次: 温度/AQI/月相/宜忌全部更新
    // C3: 运行中 BLE 常驻占 ~95KB 堆, 此时做 TLS 握手会超时; 改为重启后由 setup 在
    // 启动 BLE 之前取数(见 setup 注释). 重启后 fetchKey 已更新, 不会反复重启。
    if (weatherCfg.key[0] && fetchSlot(&today) > 0 && fetchKey(&today) > lastFetchKey) {
      Serial.println("C3: restart to fetch (clean heap before BLE)"); Serial.flush();
      delay(50);
      ESP.restart();
    }
    // 跨天: 同样重启取当天数据(日期/农历/节气/倒计时/周数全部重算)
    if (lastDrawDay > 0 && day != lastDrawDay) {
      Serial.println("C3: new day, restart to fetch"); Serial.flush();
      delay(50);
      ESP.restart();
    }

    // 页面切换(时段变化/管理页手动)、跨天或管理页请求刷新时, 交给独立任务全刷
    // curPage 立即前移, 避免 17 秒全刷期间主循环反复入队造成重复全刷
    // 图片经 BLE 写入画布池期间不要启动绘制(否则会覆盖同一块内存), 上传完再触发
    if (!imgBleActive && (dirty || want != curPage || forceRedraw)) {
      forceRedraw = false;
      if (!edpIsBusy() || edpReqWant != want) requestDraw(want, &today, now);
      curPage = want;
      lastDrawDay = day;
    }
    // 兜底: 若开机时画布池偶发分配失败, 每 5 秒静默重试一次
    if (!canvasPool && millis() - lastPoolRetry > 5000) {
      lastPoolRetry = millis();
      initCanvasPool();
    }
  }
  delay(25);   // 高频轮询让 BLE 通知分片保持稳定吞吐 (~1.6KB/s)
}
