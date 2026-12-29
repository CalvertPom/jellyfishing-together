#pragma once
// 手机网页控制台：连热点 JellyFishTank 后打开 http://192.168.4.1
static const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>一起捉水母 · JellyFishing Together</title>
<style>
  *{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
  body{margin:0;font-family:-apple-system,"PingFang SC","Microsoft YaHei",sans-serif;color:#e6f7ff;text-align:center;
       background:radial-gradient(120% 55% at 50% 0%,#0a2a44 0%,#061a2b 46%,#020c14 100%);min-height:100vh}
  h1{font-size:20px;margin:16px 0 2px;font-weight:600;letter-spacing:1px}
  .sub{font-size:12.5px;color:#7fb6d4;margin-bottom:14px;min-height:18px}
  .stat{max-width:392px;margin:0 auto 14px;padding:11px 14px;background:#0a2135;border:1px solid #1c4560;
        border-radius:14px;display:flex;justify-content:space-around;font-size:12.5px;color:#8fc0da}
  .stat b{display:block;font-size:19px;color:#eafcff;font-weight:600;margin-top:2px}
  .score{font-size:14px;color:#a9d8ef;margin-bottom:14px}
  .score span{color:#b8ff3c;font-weight:600}
  .score em{color:#ff5fc8;font-style:normal;font-weight:600}
  .wave{display:inline-flex;align-items:center;justify-content:center;background:linear-gradient(180deg,#1e8fb0,#146e8a);
        color:#fff;border:none;border-radius:16px;padding:15px 26px;font-size:16px;font-weight:600;width:300px;max-width:82vw;
        box-shadow:0 6px 16px rgba(20,110,138,.45)}
  .wave:active{filter:brightness(1.15)}
  .pick{display:flex;gap:8px;justify-content:center;margin:10px 0 18px}
  .pick button{background:#10283c;color:#bcd9e9;border:1px solid #21455f;border-radius:10px;padding:7px 16px;font-size:12.5px}
  .pick button.on{background:#17405c;color:#fff;border-color:#3fb6d4}
  .pairs{display:flex;gap:12px;justify-content:center;max-width:392px;margin:0 auto;padding:0 14px}
  .pair{flex:1;border-radius:18px;padding:14px 10px 12px;font-size:15px;font-weight:600}
  .pair .who{font-size:14px;margin-bottom:10px}
  .pair .tip{font-size:10.5px;font-weight:400;opacity:.7;margin-top:9px;line-height:1.5}
  .ops{display:flex;gap:8px}
  .ops button{flex:1;border-radius:12px;padding:13px 2px;font-size:14px;font-weight:600;cursor:pointer;
              color:#eafcff;border:1px solid #3c7c9c;background:#123b52;transition:.12s}
  .ops button:active,.ops button.hit{filter:brightness(1.5);transform:scale(.95)}
  #sbCard{background:#16331c;border:1px solid #7ed44a;color:#d8ff9c}
  #ptCard{background:#33182c;border:1px solid #e86ab8;color:#ffd0ec}
  #sbCard .ops button{background:#1d4a25;border-color:#7ed44a}
  #ptCard .ops button{background:#55203f;border-color:#e86ab8}
  .hint{font-size:12px;color:#6f9db4;margin:18px 18px 26px;line-height:1.65}
  #toast{position:fixed;bottom:16px;left:50%;transform:translateX(-50%);background:#146e8a;color:#fff;
         padding:9px 18px;border-radius:20px;font-size:13px;opacity:0;transition:opacity .2s;pointer-events:none;white-space:nowrap}
</style>
</head>
<body>
  <h1>一起捉水母 · JellyFishing Together</h1>
  <div class="sub" id="status">正在连到鱼缸…</div>

  <div class="stat">
    <div>缸内水母<b id="jn">0</b></div>
    <div>已抓住<b id="ct">0</b></div>
    <div>溜走<b id="ms">0</b></div>
    <div>天上鱼<b id="fs">0</b></div>
  </div>
  <div class="score">海绵宝宝 <span id="sbScore">0</span> 只 &nbsp;·&nbsp; 派大星 <em id="ptScore">0</em> 只</div>

  <button class="wave" onclick="wave()">召唤水母潮</button>
  <div class="pick">
    <button class="on" id="n3" onclick="setN(3,0)">3 只</button>
    <button id="n6" onclick="setN(6,1)">6 只</button>
    <button id="n10" onclick="setN(10,2)">10 只</button>
  </div>

  <div class="pairs">
    <div class="pair" id="sbCard">
      <div class="who">海绵宝宝</div>
      <div class="ops">
        <button onclick="act('jump','sb',this)">跳跃挥网</button>
        <button onclick="act('swing','sb',this)">挥网</button>
      </div>
      <div class="tip">跳起来的同时就挥网，能够到更高的水母</div>
    </div>
    <div class="pair" id="ptCard">
      <div class="who">派大星</div>
      <div class="ops">
        <button onclick="act('jump','pt',this)">跳跃挥网</button>
        <button onclick="act('swing','pt',this)">挥网</button>
      </div>
      <div class="tip">跳起来的同时就挥网，能够到更高的水母</div>
    </div>
  </div>

  <div class="hint">两人默认只在底层举着捕蝶抄网（竹柄＋金属箍＋大圆环＋圆底深网袋）走动，不点按钮不跳也不挥网；<br>
  点「跳跃挥网」会跳起来的同时挥网，能够到更高的水母；「挥网」站着挥，按钮冷却 3 秒；<br>
  水母路过时两人偶尔会自己挥一次网（至少隔 1 分钟），不会每次遇到都挥；<br>
  水母按真实脉动一上一下（收缩上升、松开下降），水母潮从两人够得着/跳起够得着的高度飘过；<br>
  上方有拍翼的蝠鲼、成群摆尾的小鱼、喷水一冲一停的章鱼，一律头朝游动方向游过。<br>
  软网袋会随跑动和挥网甩动、收手后回摆，网袋兜住水母即算抓住。<br>
  连热点 <b>JellyFishTank</b>（无密码）→ 浏览器开 <b>192.168.4.1</b>；板子上的 BOOT 键也能召唤浪潮。</div>
  <div id="toast"></div>
<script>
var waveN=3, lastSb=-1, lastPt=-1;
function toast(t){var e=document.getElementById('toast');e.textContent=t;e.style.opacity=1;clearTimeout(e._t);e._t=setTimeout(function(){e.style.opacity=0},1500);}
function setN(n,i){waveN=n;['n3','n6','n10'].forEach(function(id,k){document.getElementById(id).classList.toggle('on',k===i)});}
function wave(){fetch('/a?act=wave&n='+waveN).then(function(){toast('水母潮来了 · '+waveN+' 只')});}
function act(a,who,el){
  fetch('/a?act='+a+'&who='+who).then(function(r){
    if(r.status===429){toast('挥网冷却中，稍等 3 秒');return;}
    el.classList.add('hit');setTimeout(function(){el.classList.remove('hit')},180);
    if(a==='jump')toast((who==='sb'?'海绵宝宝':'派大星')+'跳起来挥网！');
  });
}
function refresh(){
  fetch('/s',{cache:'no-store'}).then(function(r){return r.json()}).then(function(s){
    document.getElementById('jn').textContent=s.jelly;
    document.getElementById('ct').textContent=s.caught;
    document.getElementById('ms').textContent=s.missed;
    document.getElementById('fs').textContent=s.fish;
    document.getElementById('sbScore').textContent=s.sb;
    document.getElementById('ptScore').textContent=s.pt;
    document.getElementById('status').textContent=(s.sbAir||s.ptAir)?'有人在半空中，快趁机挥网！':'画面在板子屏幕上 · 手机只负责指挥';
    if(lastSb>=0&&s.sb>lastSb)toast('海绵宝宝抓到 1 只！');
    if(lastPt>=0&&s.pt>lastPt)toast('派大星抓到 1 只！');
    lastSb=s.sb;lastPt=s.pt;
  }).catch(function(){document.getElementById('status').textContent='连接中断，确认手机仍连着 JellyFishTank'});
}
refresh();setInterval(refresh,400);
</script>
</body>
</html>
)rawliteral";
