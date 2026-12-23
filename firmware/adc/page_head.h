// The start of both web pages: their look, and the helpers they share. Sent
// before PAGE_HTML or SETUP_HTML (see sendPage in adc.ino).
// Preview both without a box: tools/page_preview.py
#pragma once

static const char PAGE_HEAD[] = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Dew controller</title>
<style>
:root{color-scheme:dark;--bg:#0f1216;--panel:#171b21;--raised:#1d2229;--field:#12161b;--line:#2a3038;--text:#e6e9ee;--text2:#a9b2bf;--muted:#8a94a3;
 --accent:#62c3e6;--on:#04161d;--tint:rgba(98,195,230,.2);--ok:#4fb06d;--warn:#f0a530;--alert:#ef6a62;--font:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif}
:root[data-view=night]{--bg:#000;--panel:#140504;--raised:#220806;--field:#0c0302;--line:#43110c;--text:#ee5545;--text2:#c9402f;--muted:#b63b2e;
 --accent:#d93a2b;--on:#000;--tint:rgba(217,58,43,.25);--ok:#ee5545;--warn:#ee5545;--alert:#ee5545}
*{box-sizing:border-box}[hidden]{display:none!important}
html{-webkit-text-size-adjust:100%}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.45 var(--font);-webkit-tap-highlight-color:transparent}
button,input,select{font:inherit;color:inherit}button{cursor:pointer;background:none;border:0;padding:0}
h1,h2,p{margin:0}svg{display:block}
:focus-visible{outline:2px solid var(--accent);outline-offset:3px}
#app{min-height:100vh;min-height:100dvh;max-width:520px;margin:0 auto;padding:8px max(16px,env(safe-area-inset-right)) max(16px,env(safe-area-inset-bottom)) max(16px,env(safe-area-inset-left));display:flex;flex-direction:column}
.top{display:flex;align-items:center;height:48px;gap:10px;flex:none}
.top h1{font-size:18px;font-weight:650}
.brand{display:flex;align-items:center;gap:9px;font-size:17px;font-weight:700;color:var(--accent);min-width:0}
.brand svg{width:23px;height:23px;flex:none}.brand span{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.ib{width:44px;height:44px;display:grid;place-items:center;color:var(--text2);border-radius:10px;flex:none}.ib svg{width:24px;height:24px}
.ib.set{margin:0 -10px 0 auto}.ib.bk{margin-left:-12px}
.err{color:var(--alert);font-weight:600;margin:10px 4px 0}.err:empty{display:none}
.r select.wide{width:170px}ol{margin:0;padding-left:1.3em}li{margin:0 0 12px;color:var(--text2)}li b{color:var(--text)}.addr{font-size:20px;color:var(--accent);overflow-wrap:anywhere}
.showpw{display:flex;align-items:center;gap:12px;color:var(--text2);margin:0 4px 6px}a{color:var(--accent)}
.lead .fld{margin-top:0}
/* the air: how far it is from dew, drawn on the box's own heating curve */
.air{background:var(--panel);border-radius:14px;padding:14px 16px 13px;flex:none}
.gap{display:flex;align-items:baseline;gap:10px}.gap b{font-size:44px;line-height:1;font-weight:750;letter-spacing:-.03em;font-variant-numeric:tabular-nums}
.gap span{color:var(--text2)}
.curve{margin:12px 0 2px;width:100%;height:auto;overflow:visible}
.curve text{font:600 12px var(--font);fill:var(--muted)}
.trio{display:grid;grid-template-columns:repeat(3,1fr);margin-top:12px;padding-top:11px;border-top:1px solid var(--line)}
.trio small{display:block;font-size:14px;color:var(--muted)}.trio b{font-size:18px;font-weight:650;font-variant-numeric:tabular-nums}
.status{padding:18px 2px 16px}.status h2{font-size:30px;line-height:1.12;font-weight:750;letter-spacing:-.015em;text-wrap:balance}
.status p{margin-top:7px;color:var(--text2);max-width:42ch;text-wrap:pretty}
.good h2{color:var(--ok)}.warn h2{color:var(--warn)}.bad h2{color:var(--alert)}
.rows{background:var(--panel);border-radius:14px;overflow:hidden;flex:none}
.rows+.rows{margin-top:22px}
.cap{font-size:14px;font-weight:650;color:var(--text2);margin:22px 4px 8px}
.r{display:flex;align-items:center;gap:12px;width:100%;min-height:54px;padding:9px 14px;text-align:left}
.r+.r{box-shadow:inset 0 1px 0 var(--line)}.r>div{flex:1;min-width:0}.r b{font-weight:600;display:block}
.r small{display:block;font-size:14px;line-height:1.35;color:var(--muted);margin-top:1px}
.r .v{color:var(--text2);font-size:15px;flex:none}.r .ch{width:18px;height:18px;color:var(--muted);flex:none}
.r input[type=text],.r input[type=password],.r input[type=number],.r select{background:var(--field);border:1px solid var(--line);border-radius:8px;min-height:42px;padding:0 10px;width:150px}
.r .n{display:flex;align-items:center;gap:7px;color:var(--text2);flex:none}.r .n input{width:76px}.n i{font-style:normal;width:20px}
.strap{min-height:72px}.strap .pw{font-size:22px;font-weight:700;font-variant-numeric:tabular-nums;flex:none}
.heat{height:6px;border-radius:3px;background:var(--raised);margin-top:8px;overflow:hidden}.heat i{display:block;height:100%;border-radius:3px;background:var(--accent);transition:width .5s}
.act{margin-top:auto;padding-top:18px;display:grid;gap:10px}.two{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.b{min-height:50px;border-radius:12px;font-size:17px;font-weight:650;padding:0 14px;width:100%;border:1px solid var(--line);background:var(--panel)}
.b.main{min-height:58px;font-size:18px;background:var(--accent);border-color:var(--accent);color:var(--on)}
.b.stop{border:2px solid var(--alert);background:none;color:var(--alert)}.b.quiet{border-color:transparent;background:none;color:var(--text2)}
.b:disabled{opacity:.42}
.mini{min-height:42px;padding:0 14px;border-radius:9px;border:1px solid var(--line);font-size:15px;font-weight:600;flex:none}
.sw{appearance:none;width:50px;height:30px;border-radius:15px;background:var(--line);position:relative;flex:none;margin:0;cursor:pointer}
.sw::after{content:"";position:absolute;left:3px;top:3px;width:24px;height:24px;border-radius:50%;background:#fff;transition:transform .15s}
.sw:checked{background:var(--ok)}.sw:checked::after{transform:translateX(20px)}:root[data-view=night] .sw::after{background:#000}
.seg{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;background:var(--panel);border-radius:12px;padding:3px}
.seg button{min-height:48px;border-radius:9px;font-size:16px;font-weight:600;color:var(--text2)}
.seg button[aria-pressed=true]{background:var(--accent);color:var(--on)}
.big{text-align:center;padding:26px 0 20px}.big b{font-size:72px;line-height:1;font-weight:750;letter-spacing:-.04em;font-variant-numeric:tabular-nums}.big p{color:var(--text2);margin-top:8px}
.note{font-size:14px;color:var(--muted);margin:10px 4px 0;text-wrap:pretty}
.steps{display:grid;grid-auto-flow:column;grid-auto-columns:1fr;gap:6px;margin:6px 0 26px}.steps i{height:4px;border-radius:2px;background:var(--raised)}.steps i.on{background:var(--accent)}
.lead h2{font-size:28px;line-height:1.15;font-weight:750;letter-spacing:-.015em;text-wrap:balance}.lead p{margin:9px 0 22px;color:var(--text2);max-width:42ch;text-wrap:pretty}
.fld{display:block;font-weight:600;margin-bottom:18px}.fld small{display:block;font-weight:400;font-size:14px;color:var(--muted);margin-top:6px}
.fld input,.fld select{display:block;width:100%;margin-top:8px;min-height:52px;border-radius:12px;border:1px solid var(--line);background:var(--field);padding:0 14px;font-size:17px}
.toast{position:fixed;left:50%;bottom:92px;transform:translateX(-50%);background:var(--raised);border:1px solid var(--line);border-radius:12px;padding:11px 18px;font-weight:600;white-space:nowrap}
@media(max-height:720px){.status{padding:14px 2px 12px}.status h2{font-size:27px}}
@media(min-width:900px){#app.home{max-width:1000px}.home .cols{display:grid;grid-template-columns:1.1fr 1fr;gap:0 36px;margin-top:8px;flex:none}.home .status{padding-top:4px}.home .act{margin-top:0}}
@media(prefers-reduced-motion:reduce){*{transition:none!important}}
</style></head><body>
<div id="app"></div><div class="toast" id="toast" role="status" hidden></div>
<script>
const $=q=>document.querySelector(q),app=$('#app'),R=document.documentElement;
const esc=s=>String(s==null?'':s).replace(/[&<>"']/g,c=>'&#'+c.charCodeAt(0)+';');
const ic=(d,c='',w=2)=>`<svg class="${c}" viewBox="0 0 24 24" aria-hidden="true"><path d="${d}" fill="none" stroke="currentColor" stroke-width="${w}" stroke-linecap="round" stroke-linejoin="round"/></svg>`;
const DROP='<svg viewBox="0 0 32 32" aria-hidden="true"><circle cx="16" cy="16" r="12.5" fill="none" stroke="currentColor" stroke-width="2.6"/><path d="M16 8c3 4.2 5 7 5 9.6a5 5 0 0 1-10 0C11 15 13 12.2 16 8z" fill="currentColor"/></svg>';
const GEAR=ic('M4 7h9M17 7h3M4 17h3M11 17h9M15 4.8a2.2 2.2 0 1 0 0 4.4 2.2 2.2 0 0 0 0-4.4zM9 14.8a2.2 2.2 0 1 0 0 4.4 2.2 2.2 0 0 0 0-4.4z'),BACK=ic('M15 5l-7 7 7 7','',2.2),CH=ic('M9 5l7 7-7 7','ch');
const btn=(c,t,a='')=>`<button type="button" class="b ${c}" ${a}>${t}</button>`,wait=ms=>new Promise(z=>setTimeout(z,ms));
const cleanName=v=>v.trim().toLowerCase().replace(/[\s_]+/g,'-').replace(/[^a-z0-9-]/g,'').slice(0,24);   // as the build guide
async function ask(url,data,ms=6000){   // the box answers one request at a time
 const a=new AbortController(),t=setTimeout(()=>a.abort(),ms);
 try{return await fetch(url,{signal:a.signal,...(data?{method:'POST',body:new URLSearchParams(data)}:{})});}finally{clearTimeout(t);}
}
const get=async u=>{const r=await ask(u);if(!r.ok)throw 0;return r.json();};
async function send(url,data){   // '' when saved, else what went wrong
 try{const r=await ask(url,data);return r.ok?'':(await r.text())||'That didn’t save. Try again.';}catch(e){return 'The box didn’t answer. Try again.';}
}
let NETS=[],scanNo=0,tt;
function toast(t){const e=$('#toast');e.textContent=t;e.hidden=false;clearTimeout(tt);tt=setTimeout(()=>e.hidden=true,2000);}
const signal=r=>r>-60?'Strong':r>-72?'Good':r>-82?'Weak':'Very weak';
async function scan(again){   // fills #nets with a row for each network
 const me=++scanNo,put=h=>{const e=$('#nets');if(e&&me===scanNo)e.innerHTML=h;},say=t=>put(`<div class="r"><div><small>${t}</small></div></div>`);
 say('Looking for WiFi…');let r=null;
 for(let i=0;i<20&&me===scanNo&&$('#nets');i++){
  try{r=await get('/api/scan'+(again&&!i?'?again=1':''));}catch(e){r=null;}
  if(r&&r.nets)break;await wait(1000);
 }
 if(me!==scanNo)return;
 NETS=r&&r.nets||[];
 if(!NETS.length)return say('No WiFi found. Look again, or type its name.');
 put(NETS.map((n,i)=>`<button type="button" class="r" data-net="${i}"><div><b>${esc(n.s)}</b>${n.o?'<small>No password</small>':''}</div><span class="v">${signal(n.r)}</span>${CH}</button>`).join(''));
}
app.addEventListener('input',()=>{const e=$('.err');if(e)e.textContent='';});
const isOpen=s=>NETS.some(n=>n.s===s&&n.o);
)HTML";
