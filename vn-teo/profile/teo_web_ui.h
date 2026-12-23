#pragma once
static constexpr char TeoWebPage[]=R"TEOHTML(<!doctype html>
<html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1"><title>TÈO Wi-Fi</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#101b21;color:#eaf2f0;font:16px system-ui,sans-serif}main{max-width:460px;margin:auto;padding:18px}h1{font-size:25px;margin:0 0 14px}p{color:#b6c6ca}section{background:#20313a;border-radius:16px;padding:16px;margin:14px 0}button,input{font:inherit;border:0;border-radius:12px;padding:14px}button{background:#344c57;color:#fff;min-height:52px;touch-action:none;user-select:none}button:active{background:#417e77}input[type=password]{width:100%;background:#101b21;color:white;border:1px solid #60757b}input[type=range]{width:100%;accent-color:#72d9b7;padding:0}.wide{width:100%;margin-top:10px}.pad{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}.pad button{font-size:23px;height:74px}.red{background:#b82d41}.green{background:#176850}.modes{display:grid;grid-template-columns:1fr 1fr;gap:8px}label{display:flex;justify-content:space-between}#msg{min-height:2em;overflow-wrap:anywhere}.hidden{display:none}.status{display:flex;justify-content:space-between;gap:8px;font-size:14px}.pill{background:#12232d;border-radius:9px;padding:9px;flex:1}button:disabled{opacity:.45}
</style></head><body><main><h1>TÈO · Điều khiển</h1>
<section id="pair"><label for="pin">Mã ghép nối trên TFT / Serial</label><input id="pin" type="password" inputmode="numeric" maxlength="8" autocomplete="off"><button id="connect" class="wide green">Kết nối</button><p>Mạng Wi-Fi nội bộ đáng tin cậy.</p></section>
<div id="controls" class="hidden"><section class="status"><div class="pill">Phía trước<br><b id="cm">—</b></div><div class="pill">Chế độ<br><b id="mode">—</b></div><div class="pill">PWM đặt<br><b id="duty">—</b></div></section>
<section><div class="modes"><button id="manual">Thủ công</button><button id="auto" class="green">Tự hành</button></div><p>Giữ nút để chạy, thả để dừng.</p><div class="pad"><span></span><button data-dir="0" aria-label="Tiến">↑</button><span></span><button data-dir="2" aria-label="Trái">←</button><button id="stop" class="red">■</button><button data-dir="3" aria-label="Phải">→</button><span></span><button data-dir="1" aria-label="Lùi">↓</button><span></span></div></section>
<section><label for="speed">Công suất <b id="pct">60%</b></label><input id="speed" type="range" min="40" max="100" step="5" value="60"><p>Tự hành tối đa 75% khi thử nghiệm.</p></section>
<button id="emergency" class="wide red">DỪNG KHẨN CẤP</button></div><p id="msg" role="status"></p></main>
<script>
const $=id=>document.getElementById(id);
const client=Array.from(crypto.getRandomValues(new Uint8Array(16)),n=>n.toString(16).padStart(2,'0')).join('');
let key='',paired=false,holding=false,seq=0,timer=null,refresh=null;
function message(s){$('msg').textContent=s}
function show(s){$('cm').textContent=s.cm>=0?s.cm+' cm':'Không có ECHO';$('mode').textContent=s.auto?'Tự hành':s.moving?'Đang chạy':'Dừng';$('duty').textContent=(s.auto?s.auto_speed:s.speed)+'%';document.querySelectorAll('[data-dir]').forEach(b=>b.disabled=s.auto&&!holding)}
async function command(s){const res=await fetch('/control',{method:'POST',cache:'no-store',headers:{'Content-Type':'text/plain','X-TEO-PIN':key,'X-TEO-Client':client},body:s,keepalive:s==='release'||s==='stop'||s==='emergency'});if(!res.ok)throw Error(res.status===401?'Mã sai hoặc đã có điện thoại khác':'Lệnh bị từ chối / khóa an toàn');const v=await res.json();show(v);if(!v.ok)throw Error('Lệnh bị từ chối / khóa an toàn');return v}
function cancelHold(){holding=false;seq++;clearTimeout(timer);timer=null}
function release(){const was=holding;cancelHold();if(paired&&was)command('release').catch(()=>message('Đã mất kết nối; bộ điều khiển có timeout.'))}
async function renew(n){if(!holding||seq!==n)return;try{await command('hold');if(holding&&seq===n)timer=setTimeout(()=>renew(n),150)}catch(e){release();message(e.message)}}
async function press(e){if(!paired||holding)return;e.preventDefault();e.currentTarget.setPointerCapture(e.pointerId);holding=true;const n=++seq;try{await command('press '+e.currentTarget.dataset.dir);if(holding&&seq===n)timer=setTimeout(()=>renew(n),100);else await command('release')}catch(err){release();message(err.message)}}
$('connect').onclick=async()=>{key=$('pin').value.trim();if(!/^\d{8}$/.test(key)){message('Nhập 8 chữ số');return}try{const v=await command('status');paired=true;$('pin').value='';$('pair').classList.add('hidden');$('controls').classList.remove('hidden');$('speed').value=v.speed;$('pct').textContent=v.speed+'%';message('Đã kết nối');refresh=setInterval(()=>{if(!holding)command('status').catch(e=>message(e.message))},1500)}catch(e){message(e.message)}};
for(const b of document.querySelectorAll('[data-dir]')){b.onpointerdown=press;b.onpointerup=release;b.onpointercancel=release;b.onlostpointercapture=release}
window.addEventListener('blur',release);window.addEventListener('pagehide',release);document.addEventListener('visibilitychange',()=>{if(document.hidden)release()});
for(const id of ['auto','manual','stop','emergency'])$(id).onclick=async()=>{cancelHold();try{await command(id);message('Đã nhận lệnh')}catch(e){message(e.message)}};
$('speed').oninput=()=>{$('pct').textContent=$('speed').value+'%'};
$('speed').onchange=()=>command('speed '+$('speed').value).catch(e=>message(e.message));
</script></body></html>)TEOHTML";
