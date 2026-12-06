// The first-time setup page, served at "/" until setup is done. On a new box's
// hotspot it opens by itself on a phone (captive portal, see startAp). Talks to
// /api/setup and /api/scan; the strap choices match the build guide's.
#pragma once

static const char SETUP_HTML[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Set up your ADC</title>
<style>
:root{--bg:#101214;--card:#1b1e22;--fg:#e6e6e6;--mut:#8a9099;--acc:#4ea1ff;--warn:#ffb347;--bad:#ff5c5c;--ok:#5cd67a;--btn:#2a2e34}
*{box-sizing:border-box}
html{background:var(--bg)}
body{margin:0 auto;max-width:520px;padding:16px;background:var(--bg);color:var(--fg);font:16px system-ui,-apple-system,sans-serif}
h1{font-size:20px;margin:0 0 4px}
h2{font-size:17px;margin:0 0 8px}
.card{background:var(--card);border-radius:12px;padding:16px;margin:12px 0}
.mut{color:var(--mut);font-size:14px}
.dots{display:flex;gap:6px;margin:6px 0 0}.dots i{flex:1;height:4px;border-radius:2px;background:var(--btn)}.dots i.on{background:var(--acc)}
label{display:block;font-size:14px;color:var(--mut);margin:12px 0 4px}
input,select{width:100%;background:var(--btn);color:var(--fg);border:1px solid #3a3f46;border-radius:8px;padding:10px;font-size:16px}
button{background:var(--btn);color:var(--fg);border:0;border-radius:8px;padding:11px 16px;font-size:15px}
button.go{background:var(--acc);color:#000;font-weight:600}
.nav{display:flex;justify-content:space-between;gap:8px;margin-top:16px}
.nets{display:flex;flex-direction:column;gap:6px;margin-top:8px;max-height:260px;overflow:auto}
.nets button{display:flex;justify-content:space-between;text-align:left}
.nets button.on,.seg button.on{background:var(--acc);color:#000;font-weight:600}.nets button.on .mut{color:#000}
.seg{display:flex;gap:6px}.seg button{flex:1}
.err{color:var(--bad);font-size:14px;min-height:1em;margin:8px 0 0}
.warn{border:1px solid var(--warn);border-radius:8px;padding:8px 10px;font-size:14px;margin:8px 0}
code,b.addr{font-size:17px;color:var(--acc)}
[hidden]{display:none!important}
.after{padding-left:1.3em;margin:8px 0 12px}.after li{margin:0 0 12px}.after button{margin-top:8px}button.wide{width:100%;padding:14px;font-size:16px}button:disabled{opacity:.6}
</style></head><body>
<h1>Set up <span id="bn">your box</span></h1>
<div class="mut">Automatic Dew Controller</div>
<p class="mut" style="margin:6px 0 14px">Your phone may say <b>Not secure</b> here. That's normal: the box can't have a web certificate on its own hotspot or your WiFi. Carry on.</p>
<div class="dots" id="dots"><i></i><i></i><i></i><i></i><i></i></div>

<div class="card step" id="s0">
 <h2>1. Box name</h2>
 <p class="mut">It names the box's web address, and its hotspot is ADC- and the name. Use something you'll recognise, such as the scope it's on.</p>
 <label for="name">Box name</label><input id="name" autocomplete="off" autocapitalize="none" spellcheck="false" maxlength="24">
 <p class="mut" id="namenote"></p>
</div>

<div class="card step" id="s1" hidden>
 <h2>2. Home WiFi</h2>
 <div class="warn" id="failed" hidden></div>
 <p class="mut">Pick your WiFi so the box joins it at home. Out in the field, without it, the box runs its own hotspot again.</p>
 <div class="nets" id="nets"><span class="mut">Looking for WiFi…</span></div>
 <p><button type="button" id="rescan">Look again</button> <button type="button" id="other">Other network</button></p>
 <div id="wifibox" hidden>
  <label for="ssid">WiFi name</label><input id="ssid" autocomplete="off" autocapitalize="none" spellcheck="false" maxlength="32">
  <label for="pass">WiFi password</label><input id="pass" type="password" autocomplete="off" maxlength="64">
  <p class="mut" id="passnote"></p>
 </div>
 <p><button type="button" id="nowifi">No home WiFi: hotspot only</button></p>
</div>

<div class="card step" id="s2" hidden>
 <h2>3. Passwords</h2>
 <label for="ap">Hotspot password <span id="apreq">(8 or more characters)</span></label><input id="ap" type="password" autocomplete="new-password" maxlength="64">
 <p class="mut">Replaces <b>adc-setup</b>. You'll need it to join the box's hotspot in the field.</p>
 <label for="ota">Update password <span class="mut">(recommended)</span></label><input id="ota" type="password" autocomplete="new-password" maxlength="64">
 <p class="mut" id="otanote">Lets you update the firmware over WiFi and keeps others on your network from changing the box's WiFi. Leave blank to keep updates over WiFi off.</p>
 <div id="curbox" hidden><label for="cur">Current update password</label><input id="cur" type="password" autocomplete="current-password"></div>
 <label><input type="checkbox" id="show" style="width:auto"> Show passwords</label>
</div>

<div class="card step" id="s3" hidden>
 <h2>4. Dew straps</h2>
 <label>How many straps?</label>
 <div class="seg" id="nch"><button type="button" data-v="1">1</button><button type="button" data-v="2">2</button></div>
 <div id="uses"></div>
 <p class="mut">Each starts from good settings for what it's on. You can fine-tune them later under Settings.</p>
</div>

<div class="card step" id="s4" hidden>
 <h2>5. Check and save</h2>
 <div id="sum"></div>
 <p class="err" id="saveerr"></p>
</div>

<div class="card" id="done" hidden>
 <h2>Saved: one last step</h2>
 <div id="donetext"></div>
</div>

<div class="nav" id="nav"><button type="button" id="back">Back</button><button type="button" class="go" id="next">Next</button></div>
<p class="err" id="err"></p>

<script>
const $=id=>document.getElementById(id);
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
// What each strap is on, as on the build guide: [label, strap name, max %, trickle %]
const USES={obj:['Refractor objective','Objective',100,10],sec:['RC or SCT secondary','Secondary',100,10],pri:['RC or SCT primary','Primary',40,0],
 guide:['Guide scope or finder','Guide scope',100,10],lens:['Camera lens','Lens',100,10]};
let S=null,step=0,ssid='',noWifi=false,nch=2,use=['obj','pri'],KEEP=[null,null];
const cleanName=v=>v.trim().toLowerCase().replace(/[\s_]+/g,'-').replace(/[^a-z0-9-]/g,'').slice(0,24);   // as the build guide

async function load(){
 try{S=await (await fetch('/api/setup')).json();}catch(e){$('err').textContent='The box didn\'t answer: reload the page.';return;}
 const n=S.net,s=S.set;
 $('name').value=s.name;$('bn').textContent=s.name;nameNote();
 ssid=n.ssid||'';$('ssid').value=ssid;
 if(S.failed&&ssid){$('failed').textContent='The box couldn\'t join '+ssid+'. Check the WiFi name and password and try again.';$('failed').hidden=false;}
 if(ssid){$('wifibox').hidden=false;$('passnote').textContent=n.pass?'Leave blank to keep the saved password.':'';}
 $('apreq').textContent=n.apdefault?'(8 or more characters)':'(blank keeps the one you have)';
 $('curbox').hidden=!n.ota;
 if(n.ota)$('otanote').textContent='Blank keeps the one you have.';
 nch=s.nch>=2?2:1;
 use=s.ch.slice(0,2).map((c,i)=>Object.keys(USES).find(k=>USES[k][1]===c.name)||(i?'pri':'obj'));
 while(use.length<2)use.push('pri');
 // a strap whose name isn't one of these was set by hand: offer to keep it
 KEEP=s.ch.slice(0,2).map(c=>Object.keys(USES).some(k=>USES[k][1]===c.name)?null:c.name);
 KEEP.forEach((k,i)=>{if(k)use[i]='keep';});
 drawUses();scan();show();
}
function nameNote(){const c=cleanName($('name').value);$('namenote').innerHTML=c?'Its address will be <b class="addr">http://'+esc(c)+'.local</b>':'';}
$('name').addEventListener('input',nameNote);

function drawUses(){
 setSeg('nch',String(nch));
 let h='';
 for(let i=0;i<nch;i++){
  h+='<label for="u'+i+'">Strap '+(i+1)+' is on</label><select id="u'+i+'">'+
   (KEEP[i]?'<option value="keep"'+(use[i]==='keep'?' selected':'')+'>Keep as it is ('+esc(KEEP[i])+')</option>':'')+
   Object.keys(USES).map(k=>'<option value="'+k+'"'+(use[i]===k?' selected':'')+'>'+USES[k][0]+'</option>').join('')+'</select>';
 }
 $('uses').innerHTML=h;
 for(let i=0;i<nch;i++)$('u'+i).onchange=e=>use[i]=e.target.value;
}
function setSeg(id,v){document.querySelectorAll('#'+id+' button').forEach(b=>b.classList.toggle('on',b.dataset.v===v));}
document.querySelectorAll('#nch button').forEach(b=>b.onclick=()=>{nch=+b.dataset.v;drawUses();});

async function scan(again){
 $('nets').innerHTML='<span class="mut">Looking for WiFi…</span>';
 let r=null;
 for(let t=0;t<20;t++){
  try{r=await (await fetch('/api/scan'+(again&&!t?'?again=1':''))).json();}catch(e){r=null;}
  if(r&&r.nets)break;
  await new Promise(z=>setTimeout(z,1000));
 }
 if(!r||!r.nets){$('nets').innerHTML='<span class="mut">No WiFi found. Use Other network, or Look again.</span>';return;}
 if(!r.nets.length){$('nets').innerHTML='<span class="mut">No WiFi found nearby.</span>';return;}
 $('nets').innerHTML=r.nets.map(x=>'<button type="button" data-s="'+esc(x.s)+'"><span>'+esc(x.s)+(x.o?' (open)':'')+'</span><span class="mut">'+bars(x.r)+'</span></button>').join('');
 $('nets').querySelectorAll('button').forEach(b=>b.onclick=()=>pick(b.dataset.s));
 markNet();
}
const bars=r=>r>-60?'strong':r>-72?'good':r>-82?'weak':'very weak';
function pick(s){noWifi=false;$('ssid').value=s;$('wifibox').hidden=false;
 $('passnote').textContent=S.net.pass&&s===ssid?'Leave blank to keep the saved password.':'';markNet();$('pass').focus();}
function markNet(){$('nets').querySelectorAll('button').forEach(b=>b.classList.toggle('on',!noWifi&&b.dataset.s===$('ssid').value));$('nowifi').classList.toggle('on',noWifi);}
$('ssid').addEventListener('input',markNet);
$('rescan').onclick=()=>scan(true);
$('other').onclick=()=>{noWifi=false;$('wifibox').hidden=false;$('ssid').value='';markNet();$('ssid').focus();};
$('nowifi').onclick=()=>{noWifi=true;$('ssid').value='';$('pass').value='';$('wifibox').hidden=true;markNet();go(1);};
$('show').onchange=e=>['pass','ap','ota','cur'].forEach(id=>$(id).type=e.target.checked?'text':'password');

function check(){
 if(step===0&&!cleanName($('name').value))return 'Give the box a name.';
 if(step===1&&!noWifi&&!$('ssid').value.trim())return 'Pick your WiFi, or choose hotspot only.';
 if(step===1&&!noWifi&&!$('pass').value&&!(S.net.pass&&$('ssid').value.trim()===ssid)&&!openNet($('ssid').value))return 'Enter the WiFi password.';
 if(step===2){const a=$('ap').value;
  if((a||S.net.apdefault)&&(a.length<8))return 'The hotspot password needs 8 or more characters.';
  if(a==='adc-setup')return 'Choose a hotspot password other than adc-setup.';
  if(S.net.ota&&!$('cur').value)return 'Enter the current update password.';}
 return '';
}
function openNet(s){const b=[...$('nets').querySelectorAll('button')].find(x=>x.dataset.s===s);return b&&/\(open\)/.test(b.textContent);}
function go(d){
 if(d>0){const e=check();$('err').textContent=e;if(e)return;}
 $('err').textContent='';
 if(step===4&&d>0){save();return;}
 step=Math.max(0,Math.min(4,step+d));
 if(step===4)summary();
 show();
}
function show(){
 document.querySelectorAll('.step').forEach((el,i)=>el.hidden=i!==step);
 document.querySelectorAll('#dots i').forEach((el,i)=>el.classList.toggle('on',i<=step));
 $('back').style.visibility=step?'visible':'hidden';
 $('next').textContent=step===4?'Save and restart':'Next';
 window.scrollTo(0,0);
}
$('back').onclick=()=>go(-1);$('next').onclick=()=>go(1);

function summary(){
 const nm=cleanName($('name').value),w=$('ssid').value.trim();
 const rows=[['Name',nm],['Home WiFi',noWifi||!w?'none: hotspot only':w],
  ['Hotspot password',$('ap').value?'new one set':'unchanged'],['Update password',$('ota').value?'set':(S.net.ota?'unchanged':'none: updates over WiFi off')]];
 for(let i=0;i<nch;i++)rows.push(['Strap '+(i+1),use[i]==='keep'?'as it is ('+S.set.ch[i].name+')':USES[use[i]][1]+', max '+USES[use[i]][2]+'%']);
 $('sum').innerHTML=rows.map(r=>'<div style="display:flex;justify-content:space-between;gap:12px;padding:5px 0;border-top:1px solid var(--btn)"><span class="mut">'+r[0]+'</span><span style="text-align:right">'+esc(r[1])+'</span></div>').join('')+
  '<p class="mut">The box saves this and restarts.</p>';
}
async function save(){
 const d={name:cleanName($('name').value),ssid:noWifi?'':$('ssid').value.trim(),pass:noWifi?'':$('pass').value,ap:$('ap').value,ota:$('ota').value,cur:$('cur').value,nch:String(nch)};
 for(let i=0;i<nch;i++){const k=use[i];if(k==='keep')continue;const u=USES[k];
  Object.assign(d,{['c'+i+'name']:u[1],['c'+i+'en']:'1',['c'+i+'max']:String(u[2]),['c'+i+'trk']:String(u[3]),['c'+i+'trh']:'50'});}
 $('next').disabled=true;$('saveerr').textContent='';
 let r;
 try{r=await fetch('/api/setup',{method:'POST',body:new URLSearchParams(d)});}catch(e){r=null;}
 $('next').disabled=false;
 if(!r||!r.ok){$('saveerr').textContent=r?await r.text():'The box didn\'t answer: try again.';return;}
 const j=await r.json(),url='http://'+j.name+'.local',hs=esc(j.hotspot||j.name);
 document.querySelectorAll('.step').forEach(el=>el.hidden=true);$('nav').hidden=true;$('dots').hidden=true;
 $('done').hidden=false;$('bn').textContent=j.name;
 $('donetext').innerHTML=(j.ssid?
  '<p>Read these steps, then tap <b>Restart the box</b> at the bottom.</p><ol class="after">'+
  '<li><b>Note the box\'s address:</b><br><b class="addr">'+esc(url)+'</b><br><button type="button" id="copy">Copy the address</button></li>'+
  '<li><b>Tap Restart the box.</b> It joins <b>'+esc(j.ssid)+'</b>, and its own WiFi <b>'+hs+'</b> goes away.</li>'+
  '<li><b>Close this page.</b> On an iPhone tap <b>Done</b> or <b>Cancel</b> at the top; on Android go back.</li>'+
  '<li><b>Your phone goes back to '+esc(j.ssid)+'</b> by itself. If it doesn\'t, choose it in your phone\'s WiFi settings.</li>'+
  '<li><b>In your browser</b> (Safari or Chrome), after about 30 seconds, open the address. Bookmark it or add it to your Home Screen: it\'s the box\'s page from now on.</li></ol>'+
  '<p class="mut">Doesn\'t open? Some Android phones can\'t use .local addresses: find <b>'+esc(j.name)+'</b> in your router\'s list of devices and use its IP address. If the box can\'t join '+esc(j.ssid)+', its WiFi <b>'+hs+'</b> comes back within a minute, with this setup page saying so.</p>'
  :'<p>Read these steps, then tap <b>Restart the box</b> at the bottom.</p><ol class="after">'+
  '<li><b>Tap Restart the box.</b> It restarts with no home WiFi, on its own WiFi <b>'+hs+'</b> with your new password.</li>'+
  '<li><b>Close this page.</b> On an iPhone tap <b>Done</b> or <b>Cancel</b> at the top; on Android go back.</li>'+
  '<li><b>Join '+hs+' again</b> after a few seconds, with your new hotspot password.</li>'+
  '<li><b>In your browser</b> open <b class="addr">http://192.168.4.1</b> and bookmark it: it\'s the box\'s page whenever you\'re on its WiFi.</li></ol>')+
  '<p><button type="button" class="go wide" id="restart">Restart the box</button></p><p class="mut" id="rsttext">It restarts by itself in 3 minutes if you don\'t.</p>';
 $('restart').onclick=async()=>{const b=$('restart');b.disabled=true;b.textContent='Restarting…';
  try{await fetch('/api/restart',{method:'POST'});}catch(e){}
  $('rsttext').textContent='Restarting now. Close this page and carry on with the steps above.';};
 const c=$('copy');if(c)c.onclick=()=>{const t=document.createElement('textarea');t.value=url;document.body.appendChild(t);t.select();
  let ok=false;try{ok=document.execCommand('copy');}catch(e){}t.remove();c.textContent=ok?'Copied':'Copy didn\'t work: write it down';};
}
load();
</script></body></html>)HTML";
