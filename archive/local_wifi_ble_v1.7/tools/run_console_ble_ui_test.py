# -*- coding: utf-8 -*-
# 控制台无头 UI 测试(Web Bluetooth 打桩):
#  1) 模拟旧固件/任意分包(20 字节切断中文) -> 控制台流式解码后城市/课表无乱码
#  2) 模拟页面刷新后自动重连(trySilentReconnect)与 localStorage 标签页恢复
#  3) 已连接时注册 beforeunload 防误刷新
import html, json, os, re, subprocess, sys, threading
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, 'tools')
CONSOLE = os.path.join(ROOT, 'console.html')   # 存档目录内直接相对定位
sample = json.load(open(os.path.join(TOOLS, '_sched_sample_20261226.json'), encoding='utf-8'))
console = open(CONSOLE, encoding='utf-8').read()

shim = r'''<script>
(function(){
  const STATUS_TEXT=__STATUS__, SCH_TEXT=__SCH__;
  const te=new TextEncoder(), td=new TextDecoder();
  const listeners=[]; let rxBuf=new Uint8Array(0);
  const tx={
    value:null,
    addEventListener(t,f){ if(t==='characteristicvaluechanged') listeners.push(f); },
    async startNotifications(){},
    notifyBytes(u8){
      const ab=u8.buffer.slice(u8.byteOffset,u8.byteOffset+u8.byteLength);
      tx.value=new DataView(ab);
      listeners.forEach(f=>{ try{f({target:tx});}catch(e){ window.__shimErr=String(e&&e.stack||e); } });
    }
  };
  // 故意按 20 字节切片(不避让汉字边界), 验证控制台能跨包正确解码;
  // 所有回复走同一队列串行发送(与真实固件 FIFO 一致), 避免多条命令的包交错
  const outQ=[]; let pumping=false;
  function pump(){
    if(!outQ.length){ pumping=false; return; }
    pumping=true;
    tx.notifyBytes(outQ.shift());
    setTimeout(pump,3);
  }
  function reply(text){
    const bytes=te.encode(text);
    for(let i=0;i<bytes.length;i+=20) outQ.push(bytes.slice(i,i+20));
    if(!pumping) pump();
  }
  const rx={
    async writeValue(u8){
      const n=new Uint8Array(rxBuf.length+u8.length); n.set(rxBuf); n.set(u8,rxBuf.length); rxBuf=n;
      for(;;){
        const pos=rxBuf.indexOf(10); if(pos<0) break;
        const line=td.decode(rxBuf.slice(0,pos)); rxBuf=rxBuf.slice(pos+1);
        const cmd=line.trim(), up=cmd.toUpperCase();
        (window.__cmds=window.__cmds||[]).push(cmd);
        if(up==='STATUS') reply(STATUS_TEXT);
        else if(up==='SCHDUMP') reply(SCH_TEXT);
        else reply('OK test\n');
      }
    }
  };
  const svc={ async getCharacteristic(u){ return u===__TX__?tx:rx; } };
  const server={ async getPrimaryService(){ return svc; }, async disconnect(){} };
  const dev={ id:'fake-1', name:'ESP32S3-EPaper', addEventListener(){},
    gatt:{ connected:true, async connect(){ window.__connectCount=(window.__connectCount||0)+1; return server; }, disconnect(){} } };
  Object.defineProperty(navigator,'bluetooth',{configurable:true,value:{
    async getDevices(){ return localStorage.getItem('epaper_ble_id')==='fake-1' ? [dev] : [dev]; },
    async requestDevice(){ return dev; }
  }});
  const _ael=window.addEventListener.bind(window);
  window.addEventListener=function(t,f,o){ if(t==='beforeunload') window.__bu=f; return _ael(t,f,o); };
  window.__shim={tx,dev};
})();
</script>'''
shim = (shim.replace('__STATUS__', json.dumps(sample['STATUS'], ensure_ascii=False))
            .replace('__SCH__', json.dumps(sample['SCHDUMP'], ensure_ascii=False))
            .replace('__TX__', "'e8f10003-5a3c-4b7e-9d21-8c6f0a1b2c3d'"))

preset = r'''<script>
try{
  localStorage.setItem('epaper_conn_mode','ble');
  localStorage.setItem('epaper_ble_id','fake-1');
  localStorage.setItem('epaper_tab','sched');
  localStorage.removeItem('epaper_device_ip');
  window.__lsOk=true;
}catch(e){ window.__lsOk=false; window.__lsErr=String(e); }
</script>'''

