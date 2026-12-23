// The phone page, served at "/" once the box is set up, after PAGE_HEAD.
// Everyday screen, one screen per strap, and Settings with screens under it;
// the screen is in the address hash, so Back works. Polls /api/status.
// Preview without a box: tools/page_preview.py
#pragma once

static const char PAGE_HTML[] = R"HTML(
let S=null,C=null,N=null,cur='home',miss=0,down=false,PK={w:1,s:''},changed='';   // status, settings, network
const f1=v=>v==null?'–':v.toFixed(1)+'°';
const used=()=>S?S.ch.map((c,i)=>({...c,i})).filter(c=>c.en):[];
const gone=()=>miss>1||(!S&&miss>0);

// ---- Everyday screen ----
function how(c){   // what a strap is doing, in a few words
 if(!c.en)return 'Not in use';
 if(c.hot)return 'Too hot: off until it cools';
 if(c.mode==='Waiting')return 'Waiting for the sensor';
 const lim=c.max<100&&c.duty>=c.max;
 if(c.ovr>=0)return !c.ovr?'Turned off by you':c.ovr>c.max?'Set by you, limited to '+c.max+'%':'Set by you';
 if(c.mode==='Fallback')return 'Fixed heat, no sensor';
 if(!c.duty)return 'Not needed';
 return 'Automatic'+(lim?', at its '+c.max+'% limit':c.mode==='Trickle'?', gentle warmth':c.prb&&c.st==null?', strap probe not reading':'');
}
function say(){   // [colour, headline, why]
 if(gone())return ['bad','Can’t reach the box','The box carries on by itself. Check your phone is on the same WiFi, or on the box’s own.'];
 if(!S)return ['','Connecting','Asking the box for its readings.'];
 const a=used(),m=a.filter(c=>c.ovr>=0),g=S.spread,un=' until you go back to automatic or the box restarts.';
 const hot=a.filter(c=>c.hot);
 if(hot.length)return ['bad',hot[0].name+' too hot','The box turned it off to protect it. Check the strap and its probe.'];
 if(!a.length)return ['warn','No straps in use','Turn one on under Settings.'];
 if(S.state==='WAIT')return ['','Starting up','Waiting for the first reading. The straps stay off until then.'];
 if(S.state==='FALLBACK')return ['bad',S.link?'No readings':'Sensor not working',(m.length?'Automatic straps are on fixed heat.':'The straps are on fixed heat, so your optics stay clear.')+(S.link?' The main box can’t be heard.':' Check the sensor’s wires.')];
 if(m.length===a.length&&m.every(c=>!c.ovr))return ['warn','Straps off','You turned '+(a.length>1?'them':'it')+' off. '+(a.length>1?'They stay':'It stays')+' off'+un];
 if(m.length===a.length&&m.every(c=>c.ovr===100))return ['','Full heat','You turned the heat up. It stays on'+un];
 if(m.length)return ['','Set by you',m.map(c=>c.name).join(' and ')+(m.length>1?' are':' is')+' on manual'+un];
 if(S.state==='DRYING')return ['warn','Drying the sensor','It got soaked, so it’s warming itself dry. The straps keep their heat.'];
 if(S.state==='HOLD')return ['warn','Missed a reading','Using the last one for now. If this stays, check the sensor’s wires.'];
 const w=a.filter(c=>c.duty>0);
 if(!w.length)return ['good','Nice and dry','The air is well above the dew point, so the straps are resting.'];
 if(w.every(c=>c.mode==='Trickle'))return ['good','All clear','No dew near. A little warmth keeps the optics ready.'];
 return ['good','Keeping dew off',g!=null&&C&&w.some(c=>C.ch[c.i]&&g<=C.ch[c.i].full)?'Dew is very close, so the straps are as warm as you allow.':'The air is getting damp, so the straps are warming.'];
}
function air(){   // how far the air is from dew, on the first strap's heating line
 if(!S||S.t==null||S.spread==null)return `<div class="air"><div class="gap"><b>–</b><span>${S&&S.state==='FALLBACK'?'no reading from the sensor':'no reading yet'}</span></div></div>`;
 const g=S.spread,u=used().find(c=>!c.prb&&C&&C.ch[c.i]);let svg='';
 if(u){const c=C.ch[u.i],top=Math.max(10,c.off+3),x=v=>Math.max(0,Math.min(1,v/top))*311,X=x(g),y=58-48*Math.max(0,Math.min(1,(c.off-g)/(c.off-c.full)));
  const near=c.off-c.full<top*.1;
  svg=`<svg class="curve" viewBox="0 0 311 82" role="img" aria-label="Heat rises as the air nears its dew point: off at ${c.off} degrees above it, full at ${c.full}">
  <path d="M0 58V10H${x(c.full)}L${x(c.off)} 58Z" fill="var(--tint)"/><path d="M0 10H${x(c.full)}L${x(c.off)} 58H311" fill="none" stroke="var(--accent)" stroke-width="2" stroke-linejoin="round"/>
  <path d="M${X} 2V58" stroke="var(--text)" stroke-width="2"/><circle cx="${X}" cy="${y}" r="6" fill="var(--text)" stroke="var(--panel)" stroke-width="3"/>
  <text x="0" y="77">Dew</text>${x(c.full)<42||near?'':`<text x="${x(c.full)}" y="77" text-anchor="middle">${c.full}°</text>`}<text x="${x(c.off)}" y="77" text-anchor="middle">${x(c.off)<42?'':c.off+'°'}</text><text x="311" y="77" text-anchor="end">Dry</text></svg>`;}
 return `<div class="air"${gone()?' style="opacity:.45"':''}><div class="gap"><b>${f1(Math.abs(g))}</b><span>${g<0?'below':'above'} the dew point</span></div>${svg}
 <div class="trio"><div><small>Air</small><b>${f1(S.t)}</b></div><div><small>Dew point</small><b>${f1(S.dp)}</b></div><div><small>Humidity</small><b>${S.rh==null?'–':Math.round(S.rh)+'%'}</b></div></div></div>`;
}
const ago=s=>s==null?'never':s<90?s+' s ago':Math.round(s/60)+' min ago';
function others(){   // boxes sharing their readings: only when this one has a role
 let r=[];
 if(S&&S.link){const l=S.link;r=[act(l.using?'Using '+esc(l.master)+'’s readings':'Using its own sensor',l.using||l.up?'Heard '+ago(l.age):l.searching?'Looking for the main box':'Main box last heard '+ago(l.age))];}
 else if(S&&S.remotes)r=S.remotes.length?S.remotes.map(b=>act(esc(b.name)+(b.up?'':': offline'),b.ch.map(c=>c.en?c.duty+'%':'off').join(', ')+' · heard '+ago(b.age))):[act('No other boxes heard yet','')];
 return r.length?grp('Other boxes',r):'';
}
function bits(){   // the parts of the everyday and strap screens that follow the readings
 if(cur==='home'){
  const [k,h,p]=say(),a=used(),off=gone(),m=a.some(c=>c.ovr>=0),off2=off||!S||S.state==='WAIT';
  return {top:`<div class="brand">${DROP}<span>${esc(S?S.name:'Dew controller')}</span></div><button type="button" class="ib set" data-go="options" aria-label="Settings">${GEAR}</button>`,
   air:air(),say:`<div class="status ${k}"><h2>${esc(h)}</h2><p>${esc(p)}</p></div>`,
   list:(a.length?`<div class="rows">${a.map(c=>`<button type="button" class="r strap" data-go="strap${c.i}" ${off2?'disabled style="opacity:.45"':''}><div><b>${esc(c.name)}</b><small>${how(c)}</small><div class="heat"><i style="width:${c.duty}%"></i></div></div><span class="pw">${Math.round(c.duty)}%</span>${CH}</button>`).join('')}</div>`:'')
    +(N&&N.apdefault&&!off?`<div class="rows">${go('Choose a WiFi password','The box’s own WiFi still has the one it came with','wifi')}</div>`:'')+others(),
   act:off?btn('main','Try again','data-do="retry"'):off2||!a.length?'':m?btn('main','Back to automatic','data-all="-1"'):`<div class="two">${btn('','Full heat now','data-all="100"')}${btn('',a.length>1?'Straps off':'Strap off','data-all="0"')}</div>`};
 }
 const i=+cur[5],c=S&&S.ch[i];if(!c)return {};
 return {big:`<b>${Math.round(c.duty)}%</b><p>${gone()?'Can’t reach the box':how(c)}</p>`+(c.prb&&c.st!=null?`<p>Strap ${f1(c.st)}${S.dp==null?'':', '+f1(Math.abs(c.st-S.dp))+(c.st<S.dp?' below':' above')+' the dew point'}</p>`:''),
  seg:[['Auto',-1],['Off',0],['25%',25],['50%',50],['Full',100]].map(([t,o])=>`<button type="button" data-ch="${i}" data-o="${o}" aria-pressed="${c.ovr===o}">${t}</button>`).join(''),
  note:c.ovr<0?'Automatic: the heat follows the air. Anything else stays until you pick Auto or the box restarts.':'Stays like this until you pick Auto or the box restarts.'};
}
const live=()=>cur==='home'||/^strap\d$/.test(cur);
function tick(){   // only touches what changed, and never under a finger
 if(!live()||down)return;
 const b=bits();for(const k in b){const e=$('#'+k);if(e&&e._h!==b[k]){e._h=b[k];e.innerHTML=b[k];}}
}

