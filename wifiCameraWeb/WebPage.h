#pragma once
#include <Arduino.h>
const char WEB_PAGE_HTML[] PROGMEM = R"HTML(
<!doctype html><html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>XIAO Camera</title><style>body{font-family:system-ui;background:#101820;color:#eee;max-width:850px;margin:30px auto;padding:16px}button{padding:14px;margin:5px}img{width:100%;max-width:100%;image-rendering:auto}pre{white-space:pre-wrap}</style>
<h1>XIAO Camera - Direct Wi-Fi</h1><p>MJPEG - 640 x 480 - Limit: 25 FPS</p>
<button id="startButton">Start Stream</button><button id="stopButton">Stop Stream</button>
<button data-led="on">LED ON</button><button data-led="off">LED OFF</button><button data-led="blink">LED BLINK</button>
<p id="message">Stream stopped</p><img id="video"><pre id="status"></pre>
<script>
(()=>{
const video=document.getElementById('video'), message=document.getElementById('message');
async function command(path){const c=new AbortController();const timer=setTimeout(()=>c.abort(),4000);try{const r=await fetch(path,{signal:c.signal,cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);return r;}catch(e){message.textContent='Request failed: '+e.message;throw e;}finally{clearTimeout(timer);}}
async function start(){try{const s=await (await command('/api/stream/start')).json();if(!s.cameraReady)throw Error('Camera unavailable');video.src='http://'+location.hostname+':81/stream?t='+Date.now();message.textContent='Streaming';}catch(e){message.textContent=e.message;}}
async function stopStream(){video.removeAttribute('src');try{await command('/api/stream/stop');message.textContent='Stream stopped';}catch(e){message.textContent=e.message;}}
video.onerror=()=>message.textContent='Stream disconnected. Press Start Stream to reconnect.';
async function refresh(){try{const s=await (await command('/api/status')).json();document.getElementById('status').textContent=JSON.stringify(s,null,2);}catch(e){message.textContent='Device unavailable: '+e.message;}finally{setTimeout(refresh,1000);}}refresh();
document.getElementById('startButton').addEventListener('click',start);
document.getElementById('stopButton').addEventListener('click',stopStream);
document.querySelectorAll('[data-led]').forEach(b=>b.addEventListener('click',async()=>{try{await command('/api/led/'+b.dataset.led);message.textContent='LED: '+b.dataset.led;}catch(e){}}));
})();
</script></html>
)HTML";