runner = r'''<script>
(async()=>{
  const sleep=ms=>new Promise(r=>setTimeout(r,ms));
  const log=[]; let failed=false;
  function chk(n,c,d){
    if(!c) failed=true;
    log.push((c?'PASS ':'FAIL ')+n+(d!==undefined&&d!==''?' | '+String(d):''));
  }
  try{
    let waited=0;
    while(waited<6000 && (typeof connected==='undefined' || !connected || $('s-city').textContent!=='昆明')){ await sleep(100); waited+=100; }
    await sleep(600);
    const g=document.getElementById('sch-grid');
    const txt=g?g.innerText:'';
    const title=document.getElementById('sch-title').value;
    chk('Web Bluetooth 打桩下自动重连成功(刷新后无需点击)', connected===true && (window.__connectCount||0)>=1,
        'connected='+connected+' connectCount='+window.__connectCount);
    chk('自动发 STATUS/SCHDUMP', (window.__cmds||[]).includes('STATUS') && (window.__cmds||[]).includes('SCHDUMP'),
        JSON.stringify((window.__cmds||[]).slice(0,4)));
    chk('跨包(20字节切断中文)解码 天气城市=昆明', $('s-city').textContent==='昆明', JSON.stringify($('s-city').textContent));
    chk('跨包解码 课表标题完整', title==='四(2)班上学期课程表', JSON.stringify(title));
    chk('跨包解码 课表格子无乱码', txt.includes('道德法治') && txt.includes('校本课程') && txt.includes('综合实践'),
        txt.replace(/\s+/g,' ').slice(0,90));
    chk('整页无 U+FFFD 乱码', !document.body.innerText.includes('\ufffd'));
    chk('节次名称正确(含午辅/体育)', periods[4]==='午辅' && periods[6]==='第六节' && periods[7]==='第七节' && schedData[7][3]==='体育活动',
        periods.join(','));
    chk('8 行课表渲染', g.querySelectorAll('.pname').length===8, g.querySelectorAll('.pname').length);
    chk('localStorage 可用', window.__lsOk===true, window.__lsErr||'');
    chk('刷新后恢复上次标签页(课表)', document.querySelector('.tabs button[data-tab="sched"]').classList.contains('active')
        && document.getElementById('pane-sched').classList.contains('active'));
    chk('已注册 beforeunload 防误刷新', typeof window.__bu==='function');
    let dp=false; if(typeof window.__bu==='function'){ window.__bu({preventDefault(){dp=true;},returnValue:''}); }
    chk('已连接时刷新会弹确认', dp===true);
    // 点击其它标签页会记住
    document.querySelector('.tabs button[data-tab="config"]').click();
    chk('切换标签页写入 localStorage', localStorage.getItem('epaper_tab')==='config', localStorage.getItem('epaper_tab'));
    chk('打桩无异常', !window.__shimErr, window.__shimErr||'');
  }catch(e){
    failed=true; log.push('EXCEPTION '+e.name+': '+e.message+' @ '+String(e.stack||'').split('\n')[1]);
  }
  const pre=document.createElement('pre'); pre.id='uitest';
  pre.textContent='UITEST_BEGIN\n'+log.join('\n')+'\nRESULT: '+(failed?'HAS FAIL':'ALL PASS')+'\nUITEST_END';
  document.body.appendChild(pre);
})();
</script>'''

test_html = console.replace('<head>', '<head>\n' + shim + '\n' + preset, 1)
assert '<head>' in test_html
if '</body>' not in test_html:
    raise SystemExit('no </body>')
test_html = test_html.replace('</body>', runner + '\n</body>')
test_path = os.path.join(TOOLS, '_console_ble_test.html')
open(test_path, 'w', encoding='utf-8', newline='\n').write(test_html)

class Quiet(SimpleHTTPRequestHandler):
    def log_message(self, *a): pass

srv = ThreadingHTTPServer(('127.0.0.1', 0), lambda *a, **k: Quiet(*a, directory=TOOLS, **k))
port = srv.server_address[1]
t = threading.Thread(target=srv.serve_forever, daemon=True); t.start()

chrome = r'C:\Program Files\Google\Chrome\Application\chrome.exe'
url = 'http://127.0.0.1:%d/_console_ble_test.html' % port
prof = os.path.join(os.environ.get('TEMP', TOOLS), '_cr_bletest')
r = subprocess.run([chrome, '--headless=new', '--disable-gpu', '--no-first-run', '--disable-extensions',
                    '--user-data-dir=' + prof, '--virtual-time-budget=12000', '--dump-dom', url],
                   capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=90)
srv.shutdown()
m = re.search(r'<pre id="uitest">(.*?)</pre>', r.stdout, re.S)
if not m:
    print('NO UITEST OUTPUT; dom len', len(r.stdout), 'stderr:', r.stderr[-500:])
    sys.exit(2)
out = html.unescape(m.group(1))
print(out)
open(os.path.join(TOOLS, 'console_ble_ui_20261226.log'), 'w', encoding='utf-8').write(out + '\n')
sys.exit(0 if 'ALL PASS' in out else 1)