// ---- Rows for the settings screens ----
const back=(t,to)=>`<div class="top"><button type="button" class="ib bk" data-go="${to}" aria-label="Back">${BACK}</button><h1>${esc(t)}</h1></div>`;
const go=(b,s,to,v='')=>`<button type="button" class="r" data-go="${to}"><div><b>${b}</b>${s?`<small>${s}</small>`:''}</div>${v?`<span class="v">${v}</span>`:''}${CH}</button>`;
const lab=(b,s,x)=>`<label class="r"><div><b>${b}</b>${s?`<small>${s}</small>`:''}</div>${x}</label>`;
const sw=(b,s,n,on)=>lab(b,s,`<input type="checkbox" class="sw" name="${n}" ${on?'checked':''}>`);
const num=(b,s,n,v,u,step,lo,hi)=>lab(b,s,`<span class="n"><input type="number" name="${n}" value="${v}" step="${step}" min="${lo}" max="${hi}" required><i>${u}</i></span>`);
const txt=(b,s,n,v,x='')=>lab(b,s,`<input type="text" name="${n}" value="${esc(v)}" autocomplete="off" autocapitalize="none" spellcheck="false" ${x}>`);
const pw=(b,s,n,p='')=>lab(b,s,`<input type="password" name="${n}" placeholder="${p}" autocomplete="new-password" maxlength="64">`);
const act=(b,s,t,x='')=>`<div class="r"><div><b>${b}</b>${s?`<small>${s}</small>`:''}</div>${t?`<button type="button" class="mini" ${x}>${t}</button>`:''}</div>`;
const grp=(c,a)=>(c?`<h2 class="cap">${c}</h2>`:'')+`<div class="rows">${a.filter(Boolean).join('')}</div>`;
const form=(k,h,t='Save')=>`<form data-f="${k}" style="display:contents">${h}<p class="err" role="alert"></p><div class="act"><button class="b main">${t}</button></div></form>`;
const curpw=()=>N.ota?pw('Update password','The one you have now, needed to save','cur'):'';
const share=()=>C.role!=='standalone';   // sharing readings between boxes: hidden unless this box has a role
const nm=i=>esc(C.ch[i].name);

