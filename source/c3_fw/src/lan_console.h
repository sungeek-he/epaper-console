// 自动生成，请勿手改：由 tools/build_lan_console.py 从 tools/lan_console.html 生成
#pragma once
#include <Arduino.h>
static const char LAN_CONSOLE_HTML[] PROGMEM = R"LANCON_HTML_END(<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32C3-EPaper 局域网控制台</title>
<style>
:root{--bg:#f4f5f7;--card:#fff;--fg:#1f2328;--muted:#656d76;--line:#d8dee4;--accent:#0969da;--ok:#1a7f37;--warn:#9a6700;--err:#cf222e;--soft:#eef1f4}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:14px/1.5 -apple-system,BlinkMacSystemFont,"Microsoft YaHei",sans-serif}
.wrap{max-width:480px;margin:0 auto;padding:12px}
.topbar{display:flex;align-items:center;justify-content:space-between;gap:8px;margin-bottom:6px}
.topbar .right{display:flex;gap:6px;align-items:center;margin-left:auto}
body.standalone .only-wifi{display:none !important}
body.standalone #mswitch{display:none}
body.standalone #b-discover2{display:none}
body.direct #mswitch,body.direct #hostTag{display:none}
body.direct #mydev{display:none}
h1{font-size:16px;margin:0 0 10px;font-weight:600}
.mswitch{display:inline-flex;align-items:center;background:var(--soft);border:1px solid var(--line);border-radius:999px;padding:2px;flex:0 0 auto}
.mswitch button{border:0;border-radius:999px;padding:5px 14px;font-size:12px;font-weight:600;background:transparent;color:var(--muted);cursor:pointer}
.mswitch button.on{background:var(--accent);color:#fff}
body[data-mode="wifi"] .only-ble{display:none !important}
body[data-mode="ble"] .only-wifi{display:none !important}
.badge{font-size:12px;padding:3px 10px;border-radius:999px;background:var(--soft);color:var(--muted)}
.badge.on{background:#dafbe1;color:var(--ok)}
.badge.err{background:#ffebe9;color:var(--err)}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px;margin-bottom:12px}
h2{font-size:14px;margin:0 0 10px;font-weight:600}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.kv{background:var(--soft);border-radius:8px;padding:8px 10px}
.kv .k{font-size:11px;color:var(--muted)}
.kv .v{font-size:13px;font-weight:600;word-break:break-all}
label{display:block;font-size:12px;color:var(--muted);margin:10px 0 4px}
input,select,button,textarea{font:inherit}
input,select{width:100%;padding:8px 10px;border:1px solid var(--line);border-radius:8px;background:var(--card);color:var(--fg)}
.row{display:flex;gap:8px;margin-top:8px}
.row>*{flex:1}
button{padding:8px 12px;border:1px solid var(--line);border-radius:8px;background:var(--card);color:var(--fg);cursor:pointer}
button.primary{background:var(--accent);border-color:var(--accent);color:#fff}
button.danger{color:var(--err)}
button:disabled{opacity:.5;cursor:not-allowed}
.tabs{display:flex;gap:6px;background:var(--soft);border:1px solid var(--line);border-radius:12px;padding:4px;margin-bottom:14px}
.tabs button{flex:1;min-width:0;border:0;border-radius:9px;padding:11px 4px;background:transparent;color:#57606a;font-size:15px;font-weight:600;letter-spacing:.3px;cursor:pointer;transition:background .15s,color .15s,box-shadow .15s}
.tabs button:not(.active):hover{background:#e3e8ee;color:var(--fg)}
.tabs button.active{background:var(--accent);color:#fff;font-weight:700;box-shadow:0 2px 6px rgba(9,105,218,.35)}
.pane{display:none}.pane.active{display:block}
#log{height:120px;overflow:auto;background:#161b22;color:#e6edf3;border-radius:8px;padding:8px;font:12px/1.5 Consolas,monospace;white-space:pre-wrap}
table{width:100%;border-collapse:collapse;font-size:12px;table-layout:fixed}
th,td{border:1px solid var(--line);padding:5px 3px;text-align:center;word-break:break-all}
th{background:var(--soft)}
td.cell{cursor:pointer}
td.cell:hover{background:#ddf4ff}
.pcell{padding:3px 2px !important;vertical-align:top}
.pname{width:100%;padding:3px 1px;border:1px solid var(--line);border-radius:5px;background:#fff;font-size:12px;font-weight:700;text-align:center;color:var(--fg)}
.pname:hover{border-color:#b6d4fe}
.pname:focus{border-color:var(--accent);box-shadow:0 0 0 2px rgba(9,105,218,.15);outline:none}
.pbtns{display:flex;gap:3px;margin-top:3px}
.mini{padding:0;height:20px;line-height:18px;font-size:12px;border-radius:5px;flex:1}
.mini.add{color:var(--accent);border-color:#b6d4fe;background:#eef5ff;font-weight:700}
.mini.del{color:var(--err);border-color:#ffcecb;background:#fff3f2;font-weight:700}
.muted{color:var(--muted);font-size:12px}
.tip{background:#fff8c5;border:1px solid #d4a72c;border-radius:8px;padding:8px 10px;font-size:12px;color:#6b4e00;margin-bottom:12px}
.env{font-size:12px;padding:8px 10px;border-radius:8px;margin-bottom:10px;background:#dafbe1;border:1px solid #4ac26b;color:#1a7f37}
.env.wifi{background:#ddf4ff;border-color:#54aeff;color:#0550ae}
.env.bad{background:#ffebe9;border-color:#ff8182;color:#cf222e}
.ch{display:flex;justify-content:space-between;align-items:center;gap:8px;padding:8px 10px;border-radius:8px;background:var(--soft);margin-bottom:8px;border:1px solid transparent}
.ch.on{border-color:var(--accent);background:#f0f7ff}
.ch .n{font-weight:600;font-size:13px}
.ch .s{font-size:12px;color:var(--muted)}
.ch .s.on{color:var(--ok);font-weight:600}
.ch .s.err{color:var(--err);font-weight:600}
.prog{height:8px;background:var(--soft);border-radius:999px;overflow:hidden;margin-top:8px}
.prog i{display:block;height:100%;width:0;background:var(--accent);transition:width .4s}
/* 图片页签 */
.imgdrop{border:1px dashed #b6c2cf;border-radius:10px;padding:18px 10px;text-align:center;color:var(--muted);background:#fafbfc;cursor:pointer;font-size:13px;margin-top:6px}
.imgdrop.over{border-color:var(--accent);background:#eef5ff;color:var(--accent)}
#img-preview{display:block;width:100%;height:auto;margin-top:10px;border:1px solid var(--line);border-radius:8px;background:#fff}
.imggrid{display:grid;grid-template-columns:1fr 1fr;gap:0 10px}
.imggrid label{margin:10px 0 4px}
.chkline{display:flex;gap:14px;align-items:center;padding:7px 0}
.chkline label{margin:0;font-weight:400;display:flex;align-items:center;gap:5px;color:var(--fg);cursor:pointer}
.chkline input[type=checkbox]{width:16px;height:16px;padding:0;margin:0;flex:none;accent-color:var(--accent)}
.dirbtns{display:flex;gap:6px;margin-top:8px}
.dirbtns button{flex:1;padding:6px 4px;font-size:12px}
input[type=range]{padding:0;height:28px}
.imgstate{display:flex;justify-content:space-between;align-items:center;gap:8px;padding:9px 10px;border-radius:8px;background:var(--soft);font-size:12px;margin-bottom:8px}
.imgstate b{font-size:13px}
.imgstate.on{background:#dafbe1;color:var(--ok)}
</style>
</head>
<body class="direct" data-mode="wifi">
<div class="wrap">
<div class="topbar">
  <div class="right"><span class="badge" id="hostTag">局域网直连</span><span id="badge" class="badge">设备离线</span></div>
</div>
<h1>墨水屏局域网控制台</h1>
<div id="env" class="env">环境检测中…</div>
<div id="last" class="muted" style="margin:0 0 10px">尚无通信记录</div>
<div id="warn" class="tip" style="display:none"></div>
<div class="tabs">
  <button class="active" data-tab="status">总览</button>
  <button data-tab="wifi">WiFi</button>
  <button data-tab="config">配置</button>
  <button data-tab="sched">课表</button>
  <button data-tab="image">图片</button>
</div>

<div id="pane-status" class="pane active">
  <div class="card" id="mydev">
    <h2>我的设备 <span class="muted" style="font-weight:400">（多台按位置备注，靠近哪台连哪台）</span></h2>
    <div class="row" style="margin-top:0">
      <select id="devsel" aria-label="设备列表"></select>
      <button id="connect" class="primary" style="flex:0 0 96px">连接蓝牙</button>
    </div>
    <div class="row only-ble">
      <button id="pick">搜索附近设备</button>
      <button id="devrename">重命名</button>
      <button id="devforget" class="danger">移除</button>
    </div>
    <p class="muted only-ble" style="margin:8px 0 0" id="blehint">免配对码。每台板子的蓝牙名带 MAC 后 4 位（如 ESP32C3-EPaper-11C4），首次用「搜索附近设备」选中即添加；之后在列表里选设备再点「连接蓝牙」。</p>
    <div class="ch only-wifi" style="margin-top:10px" id="row-wifi">
      <div><div class="n">WiFi 局域网</div><div class="s" id="ch-wifi">未探测</div></div>
      <button id="b-wifi-reconn" class="primary only-wifi">重连 WiFi</button>
    </div>
    <div class="row only-wifi" style="margin-top:0">
      <input id="devip" placeholder="设备 IP，如 192.168.100.20">
      <button id="b-testip" style="flex:0 0 56px">测试</button>
      <button id="b-discover" style="flex:0 0 76px">自动查找</button>
    </div>
    <div class="row only-wifi"><button id="b-open-dev">打开设备后台</button></div>
    <p class="muted only-wifi" style="margin:8px 0 0">WiFi 通道经本机 HTTPS 代理访问设备。设备掉线或换 IP 时点「重连 WiFi」/「自动查找」；若设备已丢失 WiFi，请切到蓝牙通道点「重连 WiFi」。</p>
  </div>
  <div class="card">
    <h2>设备状态</h2>
    <div class="grid">
      <div class="kv"><div class="k">WiFi</div><div class="v" id="s-wifi">—</div></div>
      <div class="kv"><div class="k">设备 IP</div><div class="v" id="s-ip">—</div></div>
      <div class="kv"><div class="k">当前显示</div><div class="v" id="s-page">—</div></div>
      <div class="kv"><div class="k">显示模式</div><div class="v" id="s-view">—</div></div>
      <div class="kv"><div class="k">刷新状态</div><div class="v" id="s-busy">—</div></div>
      <div class="kv"><div class="k">天气城市</div><div class="v" id="s-city">—</div></div>
      <div class="kv"><div class="k">API Key</div><div class="v" id="s-key">—</div></div>
      <div class="kv"><div class="k">时间同步</div><div class="v" id="s-time">—</div></div>
      <div class="kv"><div class="k">Flash / 堆</div><div class="v" id="s-mem">—</div></div>
    </div>
    <div class="row" style="margin-top:12px">
      <button id="b-view2">切到天气页</button>
      <button id="b-view1">切到课表页</button>
      <button id="b-view3">切到图片页</button>
    </div>
    <div class="row"><button id="b-refresh" class="primary">立即刷新并重新取数</button></div>
    <div id="refbox" style="display:none"><div id="reftext" class="muted">屏幕全刷中…</div><div class="prog"><i id="refbar"></i></div></div>
    <p class="muted">全刷约 17 秒；刷新期间网页仍可响应，完成后自动同步状态。</p>
  </div>
  <div class="card">
    <h2>通信记录</h2>
    <div id="log"></div>
    <div class="row"><input id="rawcmd" placeholder="高级：输入原始命令，如 HELP"><button id="b-raw" style="flex:0 0 64px">发送</button></div>
  </div>
</div>

<div id="pane-wifi" class="pane">
  <div class="card">
    <h2>当前 WiFi 连接</h2>
    <div class="kv"><div class="k">设备 WiFi 状态</div><div class="v" id="w-cur">—</div></div>
    <div class="row">
      <button id="b-wifi-reconn2">重连 WiFi</button>
      <button id="b-discover2">自动查找设备</button>
    </div>
    <p class="muted">重连 WiFi 直接作用于设备；若设备换到了新 IP，请用新地址重新打开本页。</p>
  </div>
  <div class="card">
    <h2>扫描并选择 WiFi</h2>
    <div class="row"><select id="wifisel"><option value="">扫描到的网络…</option></select><button id="b-scan" style="flex:0 0 64px">扫描</button></div>
    <label>WiFi 名称（可选中上方或手动输入，不含空格）</label>
    <input id="ssid" placeholder="例如 1802">
    <label>WiFi 密码（开放网络留空）</label>
    <input id="pass" type="password" placeholder="密码">
    <div class="row"><button id="b-wifi" class="primary">保存 WiFi 并重启</button></div>
    <p class="muted">扫描与保存直接作用于设备；保存 WiFi 后设备会重启并连接新网络，本页会短暂断开。扫描不到时可手动输入名称。</p>
  </div>
</div>

<div id="pane-config" class="pane">
  <div class="card">
    <h2>天气服务</h2>
    <label>和风 API Key（留空则只改城市）</label>
    <input id="qwkey" placeholder="留空不修改 Key">
    <label>城市名（20 个内置城市之一）</label>
    <select id="city"></select>
    <div class="row"><button id="b-weather">保存天气配置</button></div>
  </div>
  <div class="card">
    <h2>右上角留言与配网</h2>
    <input id="custom" placeholder="最多约 14 个汉字">
    <div class="row"><button id="b-custom">保存并刷新</button><button id="b-reconfig" class="danger">重新配网(AP)</button></div>
  </div>
</div>

<div id="pane-sched" class="pane">
  <div class="card">
    <h2>课程表编辑</h2>
    <label>课程表标题（屏幕上方红字，最多 12 字）</label>
    <input id="sch-title" maxlength="12">
    <label>表头（节次|一|二|三|四|五）</label>
    <input id="sch-head">
    <div class="muted" id="sch-count" style="margin-top:10px">共 8 节</div>
    <p class="muted" style="margin:4px 0 8px">点科目格改科目（每格最多 5 个汉字、留空清除）；点节次名直接改名；每行「＋」在该节下方插入一节、「×」删除该节整行。</p>
    <div id="sch-grid"></div>
    <div class="row" style="margin-top:10px"><button id="b-sch-add">＋ 在末尾增加一节</button></div>
    <div id="sch-dirty" class="tip" style="display:none;margin:10px 0 0">有未保存的修改，点下方「保存课表并刷新屏幕」后才会写入设备。</div>
    <div class="row" style="margin-top:12px">
      <button id="b-schsave" class="primary">保存课表并刷新屏幕</button>
      <button id="b-schload">放弃修改并重新读取</button>
    </div>
  </div>
</div>

<div id="pane-image" class="pane">
  <div class="card">
    <h2>设备里的图片</h2>
    <div class="imgstate" id="img-state"><b id="img-state-main">读取中…</b><span id="img-state-sub" class="muted"></span></div>
    <div class="row">
      <button id="b-img-show">切到图片页显示</button>
      <button id="b-img-del" class="danger">删除设备里的图片</button>
    </div>
    <p class="muted">图片常驻设备（/image.bin），切到别的页面后随时可以再切回来；每次切页或上传后全刷约 17 秒。</p>
  </div>
  <div class="card">
    <h2>上传新图片到墨水屏</h2>
    <p class="muted" style="margin-top:0">图片在手机/电脑浏览器里转成 400×300 三色点阵再上传（30,000 字节），设备只存点阵、不负责解码。支持 JPG / PNG / WebP / BMP；任意尺寸/比例默认<strong>自动满屏</strong>（按 400×300 居中裁切铺满整屏、不留白边），支持<strong>旋转 90°/180°/270°</strong> 与<strong>水平/垂直翻转</strong>，上传成功后设备自动切到图片页并全刷显示。</p>
    <input type="file" id="img-file" accept="image/*" style="display:none">
    <div class="imgdrop" id="img-drop">点击选择图片，或把图片拖到这里</div>
    <div class="imggrid">
      <div><label>颜色模式</label>
        <select id="img-mode"><option value="bwr">三色自动（黑/白/红）</option><option value="bw">纯黑白（抖动）</option></select></div>
      <div><label>适配方式</label>
        <select id="img-fit"><option value="cover">自动满屏（裁切铺满）</option><option value="contain">完整显示（留白）</option><option value="stretch">拉伸满屏（变形）</option></select></div>
      <div><label>显示方向（旋转）</label>
        <select id="img-rot"><option value="0">0°（原方向）</option><option value="90">顺时针 90°</option><option value="180">旋转 180°</option><option value="270">顺时针 270°</option></select></div>
      <div><label>镜像翻转</label>
        <div class="chkline">
          <label><input type="checkbox" id="img-fliph">水平翻转</label>
          <label><input type="checkbox" id="img-flipv">垂直翻转</label>
        </div></div>
      <div><label>灰度处理</label>
        <select id="img-dither"><option value="bayer">有序抖动（推荐）</option><option value="fs">误差扩散</option><option value="none">不抖动（硬阈值）</option></select></div>
      <div><label>红色灵敏度 <span id="img-red-val" class="muted">50</span></label>
        <input type="range" id="img-red" min="0" max="100" value="50" step="1"></div>
    </div>
    <canvas id="img-preview" width="400" height="300" aria-label="三色预览"></canvas>
    <div class="muted" id="img-info" style="margin-top:6px">尚未选择图片</div>
    <div class="row" style="margin-top:10px"><button id="img-upload" class="primary" disabled>上传并显示到墨水屏</button></div>
    <p class="muted">预览即屏幕上的实际效果（预览区就是整块 400×300 屏）：先按「显示方向」旋转/翻转，再按「适配方式」自动满屏。照片类建议「纯黑白 + 误差扩散」；带红字/红图的用「三色自动」，可拖灵敏度看变化。</p>
  </div>
</div>
</div>

<script>
const SVC='e8f10001-5a3c-4b7e-9d21-8c6f0a1b2c3d';
const TX ='e8f10003-5a3c-4b7e-9d21-8c6f0a1b2c3d';
const RX ='e8f10002-5a3c-4b7e-9d21-8c6f0a1b2c3d';
const CITIES=['昆明','北京','上海','广州','深圳','成都','重庆','杭州','南京','武汉','西安','天津','苏州','长沙','郑州','青岛','大理','曲靖','玉溪','丽江'];
const DIRECT=true;   // 设备自带网页模式: 固定 WiFi 直连 /cmd 与 /scan.json
let mode='wifi', proxyOk=true;
let device,server,svc,txChr,rxChr,connected=false;
let inBuf='',schedData=[],periods=[],schRows=8,schDirty=false;
let bleDec=new TextDecoder('utf-8');   // 跨通知包的流式解码器(中文不会在分包处变成替换符)
let wifiOk=false,devIp='',refreshTimer=null;
let stWifi=null,stSsid='',stRssi='',lastPageShown='';
let quiet=false,scanFound=0,discovering=false,lastDiscover=0;
let wifiWatchTimer=null;
const DEV_KEY='epaper_devices';   // { [device.id]: {name, label, last} } 已授权设备备注(跨位置记住)

const $=id=>document.getElementById(id);
function esc(s){return String(s).replace(/[&<>"']/g,m=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[m]));}
function log(s){const el=$('log');el.textContent+=s+'\n';el.scrollTop=el.scrollHeight;}
function toast(s){if(!quiet)log(s);}
let autoReconnects=0, statusRetry=0, statusTimer=null, manualStop=false, bootAuto=false;
function note(s){$('last').textContent=s;if(!quiet)log(s);}
function loadDevMeta(){try{return JSON.parse(localStorage.getItem(DEV_KEY)||'{}')||{};}catch(_){return {};}}
function saveDevMeta(m){try{localStorage.setItem(DEV_KEY,JSON.stringify(m));}catch(_){}}
function devLabel(id){
  if(!id)return '';
  const m=loadDevMeta()[id]||{};
  return m.label||m.name||'';
}
function rememberDev(dev){
  if(!dev||!dev.id)return;
  const m=loadDevMeta(), old=m[dev.id]||{};
  const name=(dev.name||old.name||'').trim();
  m[dev.id]={name:name,label:(old.label||name||'未命名设备'),last:Date.now()};
  saveDevMeta(m);
}
function updateBadge(){
  const b=$('badge');
  if(mode==='wifi'){
    b.textContent=wifiOk?'WiFi 在线':'WiFi 离线';
    b.className=wifiOk?'badge on':'badge err';
  }else{
    let t='蓝牙未连接';
    if(connected&&device)t='已连接 '+(devLabel(device.id)||device.name||'设备');
    b.textContent=t;
    b.title=(device&&device.name)?('蓝牙名 '+device.name):'';
    b.className=connected?'badge on':'badge';
  }
}
function setConn(on){
  connected=on;
  updateConnectBtn();
  updateBadge();
  renderDevList().catch(()=>{});
}
function updateChannels(){
  if(!proxyOk)return;
  if(DIRECT){$('ch-wifi').textContent=(wifiOk?'直连 ':'连接断开 ')+location.host;$('ch-wifi').className=wifiOk?'s on':'s err';updateBadge();return;}
  if(!devIp){$('ch-wifi').textContent='未设置设备 IP';$('ch-wifi').className='s';}
  else{$('ch-wifi').textContent=(wifiOk?'在线 ':'不可达 ')+devIp;$('ch-wifi').className=wifiOk?'s on':'s err';}
  updateBadge();
}
let grantedDevs=[];
async function refreshGranted(){
  if(!navigator.bluetooth||!navigator.bluetooth.getDevices){grantedDevs=[];return grantedDevs;}
  try{grantedDevs=await navigator.bluetooth.getDevices();}catch(_){grantedDevs=[];}
  return grantedDevs;
}
async function renderDevList(){
  await refreshGranted();
  const meta=loadDevMeta(), sel=$('devsel');
  const cur=(device&&connected)?device.id:'';
  const map=new Map();
  for(const d of grantedDevs)map.set(d.id,{id:d.id,name:(meta[d.id]&&meta[d.id].name)||d.name||'',avail:true});
  for(const id of Object.keys(meta))if(!map.has(id))map.set(id,{id:id,name:meta[id].name||'',avail:false});
  const ids=[...map.keys()].sort((a,b)=>((meta[b]&&meta[b].last)||0)-((meta[a]&&meta[a].last)||0));
  let h='<option value="">选择设备…</option>';
  for(const id of ids){
    const it=map.get(id), m=meta[id]||{};
    const label=m.label||it.name||('设备 '+String(id).slice(0,6));
    const nm=(it.name&&it.name!==label)?('（'+it.name+'）'):'';
    h+='<option value="'+esc(id)+'">'+esc(label+nm+(id===cur?' · 当前':'')+(!it.avail?' · 未授权':''))+'</option>';
  }
  const prev=sel.value;
  sel.innerHTML=h;
  const want=cur||prev||savedId()||'';
  if(want&&map.has(want))sel.value=want;
  updateConnectBtn();
}
function updateRows(){
  const rw=$('row-wifi'); if(rw)rw.classList.toggle('on',mode==='wifi');
}
function checkSupport(){
  const secure=window.isSecureContext, bt=!!navigator.bluetooth;
  const el=$('env'), warn=$('warn');
  if(DIRECT){el.className='env wifi';el.textContent='局域网直连：'+location.host+'（任意浏览器可用，无需蓝牙）';warn.style.display='none';return true;}
  if(mode==='wifi'&&proxyOk){
    const okPage=location.protocol==='https:'||location.hostname==='localhost'||location.hostname==='127.0.0.1';
    if(okPage){el.className='env wifi';el.textContent='当前使用 WiFi 通道：经本机 HTTPS 代理（'+location.host+'）访问设备';warn.style.display='none';return true;}
    el.className='env bad';el.textContent='请通过电脑端启动的 HTTPS 地址打开控制台，才能使用 WiFi 代理通道';
    warn.style.display='block';warn.textContent='运行 start_ble_console.bat，用手机浏览器打开窗口打印的 https://<电脑IP>:8765/console.html（首次点「高级 → 继续前往」）。';
    return false;
  }
  if(secure&&bt){
    el.className='env';
    el.textContent=(proxyOk?'环境正常：安全上下文 + Web Bluetooth（'+location.host+'）'
                           :'静态托管版：安全上下文 + Web Bluetooth（'+location.host+'），蓝牙直连本地设备');
    warn.style.display='none';return true;
  }
  el.className='env bad';
  let why=!secure?'当前不是安全上下文（HTTP 局域网地址或 file://）':'当前浏览器不支持 Web Bluetooth';
  if(!proxyOk){
    el.textContent='蓝牙不可用：'+why+'；请用 Android Chrome 通过 https:// 地址打开本页';
    warn.style.display='block';warn.textContent='静态托管版只支持蓝牙直连：需要 Android Chrome（或电脑版 Chrome/Edge）在 HTTPS 下打开本页，且手机靠近设备。';
  }else{
    el.textContent='蓝牙不可用：'+why+'；可点左上角切换到 WiFi 通道管理设备';
    warn.style.display='block';warn.textContent='Web Bluetooth 需要 HTTPS 或 localhost。请运行 start_ble_console.bat，手机用 Android Chrome 打开脚本打印的 https://<电脑IP>:8765/console.html（首次点「高级 → 继续前往」）。若只需配置，可直接切到 WiFi 通道。';
  }
  return false;
}
function setMode(m,silent){
  if(DIRECT)m='wifi';
  if(m!=='wifi'&&m!=='ble')m='ble';
  if(m==='wifi'&&!proxyOk){note('静态托管版没有本机代理，仅支持蓝牙直连');return;}
  mode=m;
  try{localStorage.setItem('epaper_conn_mode',m);}catch(_){}
  document.querySelectorAll('#mswitch button').forEach(b=>b.classList.toggle('on',b.dataset.mode===m));
  document.body.dataset.mode=m;
  updateRows();checkSupport();updateBadge();
  if(m==='wifi'){
    if(DIRECT){httpSend('STATUS',true);httpSend('IMAGE',true);if(!schDirty)loadSched(true);}
    else if(devIp){pollWifi();httpSend('STATUS',true);if(!schDirty)loadSched(true);}
    else discoverDevice(true);
  }else if(connected){bleSend('STATUS',true);if(!schDirty)loadSched(true);}
  if(!silent)note('已切换到 '+(m==='wifi'?'WiFi 通道（HTTP 代理）':'蓝牙通道（BLE）'));
}

document.querySelectorAll('.tabs button').forEach(b=>b.onclick=()=>{
  document.querySelectorAll('.tabs button').forEach(x=>x.classList.remove('active'));
  document.querySelectorAll('.pane').forEach(x=>x.classList.remove('active'));
  b.classList.add('active');$('pane-'+b.dataset.tab).classList.add('active');
  try{localStorage.setItem('epaper_tab',b.dataset.tab);}catch(_){}
  if(b.dataset.tab==='image')refreshImageStatus();
});
document.querySelectorAll('#mswitch button').forEach(b=>b.onclick=()=>{if(b.dataset.mode!==mode)setMode(b.dataset.mode);});
CITIES.forEach(c=>{const o=document.createElement('option');o.value=c;o.textContent='城市：'+c;$('city').appendChild(o);});

function describeBleError(e){
  const n=e&&e.name||'', m=e&&e.message||String(e);
  if(n==='NotFoundError')return '未选择设备或设备已不在范围内；请重新点连接，选 ESP32C3-EPaper';
  if(n==='SecurityError')return '安全校验失败：确认用 https:// 打开本页；若旧配对记录异常，在手机蓝牙设置里忽略此设备后重试';
  if(n==='NetworkError')return '连接超时或中断：板子同时只允许 1 个蓝牙连接，请等刷新结束、断开其它手机后再试';
  if(n==='NotSupportedError')return '设备或浏览器不支持所需 BLE 服务；请用 Android Chrome';
  return n?n+'：'+m:m;
}
const boundIds=new Set();
function savedId(){try{return localStorage.getItem('epaper_ble_id');}catch(_){return null;}}
function scheduleStatusRetry(){
  clearInterval(statusTimer); statusRetry=0;
  statusTimer=setInterval(()=>{
    if(!connected||mode!=='ble'){clearInterval(statusTimer);return;}
    if($('s-page').textContent==='—'){
      statusRetry++;
      if(statusRetry<=3){note('未收到 STATUS 响应，重试 '+statusRetry+'/3');bleSend('STATUS');}
      else clearInterval(statusTimer);
    }else clearInterval(statusTimer);
  },2500);
}
function resetDeviceStatus(){
  ['s-wifi','s-ip','s-page','s-view','s-busy','s-city','s-key','s-time','s-mem'].forEach(id=>{const el=$(id);if(el)el.textContent='—';});
  stWifi=null;stSsid='';stRssi='';lastPageShown='';devIp='';
  const ipEl=$('devip'); if(ipEl)ipEl.value='';
  try{localStorage.removeItem('epaper_device_ip');}catch(_){}
  schedData=[];periods=[];schRows=8;schDirty=false;
  const st=$('sch-title'); if(st)st.value='';
  const sh=$('sch-head'); if(sh)sh.value='';
  const g=$('sch-grid'); if(g)g.innerHTML='';
  const dirty=$('sch-dirty'); if(dirty)dirty.style.display='none';
  updateSchInfo();
}
async function connectDevice(dev){
  const prevId=device?device.id:'';
  try{
    if(prevId&&prevId!==dev.id)resetDeviceStatus();
    device=dev;
    try{localStorage.setItem('epaper_ble_id',dev.id);}catch(_){}
    rememberDev(dev);
    note('正在连接：'+(devLabel(dev.id)||dev.name||'(无名称)')+'…');
    if(!boundIds.has(dev.id)){
      dev.addEventListener('gattserverdisconnected',()=>{
        if(device!==dev)return;   // 旧设备的断开事件不影响新连接
        setConn(false); clearInterval(statusTimer);
        if(!manualStop&&!bootAuto&&autoReconnects<3){
          autoReconnects++;
          note('蓝牙断开，1.5 秒后自动重连 '+autoReconnects+'/3…');
          setTimeout(()=>autoReconnect(),1500);
        }else note('蓝牙已断开，点「连接蓝牙」可重连当前设备');
      });
      boundIds.add(dev.id);
    }
    server=await device.gatt.connect();
    svc=await server.getPrimaryService(SVC);
    txChr=await svc.getCharacteristic(TX);
    rxChr=await svc.getCharacteristic(RX);
    if(!boundIds.has(dev.id+'|tx')){
      txChr.addEventListener('characteristicvaluechanged',e=>{
        const dv=e.target.value;
        const bytes=new Uint8Array(dv.buffer,dv.byteOffset,dv.byteLength);
        // 必须 stream:true: BLE 通知按 20 字节分包, 中文/emoji 可能跨包, 逐包独立解码会产生替换符
        inBuf+=bleDec.decode(bytes,{stream:true});
        let p;
        while((p=inBuf.indexOf('\n'))>=0){const line=inBuf.slice(0,p);inBuf=inBuf.slice(p+1);onLine(line);}
      });
      boundIds.add(dev.id+'|tx');
    }
    await txChr.startNotifications();
    setConn(true); autoReconnects=0;
    inBuf='';bleDec=new TextDecoder('utf-8');
    note('已连接：'+(devLabel(dev.id)||dev.name||'设备')+'，正在读取状态…');
    await bleSend('STATUS');
    if(!schDirty)await bleSend('SCHDUMP');
    scheduleStatusRetry();
    renderDevList().catch(()=>{});
  }catch(e){
    if(device===dev)setConn(false);
    if(bootAuto){note('自动重连未成功：设备可能不在附近，请从列表选择或点「搜索附近设备」');renderDevList().catch(()=>{});return;}
    note('连接失败：'+describeBleError(e));
    if(!manualStop&&autoReconnects<3){autoReconnects++;setTimeout(()=>autoReconnect(),1800);}
    renderDevList().catch(()=>{});
  }
}
async function autoReconnect(){
  if(connected||manualStop||!navigator.bluetooth||!navigator.bluetooth.getDevices)return;
  try{
    const ds=await navigator.bluetooth.getDevices();
    const sid=savedId();
    const dev=sid?ds.find(d=>d.id===sid):null;
    if(dev){note('正在重连上次设备…');await connectDevice(dev);}
    else note('没有可重连的上次设备，请从列表选择或点「搜索附近设备」');
    renderDevList().catch(()=>{});
  }catch(e){note('自动重连失败：'+describeBleError(e));}
}
async function reconnect(){manualStop=false;autoReconnects=0;await autoReconnect();if(!connected)note('没有可重连的设备，请从列表选择或点「搜索附近设备」');}
// 页面刷新后自动重连上次设备: Web Bluetooth 的 GATT 连接随页面卸载必然断开,
// 但已授权设备可用 getDevices() 免选择器重连(浏览器若要求手势会失败, 此时提示点一次「连接蓝牙」)
async function trySilentReconnect(){
  if(mode!=='ble'||connected||!navigator.bluetooth||!navigator.bluetooth.getDevices)return;
  try{
    const ds=await navigator.bluetooth.getDevices();
    const sid=savedId();
    const dev=sid?ds.find(d=>d.id===sid):null;
    if(!dev){note('点「连接蓝牙」或「搜索附近设备」选择本地设备');return;}
    note('正在自动重连上次设备：'+(devLabel(dev.id)||dev.name||''));
    bootAuto=true;
    try{await connectDevice(dev);}finally{bootAuto=false;}
  }catch(e){
    note('自动重连未成功，点「连接蓝牙」可重连上次设备');
  }
}
async function switchTo(dev){
  if(connected&&device&&device.id!==dev.id){
    if(schDirty&&!confirm('当前设备有未保存的课表修改，切换设备会丢弃这些修改，继续？'))return;
    manualStop=true;
    const old=device;
    try{await old.gatt.disconnect();}catch(_){}
    setConn(false);
    await connectDevice(dev);
    manualStop=false;
    await renderDevList().catch(()=>{});
    return;
  }
  await connectDevice(dev);
}
async function pickDevice(){
  manualStop=false;autoReconnects=0;
  if(!checkSupport())return;
  note('正在等待选择附近设备…请选择 ESP32C3-EPaper-XXXX');
  let dev;
  try{dev=await navigator.bluetooth.requestDevice({acceptAllDevices:true,optionalServices:[SVC]});}
  catch(e){note('选择设备失败：'+describeBleError(e));setConn(false);renderDevList().catch(()=>{});return;}
  rememberDev(dev);
  await switchTo(dev);
  renderDevList().catch(()=>{});
}
function updateConnectBtn(){
  const sel=$('devsel')?$('devsel').value:'';
  const sw=connected&&device&&sel&&sel!==device.id;
  $('connect').textContent=connected?(sw?'切换连接':'断开蓝牙'):'连接蓝牙';
}
async function connect(){
  const curSel=$('devsel')?$('devsel').value:'';
  if(connected){
    if(curSel&&device&&curSel!==device.id){
      await refreshGranted();
      const nd=grantedDevs.find(d=>d.id===curSel);
      if(!nd){note('所选设备当前未授权或不在本机蓝牙列表，请点「搜索附近设备」重新选中它');return;}
      manualStop=false;autoReconnects=0;
      await switchTo(nd);
      return;
    }
    manualStop=true;try{await device.gatt.disconnect();}catch(e){}setConn(false);note('已手动断开');return;
  }
  manualStop=false;autoReconnects=0;
  if(!checkSupport())return;
  const sel=curSel||savedId();
  await refreshGranted();
  let dev=grantedDevs.find(d=>d.id===sel)||null;
  if(!dev&&!sel)dev=grantedDevs[0]||null;
  if(dev){await switchTo(dev);return;}
  if(sel&&loadDevMeta()[sel]){note('所选设备当前未授权或不在本机蓝牙列表，请点「搜索附近设备」重新选中它');return;}
  await pickDevice();
}
async function bleSend(cmd,silent){
  if(!connected||!rxChr){if(!silent)note('蓝牙未连接，请先连接蓝牙或切换到 WiFi 通道');return false;}
  const enc=new TextEncoder().encode(cmd+'\n');
  try{
    for(let i=0;i<enc.length;i+=19){
      await rxChr.writeValue(enc.slice(i,i+19));
      if(i+19<enc.length) await new Promise(r=>setTimeout(r,8));
    }
    if(!silent)log('> '+cmd);
    return true;
  }catch(e){if(!silent)note('命令写入失败：'+describeBleError(e));setConn(false);return false;}
}
async function httpSend(cmd,silent){
  if(DIRECT){
    try{
      const r=await fetch('/cmd?c='+encodeURIComponent(cmd),{cache:'no-store'});
      if(!r.ok)throw new Error('HTTP '+r.status);
      const text=await r.text();
      if(!silent)log('> '+cmd);
      quiet=!!silent;
      try{
        for(const raw of text.split(/\r?\n/)){const l=raw.trim();if(l)onLine(l);}
      }finally{quiet=false;}
      wifiOk=true;updateChannels();
      return true;
    }catch(e){
      quiet=false;wifiOk=false;updateChannels();
      if(!silent)note('设备连接失败：'+e.message);
      return false;
    }
  }
  if(!proxyOk){if(!silent)note('静态托管版没有本机代理，仅支持蓝牙直连');return false;}
  if(!devIp){if(!silent)note('请先填写设备 IP，或点「自动查找」');return false;}
  try{
    const r=await fetch('/device/cmd?c='+encodeURIComponent(cmd)+'&_ip='+encodeURIComponent(devIp),{cache:'no-store'});
    if(!r.ok)throw new Error('HTTP '+r.status);
    const text=await r.text();
    if(!silent)log('> '+cmd);
    quiet=!!silent;
    try{
      for(const raw of text.split(/\r?\n/)){const l=raw.trim();if(l)onLine(l);}
    }finally{quiet=false;}
    wifiOk=true;updateChannels();
    return true;
  }catch(e){
    quiet=false;wifiOk=false;updateChannels();
    if(!silent)note('WiFi 通道命令失败：'+e.message);
    if(mode==='wifi'&&!discovering&&Date.now()-lastDiscover>12000)discoverDevice(false);
    return false;
  }
}
async function sendCmd(cmd,silent){
  return mode==='wifi'?httpSend(cmd,silent):bleSend(cmd,silent);
}
function renderConnSummary(){
  if(stWifi!==null){
    const w=stWifi==='1'?'已连接':'未连接';
    $('s-wifi').textContent=w+(stSsid?' · '+stSsid:'')+(stWifi==='1'&&stRssi?' ('+stRssi+' dBm)':'');
  }
  const w=stWifi===null?'状态未知':(stWifi==='1'?'已连接':'未连接');
  $('w-cur').textContent=w+(stSsid?' · '+stSsid:'')+(stWifi==='1'&&stRssi?' ('+stRssi+' dBm)':'')+(devIp?' · IP '+devIp:'');
}
function onLine(line){
  if(!line)return;
  if(line.startsWith('NET ')){
    const p=line.slice(4).split('|');
    if(!scanFound)$('wifisel').innerHTML='<option value="">选择扫描到的网络…</option>';
    scanFound++;
    const o=document.createElement('option');
    o.value=p[1];o.textContent=p[1]+'  ('+p[2]+' dBm'+(p[3]==='1'?' 加密':'')+')';$('wifisel').appendChild(o);
    if(!quiet)log('< '+line);
    return;
  }
  if(line==='SCAN_DONE'){
    $('b-scan').disabled=false;
    if(scanFound===0){$('wifisel').innerHTML='<option value="">未扫描到 WiFi（可手动输入）</option>';note('扫描完成：未发现可用 WiFi，可手动输入名称或重试');}
    else note('扫描完成：发现 '+scanFound+' 个 WiFi');
    return;
  }
  if(line==='SCAN_ERR failed'){note('设备 WiFi 扫描失败，请重试');return;}
  if(line.startsWith('TITLE ')){$('sch-title').value=line.slice(6).trim();return;}
  if(line.startsWith('HEAD ')){$('sch-head').value=line.slice(5).trim();return;}
  if(line.startsWith('PERIODS ')){periods=line.slice(8).trim().split('|');return;}
  if(line.startsWith('ROWS ')){schRows=parseInt(line.slice(5))||8;return;}
  if(line.startsWith('ROW ')){const sp=line.indexOf(' ',4);schedData[parseInt(line.slice(4,sp))]=line.slice(sp+1).split('|');return;}
  if(line==='SCHDUMP_END'){renderSched();markClean();toast('< 课表已读取');return;}
  line=line.trim();
  // 固件 STATUS 每行可含多个 key=value，须逐个 token 解析
  if(/^[A-Z_]+=/.test(line)){
    if(!quiet)log('< '+line);
    for(const tok of line.split(/\s+/)){
      const eq=tok.indexOf('=');if(eq<0)continue;
      const k=tok.slice(0,eq),v=tok.slice(eq+1);
      if(k==='WIFI'){stWifi=v;}
      else if(k==='NAME'){
        // 固件上报真实蓝牙名(带 MAC 后 4 位), 同步到设备备注表
        if(device&&v&&v!=='ESP32C3-EPaper'){
          const meta=loadDevMeta(), cur=meta[device.id]||{};
          if(cur.name!==v){
            meta[device.id]={name:v,label:cur.label||v,last:cur.last||Date.now()};
            saveDevMeta(meta);
            updateBadge();
            renderDevList().catch(()=>{});
          }
        }
      }
      else if(k==='SSID'){stSsid=v;$('s-ip').title='WiFi: '+v;}
      else if(k==='RSSI'){stRssi=v;}
      else if(k==='IP'){if(v&&v!=='0.0.0.0')setDeviceIp(v);}
      else if(k==='PAGE'){$('s-page').textContent=v;if(v!==lastPageShown){lastPageShown=v;if(!quiet)note('设备状态已同步：'+v);}}
      else if(k==='VIEW')$('s-view').textContent=['自动时段','强制课表','强制天气','强制图片'][parseInt(v)]||v;
      else if(k==='IMAGE')imgSetState(v==='OK',false);
      else if(k==='BUSY'){const b=v==='1';$('s-busy').textContent=b?'全刷中':'就绪';if(b)startRefreshWatch(20,false);else stopRefreshWatch();}
      else if(k==='CITY'){$('s-city').textContent=v;$('city').value=v;}
      else if(k==='KEYSET')$('s-key').textContent=v==='1'?'已配置':'未配置';
      else if(k==='TIME')$('s-time').textContent=v==='1'?'已同步':'未同步';
      else if(k==='FLASH_KB')$('s-mem').textContent=v+' KB';
      else if(k==='HEAP_KB')$('s-mem').textContent+=' / '+v+' KB';
    }
    renderConnSummary();
    return;
  }
  if(line.startsWith('OK')||line.startsWith('ERR')||line.startsWith('<')||line==='PONG'){toast('< '+line);}
  else if(!quiet)log('< '+line);
}
function setDeviceIp(ip){
  if(!/^\d+\.\d+\.\d+\.\d+$/.test(ip))return;
  devIp=ip;$('devip').value=ip;$('s-ip').textContent=ip;
  if(DIRECT)return;
  try{localStorage.setItem('epaper_device_ip',ip);}catch(_){}
  if(!proxyOk)return;
  $('b-open-dev').onclick=()=>window.open('/device/?_ip='+encodeURIComponent(ip),'_blank');
  fetch('/api/device/ip',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ip})}).catch(()=>{});
}
async function pollWifi(){
  if(!proxyOk||DIRECT)return;
  if(!devIp){wifiOk=false;updateChannels();return;}
  try{
    const r=await fetch('/api/device/status?ip='+encodeURIComponent(devIp),{cache:'no-store'});
    const j=await r.json();
    wifiOk=!!j.ok;
    if(j.ok){
      if(j.wifi)$('w-cur').textContent=j.wifi+'  ('+(j.device_ip||devIp)+')';
      if($('s-ip').textContent==='—')$('s-ip').textContent=j.device_ip||devIp;
      if(mode==='wifi'&&$('s-page').textContent==='—')$('s-page').textContent=j.page||'—';
      if(mode==='wifi'&&$('s-view').textContent==='—')$('s-view').textContent=j.mode||'—';
    }
  }catch(e){wifiOk=false;}
  updateChannels();
  if(!wifiOk&&mode==='wifi'&&!discovering&&Date.now()-lastDiscover>12000)discoverDevice(false);
}
async function discoverDevice(verbose){
  if(DIRECT||!proxyOk)return false;
  if(discovering)return false;
  if(!verbose&&Date.now()-lastDiscover<8000)return false;
  discovering=true;lastDiscover=Date.now();
  if(verbose)note('正在局域网查找墨水屏设备…');
  try{
    const r=await fetch('/api/device/discover',{cache:'no-store'});
    const j=await r.json();
    if(j.ok&&j.found&&j.found.length){
      setDeviceIp(j.found[0]);
      await pollWifi();
      if(mode==='wifi'){await httpSend('STATUS',true);if(!schDirty)await loadSched(true);}
      note('已发现设备：'+j.found[0]);
      return true;
    }
    if(verbose)note('未发现设备：请确认设备已连上 WiFi 且与电脑在同一局域网');
  }catch(e){if(verbose)note('查找失败：'+e.message);}
  finally{discovering=false;}
  return false;
}
function startRefreshWatch(sec,disable){
  stopRefreshWatch();
  const total=sec,t0=Date.now();
  if(disable)['b-view2','b-view1','b-view3','b-refresh','b-schsave'].forEach(id=>$(id).disabled=true);
  $('refbox').style.display='block';$('s-busy').textContent='全刷中';
  refreshTimer=setInterval(()=>{
    const el=(Date.now()-t0)/1000,pct=Math.min(100,Math.round(el/total*100));
    $('refbar').style.width=pct+'%';
    $('reftext').textContent='屏幕全刷中… '+Math.min(total,Math.ceil(total-el))+' 秒';
    if(el>=total){
      stopRefreshWatch();
      note('刷新窗口结束，正在同步状态…');
      sendCmd('STATUS',true);pollWifi();
    }
  },400);
}
function stopRefreshWatch(){
  if(refreshTimer){clearInterval(refreshTimer);refreshTimer=null;}
  $('refbox').style.display='none';
  ['b-view2','b-view1','b-view3','b-refresh','b-schsave'].forEach(id=>$(id).disabled=false);
}
async function startScan(){
  $('b-scan').disabled=true;scanFound=0;
  $('wifisel').innerHTML='<option value="">扫描中…</option>';
  if(mode==='ble'){
    const ok=await bleSend('SCAN');
    if(!ok){$('b-scan').disabled=false;$('wifisel').innerHTML='<option value="">扫描到的网络…</option>';}
    return;
  }
  if(!DIRECT&&!devIp){note('请先填写设备 IP 或点自动查找');$('b-scan').disabled=false;return;}
  try{
    let r=await fetch(DIRECT?'/scan.json?start=1':'/device/scan.json?start=1&_ip='+encodeURIComponent(devIp),{cache:'no-store'});
    if(!r.ok)throw new Error('HTTP '+r.status);
    let j=await r.json();
    for(let i=0;i<18&&j.state==='scanning';i++){
      await new Promise(res=>setTimeout(res,500));
      r=await fetch(DIRECT?'/scan.json':'/device/scan.json?_ip='+encodeURIComponent(devIp),{cache:'no-store'});
      j=await r.json();
    }
    if(j.state==='done'){
      const nets=j.nets||[];
      $('wifisel').innerHTML='<option value="">'+(nets.length?'选择扫描到的网络…':'未扫描到 WiFi（可手动输入）')+'</option>';
      nets.forEach(n=>{const o=document.createElement('option');o.value=n.ssid;o.textContent=n.ssid+'  ('+n.rssi+' dBm'+(n.enc?' 加密':'')+')';$('wifisel').appendChild(o);});
      note(nets.length?'扫描完成：发现 '+nets.length+' 个 WiFi':'扫描完成：未发现可用 WiFi，可手动输入');
    }else note('扫描超时，请重试');
  }catch(e){note('WiFi 通道扫描失败：'+e.message);}
  finally{$('b-scan').disabled=false;}
}
function watchWifiReconnect(){
  clearInterval(wifiWatchTimer);let n=0;
  wifiWatchTimer=setInterval(async()=>{
    n++;
    await sendCmd('STATUS',true);
    if(stWifi==='1'||n>=8){
      clearInterval(wifiWatchTimer);wifiWatchTimer=null;
      if(stWifi==='1')note('WiFi 重连成功'+(devIp?'：'+devIp:''));
      else note('WiFi 仍未连上，请检查路由器或重新配置 WiFi');
    }
  },2000);
}
async function wifiReconnect(){
  if(DIRECT){const ok=await httpSend('WIFIRECONN');if(ok){note('已通知设备重连 WiFi，正在检测…');watchWifiReconnect();}return;}
  if(mode==='ble'){
    if(!connected){note('请先连接蓝牙，再让设备重连 WiFi');return;}
    const ok=await bleSend('WIFIRECONN');
    if(ok){note('已通知设备重连 WiFi，正在检测…');watchWifiReconnect();}
    return;
  }
  await pollWifi();
  if(wifiOk){
    const ok=await httpSend('WIFIRECONN');
    if(ok){note('已通知设备重连 WiFi，正在检测…');watchWifiReconnect();}
  }else{
    note('设备当前离线，正在局域网查找…');
    const found=await discoverDevice(true);
    if(found){
      const ok=await httpSend('WIFIRECONN');
      if(ok){note('已通知设备重连 WiFi，正在检测…');watchWifiReconnect();}
    }else note('未找到设备：若设备已丢失 WiFi，请切到左上角「蓝牙」再点「重连 WiFi」');
  }
}
// ---------------- 课程表编辑(本地缓冲, 保存时整表下发) ----------------
const CN_NUM='一二三四五六七八九十';
const WD=['一','二','三','四','五'];
function normSched(){
  schRows=Math.max(1,Math.min(10,parseInt(schRows)||8));
  periods=Array.isArray(periods)?periods.slice(0,schRows):[];
  while(periods.length<schRows)periods.push('');
  schedData=Array.isArray(schedData)?schedData.slice(0,schRows):[];
  for(let r=0;r<schRows;r++){
    const row=(Array.isArray(schedData[r])?schedData[r]:[]).slice(0,5);
    while(row.length<5)row.push('');
    schedData[r]=row;
  }
}
function updateSchInfo(){
  $('sch-count').textContent='共 '+schRows+' 节'+(schDirty?' · 有未保存修改，尚未写入设备':'');
}
function markDirty(){schDirty=true;$('sch-dirty').style.display='block';updateSchInfo();}
function markClean(){schDirty=false;$('sch-dirty').style.display='none';updateSchInfo();}
function cellHtml(v){return v?esc(v):'<span class="muted" style="opacity:.55">＋</span>';}
function nextPeriodName(){
  // 按已有「第X节」的最大序号 +1 起名(不受改名/插入影响), 没有则从第一节开始
  let max=0;
  for(const p of periods.slice(0,schRows)){
    const m=/^第([一二三四五六七八九十])节$/.exec((p||'').trim());
    if(m){const n=CN_NUM.indexOf(m[1])+1;if(n>max)max=n;}
  }
  return max<10?('第'+CN_NUM[max]+'节'):('第'+(max+1)+'节');
}
function renderSched(){
  normSched();
  const head=($('sch-head').value||'').trim().split('|');
  let h='<table><colgroup><col style="width:27%"><col><col><col><col><col></colgroup><tr>';
  h+='<th>'+(esc(head[0]||'')||'节次')+'</th>';
  for(let c=0;c<5;c++)h+='<th>'+esc((head[c+1]||'').trim()||WD[c])+'</th>';
  h+='</tr>';
  for(let r=0;r<schRows;r++){
    h+='<tr><th class="pcell"><input class="pname" data-r="'+r+'" maxlength="5" value="'+esc(periods[r])+'" placeholder="'+(r+1)+'.节" title="点此修改节次名称（最多 5 字）">';
    h+='<div class="pbtns"><button type="button" class="mini add" data-r="'+r+'" title="在这一节下方插入一节">＋</button>';
    h+='<button type="button" class="mini del" data-r="'+r+'" title="删除这一节整行">×</button></div></th>';
    for(let c=0;c<5;c++)h+='<td class="cell" data-r="'+r+'" data-c="'+c+'">'+cellHtml(schedData[r][c])+'</td>';
    h+='</tr>';
  }
  h+='</table>';
  const g=$('sch-grid');g.innerHTML=h;
  g.querySelectorAll('.pname').forEach(inp=>{
    inp.oninput=()=>{periods[+inp.dataset.r]=inp.value.replace(/\|/g,'').slice(0,5);markDirty();};
    inp.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();inp.blur();}};
    inp.onblur=()=>{const r=+inp.dataset.r;inp.value=(periods[r]||'').trim();periods[r]=inp.value;};
  });
  g.querySelectorAll('.mini.add').forEach(b=>b.onclick=()=>insertRow(+b.dataset.r));
  g.querySelectorAll('.mini.del').forEach(b=>b.onclick=()=>delRow(+b.dataset.r));
  g.querySelectorAll('td.cell').forEach(td=>td.onclick=()=>editCell(td));
  updateSchInfo();
}
function editCell(td){
  const r=+td.dataset.r,c=+td.dataset.c;
  const old=(schedData[r]&&schedData[r][c])||'';
  const pn=(periods[r]||'').trim()||('第'+(r+1)+'节');
  const v=prompt('「'+pn+'」星期'+WD[c]+' 科目（最多 5 个汉字，留空清除）：',old);
  if(v===null)return;
  const clean=v.trim().replace(/\|/g,'');
  const t=clean.slice(0,5);
  if(clean.length>5)toast('每格最多 5 个汉字，已截断为「'+t+'」');
  normSched();
  schedData[r][c]=t;
  td.innerHTML=cellHtml(t);
  markDirty();
}
function insertRow(after){
  normSched();
  if(schRows>=10){toast('最多 10 节，不能再增加了');return;}
  const at=Math.max(0,Math.min(schRows,after+1));
  periods.splice(at,0,nextPeriodName());
  schedData.splice(at,0,['','','','','']);
  schRows=periods.length;
  markDirty();renderSched();
  const inp=document.querySelector('.pname[data-r="'+at+'"]');
  if(inp){inp.focus();try{inp.select();}catch(_){}}
}
function delRow(r){
  normSched();
  if(schRows<=1){toast('至少保留 1 节');return;}
  const nm=(periods[r]||'').trim()||('第'+(r+1)+'节');
  const has=(schedData[r]||[]).some(x=>(x||'').trim());
  if(!confirm('删除「'+nm+'」整行'+(has?'及其中科目':'')+'？'))return;
  periods.splice(r,1);schedData.splice(r,1);schRows=periods.length;
  markDirty();renderSched();
}
async function loadSched(silent){
  schedData=[];periods=[];
  const ok=await sendCmd('SCHDUMP',silent);
  if(!ok&&!silent)note('读取课表失败：请检查连接（蓝牙/WiFi）后重试');
  return ok;
}
async function saveSched(){
  normSched();
  for(let r=0;r<schRows;r++){
    const nm=(periods[r]||'').trim().replace(/\|/g,'').slice(0,5);
    periods[r]=nm;
    if(!nm){
      toast('「第 '+(r+1)+' 行」的节次名称不能为空，请先填写名称');
      const inp=document.querySelector('.pname[data-r="'+r+'"]');
      if(inp)inp.focus();
      return;
    }
  }
  const title=$('sch-title').value.trim();
  const head=$('sch-head').value.trim()||'节次|一|二|三|四|五';
  const btn=$('b-schsave');
  if(btn.disabled)return;
  btn.disabled=true;
  try{
    note('正在保存课表（'+schRows+' 节）…');
    let ok=await sendCmd('SCHTITLE '+title);
    if(ok)ok=await sendCmd('SCHHEAD '+head);
    if(ok)ok=await sendCmd('SCHROWS '+schRows);
    for(let r=0;r<schRows&&ok;r++){
      ok=await sendCmd('SCHPER '+r+' '+periods[r]);
      if(ok)ok=await sendCmd('SCHROW '+r+' '+schedData[r].join('|'));
    }
    if(ok)ok=await sendCmd('SCHSAVE');
    if(ok){
      markClean();
      note('课表已保存并触发全刷（约 17 秒）；要立即看课表页，请到总览点「切到课表页」');
      startRefreshWatch(22,true);
    }else{
      note('保存中途失败：修改仍保留在本页，请检查连接后再点一次保存');
    }
  }finally{btn.disabled=false;}
}
// ---------------- 图片页: 浏览器端三色转换 + 上传 POST /api/image ----------------
// 位图格式: 黑平面15000B + 红平面15000B, 1bpp 按行 MSB 优先(每行50B), 位0=着墨(清位), 位1=底色
const IMG_W=400,IMG_H=300,IMG_PLANE=15000,IMG_TOTAL=30000;
const IMG_BAYER=[0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5];
let imgSrc=null,imgFileName='',imgPlanes=null,imgUploading=false,imgDevHas=false;
let imgRot=0,imgFlipH=false,imgFlipV=false;   // 图片显示方向: 顺时针角度 + 水平/垂直翻转
const imgCtx=$('img-preview').getContext('2d');
function imgSetState(has,uploading){
  imgDevHas=!!has;
  const box=$('img-state');
  box.classList.toggle('on',imgDevHas);
  $('img-state-main').textContent=uploading?'图片上传中…':(imgDevHas?'设备已有图片':'设备还没有图片');
  $('img-state-sub').textContent=imgDevHas?'400×300 三色 · 30,000 字节 · 满屏显示 /image.bin':'上传后自动满屏显示到墨水屏';
}
function refreshImageStatus(){ if(DIRECT||mode==='wifi')httpSend('IMAGE',true); }
function imgLoadFile(f){
  if(!f)return;
  if(!/^image\//.test(f.type||'')){toast('请选择图片文件（JPG / PNG / WebP / BMP）');return;}
  const url=URL.createObjectURL(f);
  const im=new Image();
  im.onload=()=>{URL.revokeObjectURL(url);imgSrc=im;imgFileName=(f.name||'image').slice(0,40);renderImagePreview();};
  im.onerror=()=>{URL.revokeObjectURL(url);toast('图片解码失败，请换一张 JPG / PNG 图片');};
  im.src=url;
}
function imgDirText(){
  const rot=((imgRot%360)+360)%360;
  const parts=[];
  if(rot)parts.push('顺时针 '+rot+'°');
  if(imgFlipH&&imgFlipV)parts.push('水平+垂直翻转');
  else if(imgFlipH)parts.push('水平翻转');
  else if(imgFlipV)parts.push('垂直翻转');
  return parts.join(' · ');
}
function imgOrientCanvas(){
  // 按当前方向(先旋转、再按屏幕轴镜像)生成方向校正后的源画布
  const srcW=imgSrc.naturalWidth||imgSrc.width,srcH=imgSrc.naturalHeight||imgSrc.height;
  const rot=((imgRot%360)+360)%360;
  const swap=rot===90||rot===270;
  const iw=swap?srcH:srcW,ih=swap?srcW:srcH;
  if(!rot&&!imgFlipH&&!imgFlipV)return {canvas:imgSrc,w:iw,h:ih,sw:srcW,sh:srcH};
  const rc=document.createElement('canvas');rc.width=iw;rc.height=ih;
  const rg=rc.getContext('2d');
  rg.imageSmoothingEnabled=true;rg.imageSmoothingQuality='high';
  rg.translate(iw/2,ih/2);
  rg.scale(imgFlipH?-1:1,imgFlipV?-1:1);
  rg.rotate(rot*Math.PI/180);
  rg.drawImage(imgSrc,-srcW/2,-srcH/2);
  return {canvas:rc,w:iw,h:ih,sw:srcW,sh:srcH};
}
function renderImagePreview(){
  if(!imgSrc)return;
  const srcW=imgSrc.naturalWidth||imgSrc.width,srcH=imgSrc.naturalHeight||imgSrc.height;
  if(!srcW||!srcH){toast('图片尺寸无效');return;}
  const org=imgOrientCanvas();
  const iw=org.w,ih=org.h,source=org.canvas;   // iw/ih 为旋转后的有效宽高
  const off=document.createElement('canvas');off.width=IMG_W;off.height=IMG_H;
  const g=off.getContext('2d',{willReadFrequently:true});
  g.fillStyle='#ffffff';g.fillRect(0,0,IMG_W,IMG_H);
  const fit=$('img-fit').value;
  let fitNote='自动满屏';
  g.imageSmoothingEnabled=true;g.imageSmoothingQuality='high';
  if(fit==='stretch'){
    g.drawImage(source,0,0,IMG_W,IMG_H);
    fitNote='拉伸满屏';
  }else{
    const sc=fit==='cover'?Math.max(IMG_W/iw,IMG_H/ih):Math.min(IMG_W/iw,IMG_H/ih);
    const dw=iw*sc,dh=ih*sc;
    g.drawImage(source,(IMG_W-dw)/2,(IMG_H-dh)/2,dw,dh);
    if(fit==='cover'){
      const cutX=Math.max(0,1-IMG_W/dw),cutY=Math.max(0,1-IMG_H/dh);
      fitNote=(cutX>0.01||cutY>0.01)
        ? '自动满屏·居中裁切'+(cutX>0.01?'（左右共裁 '+Math.round(cutX*100)+'%）':(cutY>0.01?'（上下共裁 '+Math.round(cutY*100)+'%）':''))
        : '自动满屏·无需裁切';
    }else fitNote='完整显示·留白';
  }
  const src=g.getImageData(0,0,IMG_W,IMG_H).data;
  const n=IMG_W*IMG_H;
  const colMode=$('img-mode').value,dither=$('img-dither').value;
  const sens=Math.max(0,Math.min(100,parseInt($('img-red').value,10)||0));
  $('img-red-val').textContent=sens;
  const redThr=110-sens;   // 红度阈值: R-max(G,B) 达到该值且 R>=80 判红
  const black=new Uint8Array(n),red=new Uint8Array(n);
  const gray=new Float32Array(n);
  let redCount=0;
  for(let i=0,p=0;i<n;i++,p+=4){
    const r=src[p],gg=src[p+1],b=src[p+2];
    if(colMode==='bwr'&&r>=80&&(r-Math.max(gg,b))>=redThr){red[i]=1;gray[i]=-1;redCount++;}
    else gray[i]=0.299*r+0.587*gg+0.114*b;
  }
  let blackCount=0;
  if(dither==='fs'){
    for(let y=0;y<IMG_H;y++){
      const rev=!!(y&1);
      for(let k=0;k<IMG_W;k++){
        const x=rev?IMG_W-1-k:k,i=y*IMG_W+x,v=gray[i];
        if(v<0)continue;
        const isBlack=v<128;
        if(isBlack){black[i]=1;blackCount++;}
        const err=v-(isBlack?0:255);
        if(!rev){
          if(x+1<IMG_W&&gray[i+1]>=0)gray[i+1]+=err*7/16;
          if(y+1<IMG_H){
            if(x>0&&gray[i+IMG_W-1]>=0)gray[i+IMG_W-1]+=err*3/16;
            if(gray[i+IMG_W]>=0)gray[i+IMG_W]+=err*5/16;
            if(x+1<IMG_W&&gray[i+IMG_W+1]>=0)gray[i+IMG_W+1]+=err*1/16;
          }
        }else{
          if(x>0&&gray[i-1]>=0)gray[i-1]+=err*7/16;
          if(y+1<IMG_H){
            if(x+1<IMG_W&&gray[i+IMG_W+1]>=0)gray[i+IMG_W+1]+=err*3/16;
            if(gray[i+IMG_W]>=0)gray[i+IMG_W]+=err*5/16;
            if(x>0&&gray[i+IMG_W-1]>=0)gray[i+IMG_W-1]+=err*1/16;
          }
        }
      }
    }
  }else{
    for(let y=0;y<IMG_H;y++)for(let x=0;x<IMG_W;x++){
      const i=y*IMG_W+x,v=gray[i];
      if(v<0)continue;
      const t=dither==='bayer'?(IMG_BAYER[(y&3)*4+(x&3)]+0.5)/16*255:128;
      if(v<t){black[i]=1;blackCount++;}
    }
  }
  // 预览(尽量贴近三色屏实际观感)
  const out=imgCtx.createImageData(IMG_W,IMG_H),od=out.data;
  for(let i=0,p=0;i<n;i++,p+=4){
    if(red[i]){od[p]=200;od[p+1]=38;od[p+2]=38;}
    else if(black[i]){od[p]=24;od[p+1]=24;od[p+2]=24;}
    else{od[p]=255;od[p+1]=255;od[p+2]=255;}
    od[p+3]=255;
  }
  imgCtx.putImageData(out,0,0);
  // 打包成设备位图: 黑平面15000B + 红平面15000B
  const buf=new Uint8Array(IMG_TOTAL);buf.fill(0xFF);
  for(let y=0;y<IMG_H;y++){
    const row=y*50;
    for(let x=0;x<IMG_W;x++){
      const i=y*IMG_W+x,mask=0x80>>(x&7),idx=row+(x>>3);
      if(black[i])buf[idx]&=~mask;
      if(red[i])buf[IMG_PLANE+idx]&=~mask;
    }
  }
  imgPlanes=buf;
  const pc=v=>((v/n)*100).toFixed(1)+'%';
  const dirTxt=imgDirText();
  $('img-info').textContent='已选：'+imgFileName+'（'+srcW+'×'+srcH+'）'+(dirTxt?' · 方向：'+dirTxt:'')+' · '+fitNote+' → 黑 '+pc(blackCount)+' / 红 '+pc(redCount)+' · 已生成 30,000 字节点阵';
  $('img-upload').disabled=false;
}
async function uploadImageToDevice(){
  if(!imgPlanes){toast('请先选择图片');return;}
  if(imgUploading)return;
  imgUploading=true;
  const btn=$('img-upload');btn.disabled=true;
  imgSetState(imgDevHas,true);
  note('正在上传图片点阵（30,000 字节）…');
  try{
    const fd=new FormData();
    fd.append('img',new Blob([imgPlanes],{type:'application/octet-stream'}),'image.bin');
    const r=await fetch('/api/image',{method:'POST',body:fd,cache:'no-store'});
    const txt=await r.text();
    let j=null;try{j=JSON.parse(txt);}catch(_){}
    if(!r.ok||!j||!j.ok)throw new Error((j&&j.err)||('HTTP '+r.status+' '+txt.slice(0,60)));
    imgDevHas=true;
    imgSetState(true,false);
    note('图片上传成功，设备已自动切到图片页并满屏全刷（约 17 秒）…');
    startRefreshWatch(22,true);
    setTimeout(refreshImageStatus,1800);
  }catch(e){
    imgSetState(imgDevHas,false);
    note('图片上传失败：'+e.message);
  }finally{
    imgUploading=false;
    btn.disabled=!imgPlanes;
  }
}
$('img-drop').onclick=()=>$('img-file').click();
$('img-file').onchange=()=>{const f=$('img-file').files&&$('img-file').files[0];if(f)imgLoadFile(f);};
['dragover','dragenter'].forEach(ev=>$('img-drop').addEventListener(ev,e=>{e.preventDefault();$('img-drop').classList.add('over');}));
['dragleave','drop'].forEach(ev=>$('img-drop').addEventListener(ev,e=>{e.preventDefault();$('img-drop').classList.remove('over');}));
$('img-drop').addEventListener('drop',e=>{const f=e.dataTransfer&&e.dataTransfer.files&&e.dataTransfer.files[0];if(f)imgLoadFile(f);});
['img-mode','img-fit','img-dither'].forEach(id=>$(id).onchange=renderImagePreview);
$('img-rot').onchange=()=>{imgRot=parseInt($('img-rot').value,10)||0;renderImagePreview();};
$('img-fliph').onchange=()=>{imgFlipH=$('img-fliph').checked;renderImagePreview();};
$('img-flipv').onchange=()=>{imgFlipV=$('img-flipv').checked;renderImagePreview();};
$('img-red').oninput=()=>{$('img-red-val').textContent=$('img-red').value;renderImagePreview();};
$('img-upload').onclick=uploadImageToDevice;
$('b-img-show').onclick=async()=>{
  const ok=await sendCmd('VIEW 3');
  if(ok){note('已请求切到图片页，等待全刷…');startRefreshWatch(22,true);}
};
$('b-img-del').onclick=async()=>{
  if(!confirm('删除设备里的图片？删除后需重新上传才能显示'))return;
  const ok=await sendCmd('IMGDEL');
  if(ok){note('已删除设备图片');setTimeout(refreshImageStatus,800);}
};

$('connect').onclick=connect;
$('pick').onclick=pickDevice;
$('devsel').onchange=()=>{
  updateConnectBtn();
  const id=$('devsel').value; if(!id)return;
  const cur=(connected&&device)?device.id:'';
  if(id!==cur)note('已选择：'+(devLabel(id)||id)+'，点「'+(connected?'切换连接':'连接蓝牙')+'」连接它');
};
$('devrename').onclick=()=>{
  const id=$('devsel').value||(device&&device.id)||'';
  if(!id){note('请先在设备列表选择设备');return;}
  const meta=loadDevMeta(), cur=meta[id]||{name:''};
  const v=prompt('给这台设备起个备注名（如 教室屏 / 家里客厅）：',cur.label||cur.name||'');
  if(v===null)return;
  meta[id]={name:cur.name||'',label:v.trim()||cur.name||'未命名设备',last:cur.last||Date.now()};
  saveDevMeta(meta);
  renderDevList().catch(()=>{});updateBadge();
  note('已重命名为：'+(meta[id].label));
};
$('devforget').onclick=async()=>{
  const id=$('devsel').value||(device&&device.id)||'';
  if(!id){note('请先在设备列表选择要移除的设备');return;}
  const label=devLabel(id)||'该设备';
  if(!confirm('从本页设备列表移除「'+label+'」？（只清除本机授权/备注，不会改动板子里的配置）'))return;
  manualStop=true;
  if(device&&device.id===id){
    try{await device.gatt.disconnect();}catch(_){}
    try{if(typeof device.forget==='function')await device.forget();}catch(_){}
    setConn(false);device=null;
  }
  const meta=loadDevMeta(); delete meta[id]; saveDevMeta(meta);
  try{if(localStorage.getItem('epaper_ble_id')===id)localStorage.removeItem('epaper_ble_id');}catch(_){}
  manualStop=false;
  await renderDevList().catch(()=>{});
  note('已移除：'+label);
};
$('b-view2').onclick=async()=>{
  const ok=await sendCmd('VIEW 2');
  if(ok){note('已请求切到天气页，等待全刷…');startRefreshWatch(22,true);}
};
$('b-view1').onclick=async()=>{
  const ok=await sendCmd('VIEW 1');
  if(ok){note('已请求切到课表页，等待全刷…');startRefreshWatch(22,true);}
};
$('b-view3').onclick=async()=>{
  const ok=await sendCmd('VIEW 3');
  if(ok){note('已请求切到图片页，等待全刷…');startRefreshWatch(22,true);}
};
$('b-refresh').onclick=async()=>{
  if(!confirm('立即重启并重新取数、全刷屏幕？约需 20-40 秒'))return;
  const ok=await sendCmd('REFRESH');
  if(ok){note('设备正在重启取数，蓝牙/网络会短暂断开…');startRefreshWatch(35,true);}
};
$('b-raw').onclick=()=>{const c=$('rawcmd').value.trim();if(c){sendCmd(c);$('rawcmd').value='';}};
$('b-scan').onclick=startScan;
$('wifisel').onchange=()=>{$('ssid').value=$('wifisel').value;};
$('b-wifi').onclick=async()=>{
  const s=$('ssid').value.trim();if(!s){toast('请填写 WiFi 名称');return;}
  if(confirm('保存 WiFi「'+s+'」并重启设备？')){
    const ok=await sendCmd('WIFI '+s+' '+$('pass').value);
    if(ok){note('已保存 WiFi，设备重启后将自动连接…');startRefreshWatch(35,true);}
  }
};
$('b-weather').onclick=()=>{
  const k=$('qwkey').value.trim(),c=$('city').value;
  if(k)sendCmd('WEATHER '+k+' '+c);
  else sendCmd('CITY '+c);
};
$('b-custom').onclick=()=>sendCmd('CUSTOM '+$('custom').value.trim());
$('b-reconfig').onclick=()=>{if(confirm('清除 WiFi 配置并重启进入 AP 配网模式？'))sendCmd('RECONFIG');};
$('b-schsave').onclick=saveSched;
$('b-schload').onclick=()=>loadSched(false);
$('b-sch-add').onclick=()=>insertRow(schRows-1);
$('sch-head').oninput=()=>{markDirty();if(schRows)renderSched();};
$('sch-title').oninput=()=>markDirty();
$('b-testip').onclick=async()=>{
  const ip=$('devip').value.trim();
  if(!ip){note('请填写设备 IP');return;}
  setDeviceIp(ip);await pollWifi();
  if(wifiOk)await httpSend('STATUS',true);
  note(wifiOk?'WiFi 通道已连通：'+ip:'WiFi 通道不可达：'+ip);
};
$('b-discover').onclick=()=>discoverDevice(true);
$('b-discover2').onclick=()=>discoverDevice(true);
$('b-wifi-reconn').onclick=wifiReconnect;
$('b-wifi-reconn2').onclick=wifiReconnect;

// 初始化: 先探测页面是否带本机代理(/api/...), 静态托管版无代理则仅蓝牙直连
async function probeProxy(){
  try{
    const r=await fetch('/api/device/status?ip=127.0.0.1',{cache:'no-store'});
    const ct=(r.headers.get('content-type')||'').toLowerCase();
    if(ct.includes('json')){
      const j=await r.json();   // 本机代理对 127.0.0.1 会返回 400 JSON, 同样说明代理存在
      return !!(j&&typeof j==='object'&&('ok' in j));
    }
  }catch(_){}
  return false;
}
(async()=>{
  proxyOk=DIRECT?true:await probeProxy();
  document.body.classList.toggle('standalone',!proxyOk);
  const tag=$('hostTag'); if(tag)tag.style.display=(proxyOk&&!DIRECT)?'none':'';
  try{const sm=localStorage.getItem('epaper_conn_mode');if(proxyOk&&(sm==='wifi'||sm==='ble'))mode=sm;}catch(_){}
  if(!proxyOk)mode='ble';
  if(DIRECT)mode='wifi';
  else if(proxyOk&&(!navigator.bluetooth||!window.isSecureContext))mode='wifi';
  try{const saved=localStorage.getItem('epaper_device_ip');if(saved&&proxyOk&&!DIRECT)setDeviceIp(saved);}catch(_){}
  if(DIRECT){devIp=location.hostname;$('devip').value=devIp;}
  try{const hb=(location.hash||'').replace('#','');const hbtn=hb&&document.querySelector('.tabs button[data-tab="'+hb+'"]');const tb=localStorage.getItem('epaper_tab');const b=hbtn||(tb&&document.querySelector('.tabs button[data-tab="'+tb+'"]'));if(b)b.click();}catch(_){}
  setMode(mode,true);
  // 刷新/关闭前提示: 蓝牙 GATT 连接会随页面卸载断开(防误触下拉刷新)
  window.addEventListener('beforeunload',e=>{if(mode==='ble'&&connected){e.preventDefault();e.returnValue='';}});
  if(proxyOk){
    if(DIRECT){setInterval(()=>{if(!document.hidden)httpSend('STATUS',true);},6000);}
    else{setInterval(pollWifi,8000);setInterval(()=>{if(mode==='wifi'&&devIp&&!discovering)httpSend('STATUS',true);},10000);}
  }
  await renderDevList().catch(()=>{});
  if(mode==='ble')setTimeout(trySilentReconnect,300);
})();
</script>
</body>
</html>
)LANCON_HTML_END";
static const size_t LAN_CONSOLE_HTML_LEN = sizeof(LAN_CONSOLE_HTML) - 1;
