// The phone page, served at "/". Plain HTML/JS, talks to /api/*.
#pragma once

static const char PAGE_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Automatic Dew Controller</title>
<style>
:root{--bg:#101214;--card:#1b1e22;--fg:#e6e6e6;--mut:#8a9099;--acc:#4ea1ff;--warn:#ffb347;--bad:#ff5c5c;--ok:#5cd67a;--btn:#2a2e34}
*{box-sizing:border-box}
html{background:var(--bg)}
body{margin:0 auto;max-width:560px;padding:16px;background:var(--bg);color:var(--fg);font:16px system-ui,-apple-system,sans-serif}
body.night{filter:grayscale(1) sepia(1) saturate(6) hue-rotate(-50deg) brightness(.55)}
header{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px;gap:8px}
h1{font-size:20px;margin:0;overflow-wrap:anywhere}
h3{margin:16px 0 4px;font-size:15px}
.badge{padding:3px 10px;border-radius:12px;font-size:13px;font-weight:700;background:#555;color:#000;white-space:nowrap}
.card{background:var(--card);border-radius:12px;padding:14px;margin-bottom:12px}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:12px}
.l{font-size:12px;color:var(--mut);text-transform:uppercase;letter-spacing:.05em}
.v{font-size:26px;font-weight:600}
.chhead{display:flex;justify-content:space-between;align-items:baseline}
.pct{font-size:24px;font-weight:600}
.bar{height:10px;background:var(--btn);border-radius:5px;overflow:hidden;margin:8px 0 10px}
.bar>div{height:100%;background:var(--acc);width:0;transition:width .4s}
.row{display:flex;gap:6px;flex-wrap:wrap;align-items:center}
button{background:var(--btn);color:var(--fg);border:0;border-radius:8px;padding:9px 13px;font-size:14px}
button.on{background:var(--acc);color:#000;font-weight:600}
label{display:flex;justify-content:space-between;align-items:center;padding:5px 0;font-size:14px;gap:10px}label.inl{justify-content:flex-start;padding:0 0 0 8px}#nf h3{margin:18px 0 2px}#nf h3:first-child{margin-top:10px}#nf h3+.mut{margin:0 0 4px}.conf{border-top:1px solid #3a3f46;margin-top:14px;padding-top:6px}.conf .mut{margin:0}.mut.bad{color:#ff6b6b}
input{background:var(--btn);color:var(--fg);border:1px solid #3a3f46;border-radius:6px;padding:6px;font-size:15px}
input[type=number]{width:80px}input[type=text]{width:150px}
input[type=checkbox]{width:22px;height:22px}
select{background:var(--btn);color:var(--fg);border:1px solid #3a3f46;border-radius:6px;padding:6px;font-size:15px}
.rm{padding:6px 0;border-top:1px solid #2a2e34}.rm:first-of-type{border-top:0}
summary{cursor:pointer;font-weight:600}
.mut{color:var(--mut);font-size:13px}
</style></head><body>
<header><h1 id="name">ADC</h1><span class="badge" id="state">...</span></header>
<div class="card" id="setup" style="display:none;border:1px solid var(--warn)"></div>
<div class="card grid">
 <div><div class="l">Air temp</div><div class="v" id="t">-</div></div>
 <div><div class="l">Humidity</div><div class="v" id="rh">-</div></div>
 <div><div class="l">Dew point</div><div class="v" id="dp">-</div></div>
 <div><div class="l">Spread</div><div class="v" id="sp">-</div></div>
</div>
<div class="card" id="lk" style="display:none"></div>
<div id="chs"></div>
<details class="card" id="setd"><summary>Settings</summary><form id="f"></form></details>
<details class="card" id="netd"><summary>Network and passwords</summary><form id="nf">
 <h3>Home WiFi</h3>
 <label>Name <input type="text" name="ssid" id="ssid" list="nets" autocomplete="off"></label>
 <label>Password <input type="password" name="pass" id="npass" autocomplete="new-password"></label>
 <h3>Second WiFi <span class="mut">(optional)</span></h3>
 <p class="mut">Such as a garden or observatory network. The box joins whichever it can see, and the stronger if both.</p>
 <label>Name <input type="text" name="ssid2" id="ssid2" list="nets" autocomplete="off"></label>
 <label>Password <input type="password" name="pass2" id="npass2" autocomplete="new-password"></label>
 <p class="row"><button type="button" id="scan">Find networks</button><span class="mut" id="scant">Then tap a name box to pick one.</span></p>
 <datalist id="nets"></datalist>
 <p class="mut" id="won"></p>
 <h3>The box's own WiFi <span id="hsn" class="mut"></span></h3>
 <p class="mut">It starts when your home WiFi isn't found, such as in the field.</p>
 <label>Password <input type="password" name="ap" id="nap" autocomplete="new-password"></label>
 <h3>Updates over WiFi</h3>
 <p class="mut">A password for installing new firmware over WiFi. Updates are off until one is set.</p>
 <label>Password <input type="password" name="ota" id="nota" autocomplete="new-password"></label>
<label id="linkf" style="display:none">Link key (master/remote) <input type="password" name="link" autocomplete="new-password" placeholder="blank: update password"></label>
 <p class="mut" id="linkt" style="display:none">The link key must match on every box in a master/remote group.</p>
 <div id="curl" class="conf"><label>Current update password <input type="password" name="cur" autocomplete="current-password" placeholder="needed to save"></label>
 <p class="mut">Changes here need the update password you have now.</p></div>
 <p class="row"><button type="submit">Save</button><label class="inl"><input type="checkbox" id="nshow"> Show passwords</label></p>
 <p class="mut" id="nsaved">Leave a password blank to keep it. Changes are used after a restart.</p>
 <h3>Setup</h3>
 <p class="row"><button type="button" id="rerun">Run setup again</button></p>
 <p class="mut">Brings back the step-by-step setup page (name, WiFi, passwords, straps)<span id="rerunc" style="display:none">; it needs the current update password above</span>.</p>
</form></details>
<p class="mut" id="foot"></p>
<p class="row"><button id="night" type="button">Night mode</button></p>
<script>
const $=id=>document.getElementById(id);
const f1=v=>v==null?'-':v.toFixed(1);
const STATE_COL={OK:'var(--ok)',HOLD:'var(--warn)',WAIT:'#888',DRYING:'var(--acc)',FALLBACK:'var(--bad)'};
const PRESETS=[['Auto',-1],['Off',0],['25%',25],['50%',50],['100%',100]];
let built=0;
function post(url,data){return fetch(url,{method:'POST',body:new URLSearchParams(data)});}
function upt(s){const h=Math.floor(s/3600),m=Math.floor(s%3600/60);return h+'h '+m+'m';}
function buildChannels(ch){
 let h='';
 ch.forEach((c,i)=>{h+=`<div class="card" id="c${i}"><div class="chhead"><div><b id="cn${i}"></b> <span class="mut" id="cm${i}"></span></div><span class="pct" id="cp${i}"></span></div>
 <div class="mut" id="cs${i}"></div><div class="bar"><div id="cb${i}"></div></div><div class="row" id="cr${i}">`+
 PRESETS.map(p=>`<button type="button" data-ch="${i}" data-v="${p[1]}">${p[0]}</button>`).join('')+`</div></div>`;});
 $('chs').innerHTML=h; built=ch.length;
 document.querySelectorAll('[data-ch]').forEach(b=>b.onclick=async()=>{await post('/api/override',{ch:b.dataset.ch,pct:b.dataset.v});poll();});
}
function render(s){
 $('name').textContent=s.name;document.title=s.name;
 const b=$('state');b.textContent=s.state;b.style.background=STATE_COL[s.state]||'#888';
 $('t').textContent=f1(s.t)+'°';$('rh').textContent=s.rh==null?'-':s.rh.toFixed(0)+'%';
 $('dp').textContent=f1(s.dp)+'°';$('sp').textContent=f1(s.spread)+'°';
 renderLink(s);
 if(built!==s.ch.length)buildChannels(s.ch);
 s.ch.forEach((c,i)=>{
  $('cn'+i).textContent='CH'+(i+1)+' '+c.name;
  $('cm'+i).textContent=c.en?c.mode+(c.ovr>=0||c.hot?'':' (max '+c.max+'%)'):'Disabled';
  $('cs'+i).textContent=c.st==null?(c.prb?'Strap probe not reading':''):'Strap '+c.st.toFixed(1)+'°'+(s.dp==null?'':' · '+(c.st-s.dp).toFixed(1)+'° above dew point');
  $('cs'+i).style.color=c.hot?'var(--bad)':'';
  $('cp'+i).textContent=c.en?Math.round(c.duty)+'%':'';
  $('cb'+i).style.width=c.duty+'%';
  $('cr'+i).style.display=c.en?'':'none';
  $('cr'+i).querySelectorAll('button').forEach(x=>x.classList.toggle('on',+x.dataset.v===c.ovr));
 });
 $('foot').textContent=(s.wifi==='AP'?'Hotspot ':'WiFi ')+s.ip+(s.wifi==='AP'?'':' · '+s.rssi+' dBm')+
  ' · '+(s.sensor?s.sensor+' · ':'')+(s.p==null?'':s.p.toFixed(0)+' hPa · ')+(s.vin==null?'':s.vin.toFixed(1)+' V in · ')+'up '+upt(s.uptime)+' · fw '+s.fw;
}
const dbm=v=>v==null?'':' · '+v+' dBm';
const ago=s=>s==null?'never':s<90?s+' s ago':Math.round(s/60)+' min ago';
function renderLink(s){
 const k=$('lk');
 if(s.link){const l=s.link,o=l.own;
  let h='<div class="l">Link to master</div>';
  if(l.using)h+=`<div>Using readings from <b>${l.master}</b>${dbm(l.rssi)} · heard ${ago(l.age)}</div>`;
  else if(l.up)h+=`<div>Hearing <b>${l.master}</b> but it has no reading: using own sensor</div>`;
  else h+=`<div style="color:var(--warn)">${l.master?'Master '+l.master+' last heard '+ago(l.age):'No master heard yet'}: using own sensor</div>`+
   (l.searching?'<div class="mut">Searching WiFi channels for it…</div>':'');
  h+=`<div class="mut">Own sensor: ${o.state}${o.t==null?'':' · '+f1(o.t)+'° · '+o.rh.toFixed(0)+'% · spread '+f1(o.spread)+'°'}`+
   ` · WiFi channel ${s.wch}${l.want?' · master set to '+l.want:''}</div>`;
  k.innerHTML=h;k.style.display='';
 }else if(s.remotes){
  let h='<div class="l">Remote boxes</div>';
  if(!s.remotes.length)h+=`<div class="mut">None heard yet. Set a box's role to Remote (WiFi channel ${s.wch}).</div>`;
  s.remotes.forEach(r=>{
   h+=`<div class="rm"><div class="chhead"><b>${r.name}</b><span style="color:${r.up?'var(--ok)':'var(--bad)'}">${r.up?'linked':'offline'}</span></div>`+
   `<div>`+r.ch.map((c,i)=>'CH'+(i+1)+' '+(c.en?c.duty+'% '+c.mode:'off')).join(' · ')+`</div>`+
   `<div class="mut">${r.using?'Using these readings':'Using own sensor ('+r.own+')'} · heard ${ago(r.age)}${dbm(r.rssi)} · fw ${r.fw}</div></div>`;});
  k.innerHTML=h;k.style.display='';
 }else k.style.display='none';
}
async function poll(){
 try{const r=await fetch('/api/status');render(await r.json());}
 catch(e){const b=$('state');b.textContent='No connection';b.style.background='var(--bad)';}
}
function num(n,v,step,min,max){return `<input type="number" name="${n}" value="${v}" step="${step}" min="${min}" max="${max}">`;}
let NET={},SHARE=false;   // sharing readings between boxes: hidden unless this box already has a role set
function showShare(){$('linkf').style.display=$('linkt').style.display=SHARE?'':'none';}
async function loadNet(){
 NET=await (await fetch('/api/net')).json();
 $('ssid').value=NET.ssid;$('npass').placeholder=NET.pass?'saved':'none';
 $('ssid2').value=NET.ssid2||'';$('npass2').placeholder=NET.pass2?'saved':'none';
 $('won').textContent=NET.on?'Now on '+NET.on+'.':'';
 $('nap').placeholder=NET.apdefault?'adc-setup: set your own':'saved';$('nota').placeholder=NET.ota?'saved':'not set: updates off';
 $('curl').style.display=$('rerunc').style.display=NET.ota?'':'none';
 const w=[];
 if(!NET.ssid&&!NET.ssid2)w.push('No home WiFi is set: the box is on its own hotspot. Set your WiFi under Network and passwords, then restart.');
 if(!NET.ota)w.push('No update password: firmware updates over WiFi are off until you set one under Network and passwords.');
 if(NET.apdefault)w.push('The hotspot still has the default password (adc-setup): set your own under Network and passwords.');
 const k=$('setup');k.textContent='';w.forEach(t=>{const d=document.createElement('div');d.textContent=t;d.style.margin='4px 0';k.appendChild(d)});
 k.style.display=w.length?'':'none';
}
$('nshow').onchange=e=>$('nf').querySelectorAll('input[name=pass],input[name=pass2],input[name=ap],input[name=ota],input[name=link],input[name=cur]').forEach(i=>i.type=e.target.checked?'text':'password');
$('scan').onclick=async()=>{
 const t=$('scant');t.textContent='Looking…';let again=1;
 for(let i=0;i<20;i++){
  let r;try{r=await (await fetch('/api/scan'+(again?'?again=1':''))).json();}catch(e){break;}
  again=0;
  if(!r.busy){
   $('nets').innerHTML=r.nets.map(n=>'<option value="'+n.s.replace(/&/g,'&amp;').replace(/"/g,'&quot;').replace(/</g,'&lt;')+'">'+n.r+' dBm</option>').join('');
   t.textContent=r.nets.length?r.nets.length+' found: tap a name box to pick one.':'None found.';return;}
  await new Promise(z=>setTimeout(z,1000));
 }
 t.textContent='No answer: try again.';
};
$('rerun').onclick=async()=>{
 if(!confirm('Go back to the setup page? Your settings stay until you save it.'))return;
 const r=await post('/api/rerun',{cur:$('nf').elements.cur.value});
 if(r.ok)location.href='/';else $('nsaved').textContent=await r.text();
};
$('nf').onsubmit=async e=>{
 e.preventDefault();const d={};
 new FormData($('nf')).forEach((v,k)=>{if(v!==''||k==='ssid'||k==='ssid2')d[k]=v;});
 const r=await post('/api/net',d);
 $('nsaved').textContent=r.ok?'Saved: restart the box to use them':await r.text();
 $('nsaved').classList.toggle('bad',!r.ok);
 if(r.ok){$('nf').querySelectorAll('input[name=pass],input[name=pass2],input[name=ap],input[name=ota],input[name=link],input[name=cur]').forEach(i=>i.value='');loadNet();}
};
async function loadSettings(){
 const s=await (await fetch('/api/settings')).json();
 SHARE=s.role!=='standalone';showShare();$('hsn').textContent=s.hotspot?'('+s.hotspot+')':'';if(NET.ssid!==undefined)loadNet();
 let h=`<label>Box name <input type="text" name="name" value="${s.name}"></label>
 <label>Sensor fault: fixed %${num('fallback',s.fallback,5,0,100)}</label>
 <label>Air temp correction (°C, minus if it reads warm)${num('toff',s.toff,0.1,-10,10)}</label>
 <label>Channels in use <select name="nch">`+[1,2,3].filter(n=>n<=Math.max(2,s.nch)&&n<=s.maxch).map(n=>`<option value="${n}" ${s.nch===n?'selected':''}>${n}</option>`).join('')+`</select></label>
 ${s.nch!==s.nchnow?'<p class="mut" style="color:var(--warn)">Restart the box to change the number of channels.</p>':''}
 `+(SHARE?`<label>Role <select name="role">`+['standalone','master','remote'].map(r=>`<option value="${r}" ${s.role===r?'selected':''}>${r[0].toUpperCase()+r.slice(1)}</option>`).join('')+`</select></label>
 <label>Master's box name (remote) <input type="text" name="master" value="${s.master}" placeholder="any"></label>
 <p class="mut">Master: shares its readings with remote boxes. Remote: uses the master's readings, and its own sensor if the master goes quiet for a minute. Role takes effect after a restart.</p>`:'');
 s.ch.forEach((c,i)=>{h+=`<h3>Channel ${i+1}</h3>
 <label>Name <input type="text" name="c${i}name" value="${c.name}"></label>
 <label>Enabled <input type="checkbox" name="c${i}en" ${c.en?'checked':''}></label>
 <label>Off when spread above (°C)${num('c'+i+'off',c.off,0.5,1,20)}</label>
 <label>Full when spread below (°C)${num('c'+i+'full',c.full,0.5,0,19.5)}</label>
 <label>Max %${num('c'+i+'max',c.max,5,0,100)}</label>
 <label>Trickle %${num('c'+i+'trk',c.trk,1,0,100)}</label>
 <label>Trickle when RH above %${num('c'+i+'trh',c.trh,1,50,100)}</label>
`+(c.pin===false?'<p class="mut">No strap probe input on this channel.</p>':`
 <label>Strap probe fitted <input type="checkbox" name="c${i}prb" ${c.prb?'checked':''}></label>
 <p class="mut">With a strap probe fitted:</p>
 <label>Off when strap is above dew point by (°C)${num('c'+i+'pof',c.pof,0.5,1,20)}</label>
 <label>Full when strap is above dew point by (°C)${num('c'+i+'pfu',c.pfu,0.5,0,19.5)}</label>
 <label>Overheat cut-out (°C)${num('c'+i+'tmx',c.tmx,1,20,60)}</label>`);});
 h+=`<p class="row"><button type="submit">Save</button><span class="mut" id="saved"></span></p>
 <p class="mut">Manual buttons reset to Auto on restart. A new box name takes effect after a restart.</p>
 <p class="row"><button type="button" id="rb">Restart box</button></p>`;
 $('f').innerHTML=h;
 $('rb').onclick=async()=>{if(confirm('Restart the box?')){await post('/api/restart',{});$('saved').textContent='Restarting...';}};
}
$('f').onsubmit=async e=>{
 e.preventDefault();const d={};
 new FormData($('f')).forEach((v,k)=>d[k]=v);
 $('f').querySelectorAll('input[type=checkbox]').forEach(c=>d[c.name]=c.checked?'1':'0');
 const r=await post('/api/settings',d);
 await loadSettings();$('saved').textContent=r.ok?'Saved':'Save failed';poll();
};
function setNight(on){document.body.classList.toggle('night',on);try{localStorage.setItem('night',on?'1':'0');}catch(e){}}
$('night').onclick=()=>setNight(!document.body.classList.contains('night'));
try{setNight(localStorage.getItem('night')==='1');}catch(e){}
loadSettings();loadNet();poll();setInterval(poll,5000);
</script></body></html>)HTML";