const T={
 home:()=>`<div class="top" id="top"></div><div class="cols"><div id="air"></div><div><div id="say" aria-live="polite"></div><div id="list"></div></div></div><div class="act" id="act"></div>`,
 options:()=>back('Settings','home')
  +(changed||C.nch!==C.nchnow?grp('',[go('Restart to finish','Your changes start after a restart','restart')]):'')
  +grp('',[lab('Night view','Red, to protect your night vision',`<input type="checkbox" class="sw" data-night ${R.dataset.view==='night'?'checked':''}>`)])
  +grp('Straps',[...C.ch.map((c,i)=>go(nm(i),'','sets'+i,c.en?'Up to '+c.max+'%':'Not in use')),
   C.maxch>1?lab('Straps on this box','',`<select data-nch>${[1,2,3].filter(n=>n<=Math.max(2,C.nch)&&n<=C.maxch).map(n=>`<option ${n===C.nch?'selected':''}>${n}</option>`).join('')}</select>`):''])
  +grp('This box',[go('WiFi','','wifi',N.on?esc(N.on):N.ssid||N.ssid2?'Its own, for now':'Its own'),go('Sensor','','sensor',!S?'':S.state==='FALLBACK'?'Not working':S.state==='WAIT'?'Starting':'Working'),
   go('Name and updates','','box',N.ota?'':'Updates off'),go('Advanced','Strap probes, details and restart','adv')])
  +grp('Help',[go('Set up again','After moving it to another scope or WiFi','again')]),
 wifi:()=>back('WiFi','options')
  +grp('Home',[act(N.ssid?esc(N.ssid):'Not set',N.ssid?(N.on===N.ssid?'Joined. Signal: '+(S?signal(S.rssi).toLowerCase():'–'):'Not joined now'):'The box is on its own WiFi',N.ssid?'Change':'Choose','data-go="pick1"')])
  +grp('Second network',[act(N.ssid2?esc(N.ssid2):'Not set',N.ssid2&&N.on===N.ssid2?'Joined now':'Such as a garden or observatory. The box joins the stronger one.',N.ssid2?'Change':'Choose','data-go="pick2"')])
  +form('ap',grp('The box’s own WiFi',[act(esc(C.hotspot),'Starts by itself when neither is in range, such as in the field'),pw('New password','At least 8 characters','ap',N.apdefault?'adc-setup':'saved'),curpw()])),
 pick:w=>back(w===1?'Home WiFi':'Second network','wifi')+grp('Choose a network',['<div id="nets"></div>'])
  +`<div class="act">${btn('','Look again','data-do="scan"')}${btn('','Type its name','data-do="other"')}${(w===1?N.ssid:N.ssid2)?btn('quiet','Forget '+esc(w===1?N.ssid:N.ssid2),'data-go="forget"'):''}</div>`,
 join:()=>back(PK.s||'Other network','pick'+PK.w)+form('join',grp('',[PK.s?'':txt('Name','','ssid','','maxlength="32" required'),isOpen(PK.s)?act('No password needed',''):pw('Password','','pass',PK.s&&PK.s===(PK.w===1?N.ssid:N.ssid2)?'saved':''),curpw()])),
 forget:()=>{const s=PK.w===1?N.ssid:N.ssid2;return back('Forget network','pick'+PK.w)+`<div class="lead"><h2>Forget ${esc(s)}?</h2><p>The box won’t join it again${(PK.w===1?N.ssid2:N.ssid)?'.':'. It will run its own WiFi instead.'}</p></div>`+form('forget',N.ota?grp('',[curpw()]):'','Forget it');},
 sensor:()=>back('Sensor','options')+form('set',grp('Readings',[act(esc(S&&S.sensor&&S.state!=='FALLBACK'?S.sensor:'No sensor found'),S&&S.t!=null?`Air ${f1(S.t)}, humidity ${Math.round(S.rh)}%`:'No reading'),num('Air temperature correction','Minus if it reads warm. Compare with a thermometer in the shade.','toff',C.toff,'°C',.1,-10,10)])
  +grp('If the sensor fails',[num('Fixed heat','Keeps the optics clear until you can fix it','fallback',C.fallback,'%',5,0,100)])),
 box:()=>back('Name and updates','options')+form('box',grp('',[txt('Box name','Its address is this name and .local','name',C.name,'maxlength="24" required')])
  +grp('Updates over WiFi',[N.ota?pw('Update password','The one you have now, only needed to change it','cur'):'',pw(N.ota?'New update password':'Update password',N.ota?'':'Updates over WiFi are off until you set one. It also protects the WiFi settings.','ota',N.ota?'saved':'not set'),
   share()?pw('Link key','The same on every box that shares readings','link',N.link?'saved':'update password'):''])),
 adv:()=>back('Advanced','options')
  +(C.ch.some(c=>c.pin!==false)?grp('Strap probes',C.ch.map((c,i)=>c.pin===false?'':go(nm(i)+' probe','','probe'+i,c.prb?'Fitted':'None'))):'')
  +(share()?form('role',grp('Sharing readings',[lab('This box','',`<select name="role" class="wide">${[['standalone','On its own'],['master','Main box'],['remote','Uses another’s']].map(([v,t])=>`<option value="${v}" ${C.role===v?'selected':''}>${t}</option>`).join('')}</select>`),txt('Main box’s name','For a box that uses another’s','master',C.master,'placeholder="any"')])):'')
  +(S?grp('Details',[['Firmware',S.fw],['Address',C.name+'.local'],['IP address',S.ip],S.wifi==='AP'?0:['Signal',S.rssi+' dBm'],S.p==null?0:['Pressure',S.p.toFixed(0)+' hPa'],S.vin==null?0:['Supply',S.vin.toFixed(1)+' V'],['Running for',Math.floor(S.uptime/3600)+' h '+Math.floor(S.uptime%3600/60)+' min']].filter(Boolean).map(([a,b])=>`<div class="r"><div><b>${a}</b></div><span class="v">${esc(b)}</span></div>`)):'')
  +grp('',[go('Restart the box','Straps go off for a few seconds','restart')]),
 restart:()=>back('Restart','options')+`<div class="lead"><h2>${changed||C.nch!==C.nchnow?'Saved. Restart to use it?':'Restart the box?'}</h2><p>The straps go off for a few seconds, then carry on by themselves. ${changed==='wifi'?'Your phone needs to be on the same WiFi to open this page again.':''}</p></div><p class="err" role="alert"></p><div class="act">${btn('main','Restart the box','data-do="restart"')}${btn('quiet','Later','data-go="options"')}</div>`,
 again:()=>back('Set up again','options')+`<div class="lead"><h2>Go through set-up again?</h2><p>It asks for the name, WiFi, passwords and straps. Your settings stay as they are until you save it.</p></div>`+form('again',N.ota?grp('',[pw('Update password','The one you have now','cur')]):'','Start set-up')
};
const strap=i=>back(C.ch[i].name,'home')+`<div class="big" id="big" aria-live="polite"></div><div class="seg" id="seg" role="group" aria-label="Heat"></div><p class="note" id="note"></p>${grp('',[go('Heat settings','Limit, when it starts, gentle warmth','sets'+i)])}`;
const sets=i=>{const c=C.ch[i],k='c'+i;return back(c.name,'options')+form('set',grp('',[txt('Name','',k+'name',c.name,'maxlength="16" required'),sw('In use','',k+'en',c.en),num('Most heat','40 suits a primary mirror, 100 most others',k+'max',c.max,'%',5,0,100)])
 +(c.prb?'':grp('How near dew',[num('Start warming','This far above the dew point',k+'off',c.off,'°C',.5,1,20),num('Full heat','This close to the dew point',k+'full',c.full,'°C',.5,0,19.5)]))
 +grp('Gentle warmth',[num('Least heat','Keeps the optics just above the air. 0 for none.',k+'trk',c.trk,'%',1,0,100),num('When humidity is over','',k+'trh',c.trh,'%',1,50,100)]))
 +(c.prb?`<p class="note">This strap has a probe, so when it starts is set under Advanced.</p>`:'');};
