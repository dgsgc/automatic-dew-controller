// The first-time setup page, served at "/" after PAGE_HEAD until setup is done.
// On a new box's hotspot it opens by itself on a phone (captive portal, see
// startAp). Talks to /api/setup and /api/scan; the strap choices match the build
// guide's. Preview without a box: tools/page_preview.py --setup
#pragma once

static const char SETUP_HTML[] = R"HTML(
// What each strap is on, as on the build guide: [label, strap name, max %, trickle %]
const USES={obj:['Refractor objective','Objective',100,10],sec:['RC or SCT secondary','Secondary',100,10],pri:['RC or SCT primary','Primary',40,0],
 guide:['Guide scope or finder','Guide scope',100,10],lens:['Camera lens','Lens',100,10]};
let S=null,step='name',J=null,V={name:'',ssid:'',pass:'',ap:'',ota:'',cur:'',use:['obj','pri']},KEEP=[null,null],noWifi=false,other=false;
const ORDER={name:1,wifi:2,join:2,pass:3,straps:4,done:5};
// Already on a home WiFi (set over USB when it was installed): don't ask for it again
const onWifi=()=>S.wifi==='STA'&&S.net.on&&S.net.on===S.net.ssid&&V.ssid===S.net.on&&!noWifi;
const page=(h,p,mid,a,b)=>(b?`<div class="top"><button type="button" class="ib bk" data-to="${b}" aria-label="Back">${BACK}</button></div>`:`<div class="top"><div class="brand">${DROP}<span>Dew controller</span></div></div>`)
 +`<div class="steps" role="img" aria-label="Step ${ORDER[step]} of 5">${[1,2,3,4,5].map(i=>`<i class="${i<=ORDER[step]?'on':''}"></i>`).join('')}</div><form style="display:contents"><div class="lead"><h2>${h}</h2><p>${p}</p></div>${mid}<p class="err" role="alert"></p><div class="act">${a}</div></form>`;
