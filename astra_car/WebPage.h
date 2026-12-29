#pragma once
const char WEB_PAGE_HTML[] PROGMEM = R"ASTRA(<!doctype html>
<html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>ASTRA · 驾驶台</title>
<style>
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{background:#101316;color:#f7f4ef;font:15px system-ui,sans-serif;margin:0;user-select:none;-webkit-user-select:none;overscroll-behavior:none}
main{max-width:920px;margin:auto;padding:12px max(14px,env(safe-area-inset-left));display:grid;gap:12px}
header,footer,.bar{display:flex;align-items:center;justify-content:space-between;gap:10px}
strong{font:italic 900 24px Arial;letter-spacing:2px}strong i{color:#ff823e}
button{border:1px solid #414649;border-radius:14px;background:#272d31;color:inherit;font:bold 16px system-ui;padding:11px 16px;touch-action:none}
button:disabled{opacity:.45}
#kill{background:#d84034;border-color:#ff766a;color:white;min-width:90px}
#arm{background:#ff8847;color:#191714;border:0;min-width:105px}
#state{font-size:13px;color:#ffad78;margin-left:auto}
.view{position:relative;display:grid;place-items:center;background:radial-gradient(#20292e,#11181b);height:clamp(160px,34svh,376px);overflow:hidden;border:1px solid #363f43;border-radius:18px}
img{width:100%;height:100%;object-fit:contain;position:absolute;pointer-events:none}
#hint{color:#95a2a8}
.bar{position:absolute;bottom:9px;left:10px;right:10px}
#fps,#cam{font:13px monospace;background:#101416dc;padding:7px 11px;border-radius:9px}
section{display:grid;grid-template-columns:1.6fr 1fr;gap:12px}
.pad,.drive{display:grid;gap:10px}
.pad{background:#20262a;border-radius:18px;padding:14px;align-content:space-between}
label{display:flex;justify-content:space-between;color:#bfcbce;font-size:13px}
output,code{font: bold 15px monospace;color:#ffad78}
input{margin:0;width:100%;height:42px;accent-color:#ff8645;touch-action:none}
#steer{border-radius:14px;background:repeating-linear-gradient(90deg,#444b4f 0 1px,transparent 1px 10%) center/100% 14px no-repeat,#14191c;display:flex;align-items:center;justify-content:space-between;position:relative;padding:0 6px;height:76px;touch-action:none;color:#879398}
#knob{position:absolute;left:50%;transform:translateX(-50%);height:80%;width:27px;border-radius:9px;background:#ff8645;pointer-events:none}
.drive button{display:grid;place-content:center;min-height:83px;font-size:18px}
.drive b{font:28px monospace}
.active{background:#ff8645;color:#111}
footer{font-size:13px;color:#a9b4bb}footer div{line-height:1.8}
@media(orientation:portrait) and (min-height:700px){
section{height:clamp(230px,calc(52svh - 114px),360px)}
#steer{height:13svh;max-height:155px}
}
@media(orientation:landscape) and (min-width:620px){
main{grid-template-columns:1fr 1fr;gap:10px;padding-block:7px}header,footer{grid-column:1/-1}
.view{height:auto;min-height:186px}section{height:clamp(190px,calc(100svh - 130px),350px)}
.pad{padding:10px;gap:3px}#steer{height:clamp(52px,18svh,94px)}footer br{display:none}footer code{margin-right:12px}
}
</style>
<main>
<header><strong><i>///</i> ASTRA</strong><span id="state">连接中</span><button id="kill">急停</button></header>
<div class="view"><span id="hint">摄像头待机</span><img id="feed" hidden alt=""><div class="bar"><span id="fps">— FPS</span><button id="cam">开启视频</button></div></div>
<section>
<div class="pad">
<label>转向 · 松手回正<output id="us">1600 µs</output></label>
<div id="steer"><span>左</span><i id="knob"></i><span>右</span></div>
<label for="limit">油门上限<output id="pct">68%</output></label>
<input type="range" id="limit" min="0" max="70" value="68">
</div>
<div class="drive"><button disabled id="go"><b>↑</b>前进</button><button disabled id="back">倒车<b>↓</b></button></div>
</section>
<footer><div><code id="duty">PWM 0%</code><br>按住行驶，松手滑停</div><button id="arm" disabled>解锁驾驶</button></footer>
</main>
<script>
const $=id=>document.getElementById(id)
let session=0, epoch=0, busy=false, steer=0, dir=0, turnId=null, driveId=null
let online=false, status=null, video=false, lastTime=0, frames=0
const throttle=()=>dir*Number($('limit').value)
function render(){
 const s=status, reason=!online?'未连接':!s.ready?'驱动未就绪':s.fault?'驱动故障':session?'已解锁':s.armed?'等待锁定':s.reason==='timeout'?'超时锁定':s.reason==='fault'?'故障锁定':'已锁定'
 $('state').textContent=reason
 $('arm').disabled=!online||!s.ready||!!s.fault||(!session&&(!!s.armed||busy))
 $('arm').textContent=session?'锁定':'解锁驾驶'
 $('go').disabled=$('back').disabled=!session
 $('go').classList.toggle('active',dir>0)
 $('back').classList.toggle('active',dir<0)
 $('knob').style.left=(50+steer*.41)+'%'
 $('pct').textContent=$('limit').value+'%'
 $('us').textContent=(session?s.us:1600)+' µs'
 $('duty').textContent='PWM '+(session?s.duty:0)+'%'
 $('cam').disabled=!s?.camera
 if(!video) $('hint').textContent=s&&!s.camera?'摄像头未就绪':'摄像头待机'
}
function stop(){
 ++epoch
 session=dir=steer=0
 driveId=turnId=null
 render()
 navigator.sendBeacon('/control',new URLSearchParams({op:'stop'}))
}
async function request(arm=false){
 if(busy)return
 busy=true
 if(arm)$('arm').disabled=true
 const n=epoch, token=session, ctrl=new AbortController()
 const timer=setTimeout(()=>ctrl.abort(),token?270:900)
 try{
   const opts={signal:ctrl.signal,cache:'no-store'}
   if(token||arm){
     opts.method='POST'
     opts.body=new URLSearchParams({op:arm?'arm':'drive',id:token,d:throttle(),s:steer})
   }
   const r=await fetch(opts.method?'/control':'/status',opts)
   const data=await r.json()
   if(n!==epoch)return
   status=data;online=true
   if(!r.ok||data.fault||!data.ready){
     if(token)stop()
   }else if(arm)session=data.id
   const t=performance.now()
   if(t-lastTime>950){
     $('fps').textContent=video&&lastTime?Math.max(0,Math.round((data.frames-frames)*1000/(t-lastTime)))+' FPS':'— FPS'
     frames=data.frames;lastTime=t
   }
 }catch{
   if(n===epoch){online=false;if(token||arm)stop()}
 }finally{
   clearTimeout(timer);busy=false;render()
 }
}
$('arm').onclick=()=>session?stop():request(true)
$('kill').onpointerdown=stop
$('kill').onclick=e=>{if(!e.detail)stop()}
$('limit').oninput=render
function turn(e){
 if(e.pointerId!==turnId)return
 const b=$('steer').getBoundingClientRect()
 steer=Math.max(-100,Math.min(100,Math.round(((e.clientX-b.left)/b.width-.5)*244)))
 render()
}
for(const el of [$('steer'),$('go'),$('back')]){
 el.onpointerdown=e=>{
   if(!session||e.button!==0)return
   if(el===$('steer')){
     if(turnId!==null)return
     turnId=e.pointerId;turn(e)
   }else{
     if(driveId!==null)return
     driveId=e.pointerId;dir=el===$('go')?1:-1
   }
   el.setPointerCapture(e.pointerId);render();request()
 }
 el.onpointermove=turn
 el.onpointerup=el.onpointercancel=el.onlostpointercapture=e=>{
   if(e.pointerId===turnId){steer=0;turnId=null}
   else if(e.pointerId===driveId){dir=0;driveId=null}
   else return
   render();request()
 }
}
function camera(on){
 video=on
 $('feed').hidden=!on
 $('cam').textContent=on?'关闭视频':'开启视频'
 if(on){$('hint').textContent='等待画面';$('feed').src='http://'+location.hostname+':81/stream'}
 else{$('feed').removeAttribute('src');$('fps').textContent='— FPS'}
 render()
}
$('feed').onerror=()=>{if(video)camera(false)}
$('cam').onclick=()=>camera(!video)
window.onblur=window.onpagehide=stop
document.onvisibilitychange=()=>{if(document.hidden){stop();camera(false)}}
document.oncontextmenu=e=>e.preventDefault()
document.onkeydown=e=>{if(e.key==='Escape')stop()}
request()
let ticks=0
setInterval(()=>{if(!document.hidden&&(session||++ticks%8===0))request()},70)
</script></html>)ASTRA";