const probe=i=>{const c=C.ch[i],k='c'+i;return back(c.name+' probe','adv')+form('set',grp('',[sw('Probe fitted','Only if a temperature probe is wired to this strap',k+'prb',c.prb)])
 +grp('With a probe',[num('Start warming','Strap this far above the dew point',k+'pof',c.pof,'°C',.5,1,20),num('Full heat','Strap this close to the dew point',k+'pfu',c.pfu,'°C',.5,0,19.5),num('Turn off if hotter than','',k+'tmx',c.tmx,'°C',1,20,60)]));};

// ---- Moving about ----
function paint(){
 let m;app.className='';
 if(cur!=='home'&&(!C||!N))cur='home';   // not loaded yet
 if((m=/^(strap|sets|probe)(\d)$/.exec(cur))&&C.ch[+m[2]]){app.innerHTML=({strap,sets,probe})[m[1]](+m[2]);}
 else if(m=/^pick([12])$/.exec(cur)){PK.w=+m[1];app.innerHTML=T.pick(PK.w);scan();}
 else{if(!T[cur]||cur==='pick')cur='home';app.className=cur==='home'?'home':'';app.innerHTML=T[cur]();}
 tick();
}
function show(n){cur=n;paint();scrollTo(0,0);if(location.hash.slice(1)!==n)history.pushState(null,'','#'+n);}
onpopstate=()=>{cur=location.hash.slice(1)||'home';paint();};
const oops=t=>{const e=$('.err');if(e)e.textContent=t;};
async function load(){C=await get('/api/settings');N=await get('/api/net');}
async function poll(){
 try{const s=await get('/api/status');S=s;miss=0;document.title=s.name;if(!C||!N){await load();if(cur==='home'&&!booted)start();}}
 catch(e){miss++;}
 tick();
}
let booted=false;
function start(){booted=true;const h=location.hash.slice(1);if(h&&h!=='home'&&h!=='join'&&h!=='forget'){cur=h;paint();}}
async function restart(){
 const e=await send('/api/restart',{x:1});if(e)return oops(e);
 const name=C.name,w=changed==='wifi',moved=location.hostname.endsWith('.local')&&location.hostname!==name+'.local';
 app.innerHTML=`<div class="top"><div class="brand">${DROP}<span>${esc(name)}</span></div></div><div class="lead"><h2>Restarting</h2><p>${w?'If this page doesn’t come back, put your phone on the box’s WiFi and open ':moved?'The box has a new address: ':'This page comes back by itself in about 20 seconds. Its address is '}<a href="http://${esc(name)}.local/">${esc(name)}.local</a>.</p></div>`;
 cur='-';changed='';await wait(6000);
 for(let i=0;i<40;i++){try{S=await get('/api/status');await load();miss=0;show('home');return;}catch(e){await wait(2000);}}
 cur='home';miss=2;paint();
}
const SAVE={   // each form's save: '' when it worked
 async set(d,f){
  f.querySelectorAll('input[type=checkbox]').forEach(c=>d[c.name]=c.checked?'1':'0');
  return send('/api/settings',d);},
 async role(d){const e=await send('/api/settings',d);if(!e)changed='role';return e;},
 async box(d){
  const n={};['ota','link','cur'].forEach(k=>{if(d[k])n[k]=d[k];});
  if(n.ota||n.link){const e=await send('/api/net',n);if(e)return e;changed=changed||'net';}
  if(!cleanName(d.name))return 'Give the box a name.';
  const was=C.name,e=await send('/api/settings',{name:d.name});if(!e&&cleanName(d.name)!==was)changed=changed||'name';return e;},
 async ap(d){
  if(!d.ap)return 'Type a new password first.';if(d.ap.length<8)return 'It needs at least 8 characters.';
  const e=await send('/api/net',{ap:d.ap,cur:d.cur||''});if(!e)changed=changed||'net';return e;},
 async join(d){
  const s=(PK.s||d.ssid||'').trim(),k=PK.w===1?'':'2',was=PK.w===1?N.ssid:N.ssid2;if(!s)return 'Type its name.';
  if(!d.pass&&!isOpen(s)&&!(PK.s&&s===was))return 'Type its password.';
  if(!d.pass&&s!==was){const e=await send('/api/net',{['ssid'+k]:'',cur:d.cur||''});if(e)return e;}   // drops the old network's password
  const o={['ssid'+k]:s,cur:d.cur||''};if(d.pass)o['pass'+k]=d.pass;
  const e=await send('/api/net',o);if(!e)changed='wifi';return e;},
 async forget(d){const e=await send('/api/net',{[PK.w===1?'ssid':'ssid2']:'',cur:d.cur||''});if(!e)changed='wifi';return e;},
 async again(d){const e=await send('/api/rerun',{cur:d.cur||''});if(!e)location.replace('/');return e;}
};
app.addEventListener('submit',async e=>{
 e.preventDefault();const f=e.target,b=f.querySelector('.b.main'),k=f.dataset.f,d={},err=f.querySelector('.err');
 new FormData(f).forEach((v,n)=>d[n]=v);err.textContent='';b.disabled=true;
 const was=changed,r=await SAVE[k](d,f);b.disabled=false;
 if(r){err.textContent=r;err.scrollIntoView({block:'center'});return;}
 if(k==='again')return;
 try{await load();}catch(x){}
 if(changed&&(changed!==was||k!=='set')&&(k!=='box'||changed!==was)){show('restart');return;}
 toast('Saved');paint();poll();
});
app.addEventListener('click',async e=>{
 const b=e.target.closest('button');if(!b)return;const d=b.dataset;
 if(d.go)return show(d.go);
 if(d.net){PK.s=NETS[+d.net].s;return show('join');}
 if(d.all||d.o){
  const l=d.all?used().map(c=>c.i):[+d.ch],p=+(d.all||d.o);let bad='';
  for(const i of l){const r=await send('/api/override',{ch:i,pct:p});if(r)bad=r;else if(S)S.ch[i].ovr=p;}
  if(bad)toast(bad);return poll();
 }
 if(d.do==='retry'){b.disabled=true;await poll();b.disabled=false;}
 if(d.do==='scan')scan(true);
 if(d.do==='other'){PK.s='';show('join');}
 if(d.do==='restart'){b.disabled=true;await restart();b.disabled=false;}
});
app.addEventListener('change',async e=>{
 const t=e.target,d=t.dataset;
 if('night' in d){R.dataset.view=t.checked?'night':'';try{localStorage.setItem('night',t.checked?'1':'0');}catch(x){}}
 if('nch' in d){const r=await send('/api/settings',{nch:t.value});if(r){toast(r);return;}try{await load();}catch(x){}if(C.nch!==C.nchnow)show('restart');else paint();}
});
addEventListener('pointerdown',()=>down=true);['pointerup','pointercancel'].forEach(n=>addEventListener(n,()=>setTimeout(()=>{down=false;tick();},60)));
try{if(localStorage.getItem('night')==='1')R.dataset.view='night';}catch(e){}
paint();(async()=>{for(;;){if(cur!=='-')await poll();await wait(5000);}})();
</script></body></html>)HTML";