const next=t=>`<button class="b main">${t||'Next'}</button>`;
const field=(l,n,note,x='')=>`<label class="fld">${l}<input name="${n}" value="${esc(V[n])}" autocapitalize="none" spellcheck="false" ${x}>${note?`<small>${note}</small>`:''}</label>`;
const PW='type="password" autocomplete="new-password" maxlength="64"',showpw='<label class="showpw"><input type="checkbox" class="sw" data-show> Show what I type</label>';
const saved=()=>S.net.pass&&V.ssid===S.net.ssid;
const addr=n=>'http://'+n+'.local';
const nameNote=()=>{const c=cleanName(V.name);return c?'You’ll open it at '+esc(c)+'.local':'Letters, numbers and dashes';};
const P={
 name:()=>page('Name your box','Pick something that tells you which scope it’s on.',`<label class="fld">Box name<input name="name" value="${esc(V.name)}" autocomplete="off" autocapitalize="none" spellcheck="false" maxlength="24"><small id="nn">${nameNote()}</small></label><p class="note">Your phone may say “Not secure” here. That’s normal for a box on your own WiFi, so carry on.</p>`,next()+(onWifi()?`<p class="note">It’s on <b>${esc(V.ssid)}</b>.</p>${btn('quiet','Use another WiFi','data-to="wifi"')}`:'')),
 wifi:()=>page('Which WiFi should it join?',S.failed&&S.net.ssid?`The box couldn’t join ${esc(S.net.ssid)}. Choose it again and check the password.`:'Your home WiFi, if it reaches the scope. In the field the box runs its own.','<div class="rows" id="nets"></div>',
  `<div class="two">${btn('','Look again','data-scan')}${btn('','Type its name','data-other')}</div>${btn('quiet','No WiFi: use the box’s own','data-none')}`,'name'),
 join:()=>page(other?'Your WiFi':esc(V.ssid),isOpen(V.ssid)&&!other?'This network has no password.':'Type its password. It stays on the box.',(other?field('WiFi name','ssid','','autocomplete="off" maxlength="32"'):'')
  +(isOpen(V.ssid)&&!other?'':field('Password','pass',saved()?'Leave empty to keep the saved one.':'',PW)+showpw),next(),'wifi'),
 pass:()=>page('Choose two passwords','They keep other people out of your box.',field('For the box’s own WiFi','ap',(S.net.apdefault?'At least 8 characters.':'Leave empty to keep the one you have.')+' Your phone uses it in the field.',PW)
  +field('For updates over WiFi','ota',S.net.ota?'Leave empty to keep the one you have.':'A good idea: it also protects the box’s WiFi settings. Leave empty to keep these updates off.',PW)
  +(S.net.ota?field('The update password you have now','cur','Needed to save.',PW):'')+showpw,next(),onWifi()?'name':'wifi'),
 straps:()=>page('What are the straps on?','This sets a good amount of heat for each. You can change it later.',[0,1].map(i=>`<label class="fld">Strap ${i+1}<select data-use="${i}">${(KEEP[i]?[['keep','Keep as it is ('+KEEP[i]+')']]:[]).concat(Object.keys(USES).map(k=>[k,USES[k][0]]),i?[['none','No second strap']]:[]).map(([k,t])=>`<option value="${k}" ${V.use[i]===k?'selected':''}>${esc(t)}</option>`).join('')}</select></label>`).join(''),next('Save'),'pass'),
 done:()=>{const n=esc(J.name),hs=esc(J.hotspot||J.name),w=esc(J.ssid);return page('Ready to go',w?'Saved. Note the box’s address, then restart it.':'Saved. The box will use its own WiFi.',
  (w?`<div class="rows"><div class="r"><div><b class="addr">${n}.local</b></div><button type="button" class="mini" data-copy>Copy</button></div></div>`:'')+`<ol style="margin-top:20px">`+(w?
  (onWifi()?`<li>Tap <b>Restart the box</b>, then close this page. Your phone stays on <b>${w}</b>.</li>`:`<li>Tap <b>Restart the box</b>. It joins <b>${w}</b>, and its own WiFi goes away.</li><li>Close this page and put your phone back on <b>${w}</b>.</li>`)+`<li>After about 30 seconds, open <b>${n}.local</b> in your browser and bookmark it.</li>`
  :`<li>Tap <b>Restart the box</b>, then close this page.</li><li>Join the WiFi called <b>${hs}</b> again, with your new password.</li><li>Open <b>http://192.168.4.1</b> in your browser and bookmark it.</li>`)+'</ol>'
  +(w?`<p class="note">Doesn’t open? Some Android phones can’t use .local addresses: find ${n} in your router’s list of devices and open its IP address. If the box can’t join, its own WiFi (${hs}) comes back within a minute so you can try again.</p>`:'')+'<p class="note" id="rst">It restarts by itself in 3 minutes if you don’t.</p>',next('Restart the box'));}
};
function show(s){step=s;app.innerHTML=P[s]();scrollTo(0,0);if(s==='wifi')scan();}
function check(){   // what's missing on this step, or ''
 if(step==='name'&&!cleanName(V.name))return 'Give the box a name.';
 if(step==='join'){if(!V.ssid.trim())return 'Type its name.';if(!V.pass&&!saved()&&!isOpen(V.ssid.trim()))return 'Type its password.';}
 if(step==='pass'){
  if((V.ap||S.net.apdefault)&&V.ap.length<8)return 'The box’s own WiFi needs a password of 8 or more characters.';
  if(V.ap==='adc-setup')return 'Choose a password other than adc-setup.';
  if(S.net.ota&&!V.cur)return 'Type the update password you have now.';}
 return '';
}
async function save(){
 const w=!noWifi,nch=V.use[1]==='none'?1:2,d={name:cleanName(V.name),ssid:w?V.ssid.trim():'',pass:w?V.pass:'',ap:V.ap,ota:V.ota,cur:V.cur,nch};
 for(let i=0;i<nch;i++){const u=USES[V.use[i]];if(!u)continue;   // kept as it is
  Object.assign(d,{['c'+i+'name']:u[1],['c'+i+'en']:1,['c'+i+'max']:u[2],['c'+i+'trk']:u[3],['c'+i+'trh']:50});}
 try{const r=await ask('/api/setup',d);if(!r.ok)return await r.text();J=await r.json();return '';}catch(e){return 'The box didn’t answer. Try again.';}
}
app.addEventListener('submit',async e=>{
 e.preventDefault();const b=app.querySelector('.b.main'),err=app.querySelector('.err'),bad=check();
 err.textContent=bad;if(bad||!b)return;
 if(step==='name')show(onWifi()?'pass':'wifi');
 else if(step==='join'){noWifi=false;V.ssid=V.ssid.trim();show('pass');}
 else if(step==='pass')show('straps');
 else if(step==='straps'){b.disabled=true;const r=await save();b.disabled=false;if(r)err.textContent=r;else show('done');}
 else if(step==='done'){b.disabled=true;b.textContent='Restarting…';try{await ask('/api/restart',{x:1});}catch(x){}$('#rst').textContent='Restarting now. Close this page and carry on with the steps above.';}
});
app.addEventListener('input',e=>{const t=e.target;if(t.name in V)V[t.name]=t.value;if(t.name==='name')$('#nn').innerHTML=nameNote();});
app.addEventListener('change',e=>{const t=e.target,d=t.dataset;if(d.use)V.use[+d.use]=t.value;
 if('show' in d)app.querySelectorAll('input[name=pass],input[name=ap],input[name=ota],input[name=cur]').forEach(i=>i.type=t.checked?'text':'password');});
app.addEventListener('click',e=>{const b=e.target.closest('button');if(!b)return;const d=b.dataset;
 if(d.to)show(d.to);
 else if(d.net){const s=NETS[+d.net].s;if(s!==V.ssid)V.pass='';V.ssid=s;other=false;show('join');}
 else if('scan' in d)scan(true);
 else if('other' in d){other=true;V.ssid='';V.pass='';show('join');}
 else if('none' in d){noWifi=true;V.ssid=V.pass='';show('pass');}
 else if('copy' in d){const t=document.createElement('textarea');t.value=addr(J.name);document.body.appendChild(t);t.select();let ok=false;try{ok=document.execCommand('copy');}catch(x){}t.remove();b.textContent=ok?'Copied':'Write it down';}
});
(async()=>{
 app.innerHTML=`<div class="lead" style="padding-top:60px"><h2>Connecting</h2><p>Asking the box for its settings.</p></div>`;
 for(;;){try{S=await get('/api/setup');break;}catch(e){await wait(2000);}}
 V.name=S.set.name;V.ssid=S.net.ssid||'';
 const known=c=>Object.keys(USES).find(k=>USES[k][1]===c.name);
 S.set.ch.slice(0,2).forEach((c,i)=>{const k=known(c);if(k)V.use[i]=k;else{KEEP[i]=c.name;V.use[i]='keep';}});   // a name set by hand: offer to keep it
 if(S.set.nch<2)V.use[1]='none';
 show(S.failed?'wifi':'name');
})();
</script></body></html>)HTML";
