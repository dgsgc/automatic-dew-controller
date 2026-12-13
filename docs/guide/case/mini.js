// Small 3D case viewer for the website (home page and build guide), made from this template by
// enclosure/mockup/build_site_page.py: edit mini.tpl.js, not docs/guide/case/mini.js.
// Put <div class="casemini" data-alt="..."></div> on a page and load this script with defer.
// It waits until the box is near the screen, then loads three.js and the one-strap case
// (models-single.js beside this file), and shows it lid off and see-through, turning slowly
// until someone drags it. No WebGL: it leaves the box's own content (a link) as it is.
(function(){
const boxes=[...document.querySelectorAll('.casemini')];if(!boxes.length)return;
const here=document.currentScript.src.replace(/[^/]*$/,'');
const glOK=(()=>{try{const c=document.createElement('canvas');return !!(c.getContext('webgl')||c.getContext('experimental-webgl'))}catch(e){return false}})();
if(!glOK)return;
const load=src=>new Promise((ok,no)=>{const s=document.createElement('script');s.src=src;s.onload=ok;s.onerror=no;document.head.append(s)});
let ready=null;
const need=()=>ready||(ready=(window.THREE?Promise.resolve():load('https://cdn.jsdelivr.net/npm/three@0.147.0/build/three.min.js'))
 .then(()=>window.THREE.OrbitControls?0:load('https://cdn.jsdelivr.net/npm/three@0.147.0/examples/js/controls/OrbitControls.js'))
 .then(()=>window.CASE_ONE?0:load(here+'models-single.js')));
const io=new IntersectionObserver(es=>es.forEach(e=>{if(!e.isIntersecting)return;io.unobserve(e.target);
 const el=e.target;el.classList.add('loading');
 need().then(()=>{el.classList.remove('loading');start(el)}).catch(()=>el.classList.remove('loading'))}),{rootMargin:'400px 0px'});
boxes.forEach(b=>io.observe(b));

function start(el){
const T=THREE,V=(x,y,z)=>new T.Vector3(x,y,z);
const LAY=window.CASE_ONE.layout,STL=window.CASE_ONE.stl;
const renderer=new T.WebGLRenderer({antialias:true,alpha:true});
renderer.setPixelRatio(Math.min(devicePixelRatio,2));renderer.outputEncoding=T.sRGBEncoding;
el.textContent='';el.classList.add('live');el.append(renderer.domElement);
const scene=new T.Scene();
const cam=new T.PerspectiveCamera(35,1,1,5000);
const ctl=new T.OrbitControls(cam,renderer.domElement);
ctl.enableDamping=true;ctl.enablePan=false;ctl.enableZoom=false;ctl.autoRotate=true;ctl.autoRotateSpeed=1.2;
renderer.domElement.style.touchAction='pan-y';           // a vertical swipe still scrolls the page
ctl.addEventListener('start',()=>{ctl.autoRotate=false});
if('still' in el.dataset)ctl.autoRotate=false;     // for making the still picture
scene.add(new T.HemisphereLight(0xffffff,0x3a4552,0.85));
const sun=new T.DirectionalLight(0xffffff,0.9);sun.position.set(1,2,1.4);scene.add(sun);
const fill=new T.DirectionalLight(0xffffff,0.35);fill.position.set(-1.2,0.6,-1);scene.add(fill);
const root=new T.Group();root.rotation.x=-Math.PI/2;scene.add(root);

// ---------- materials ----------
const MC={};
const M=(c,o={})=>{const k=c+JSON.stringify(o);return MC[k]||(MC[k]=new T.MeshStandardMaterial(Object.assign({color:c,roughness:.55,metalness:0},o)))};
const metal=M('#c9ced4',{metalness:.85,roughness:.32}), tin=M('#d8dce0',{metalness:.7,roughness:.4}), gold=M('#d4a937',{metalness:.85,roughness:.3}),
 black=M('#17181b',{roughness:.6}), plastic=M('#232427',{roughness:.7}), brass=M('#c8a14a',{metalness:.8,roughness:.35}), copper=M('#b8692e',{metalness:.7,roughness:.35});

// ---------- primitives (Z-up, sizes in mm, positions are min corners or base centres) ----------
function B(g,w,d,h,x,y,z,m){const o=new T.Mesh(new T.BoxGeometry(w,d,h),m);o.position.set(x+w/2,y+d/2,z+h/2);g.add(o);return o}
function CZ(g,r,h,x,y,z,m,seg=24,rt){const o=new T.Mesh(new T.CylinderGeometry(rt??r,r,h,seg),m);o.rotation.x=Math.PI/2;o.position.set(x,y,z+h/2);g.add(o);return o}
function CX(g,r,h,x,y,z,m,seg=24,rt){const o=new T.Mesh(new T.CylinderGeometry(rt??r,r,h,seg),m);o.rotation.z=-Math.PI/2;o.position.set(x+h/2,y,z);g.add(o);return o}
function screwHead(g,x,y,z){CZ(g,1.25,0.4,x,y,z,tin,16);B(g,2.2,0.35,0.15,x-1.1,y-0.175,z+0.35,black)}

// ---------- parts (canonical orientation) ----------
// ESP32 DevKit 38 pin: PCB along +X, antenna end at +X, parts on top, header pins below
function esp32(){const g=new T.Group(),L=52.3,W=28.6,t=1.6;
 B(g,L,W,t,0,0,0,M('#1b1d24',{roughness:.5}));
 const mx=L-25.5-0.3,my=(W-18)/2;
 B(g,25.5,18,0.8,mx,my,t,M('#202226'));
 B(g,17.8,15.8,2.3,mx+0.8,my+1.1,t+0.8,metal);                          // RF shield
 for(let i=0;i<4;i++)B(g,0.5,10,0.05,mx+19+i*1.4,my+4,t+0.8,gold);       // antenna trace
 for(let i=0;i<3;i++)B(g,1.4,0.5,0.05,mx+19+i*1.4,my+(i%2?4:13.5),t+0.8,gold);
 B(g,5.8,7.6,2.8,-1,(W-7.6)/2,t,metal);                                  // micro USB
 for(const y of [3.2,W-6.8]){B(g,3.6,3.6,1.4,3,y,t,metal);CZ(g,0.9,0.8,4.8,y+1.8,t+1.4,black,12)} // EN, BOOT
 B(g,6.5,3.5,1.6,12,W/2-6,t,black);B(g,3,3.5,0.3,11,W/2-6,t,tin);        // regulator
 B(g,5,5,1,13,W/2+1,t,black);                                            // USB chip
 B(g,1.6,0.8,0.6,9,W-3.5,t,M('#ff4040',{emissive:'#a00000'}));           // power LED
 for(let i=0;i<10;i++)B(g,1,0.5,0.45,18+(i%5)*1.6,3+(i>4?W-7.5:0),t,M('#8a6a3a'));
 const n=19,p=2.54,x0=(L-(n-1)*p)/2;
 for(const yc of [1.45,W-1.45]){
  B(g,(n)*p,2.5,2.5,x0-p/2,yc-1.25,-2.5,plastic);                        // header spacer
  for(let i=0;i<n;i++){B(g,0.64,0.64,6,x0+i*p-0.32,yc-0.32,-8.5,gold);CZ(g,0.55,0.05,x0+i*p,yc,t,gold,8)}
 }
 return g}
// Dupont jumper plugs on the pins in use, with short wires
function plugs(){const g=new T.Group(),L=52.3,W=28.6,n=19,p=2.54,x0=(L-(n-1)*p)/2;
 const use=[[0,[1,4,5,14]],[1,[0,3,4,10,11,12]]],cols=['#d33','#222','#2a7de1','#f2c12e','#2ea44f','#e67e22','#9b59b6','#eee','#222','#d33'];let c=0;
 use.forEach(([row,pins])=>{const yc=row?W-1.45:1.45;pins.forEach(i=>{const x=x0+i*p;
  B(g,2.5,2.5,14,x-1.25,yc-1.25,-16.5,plastic);
  CZ(g,0.6,5,x,yc,-21.5,M(cols[c++%cols.length]),8)})});
 return g}
// MOSFET module: blue power terminal at low X, green signal terminal at high X
function mosfet(){const g=new T.Group(),L=35,W=16,z0=2,t=1.6,top=z0+t;
 B(g,L,W,t,0,0,z0,M('#8f1f24',{roughness:.5}));
 for(const [x,y] of [[1.5,1.5],[L-1.5,1.5],[1.5,W-1.5],[L-1.5,W-1.5]])CZ(g,1.1,0.05,x,y,top,tin,12);
 // blue 4-way terminal, 3.5 mm pitch
 const bt=M('#1e6fd1',{roughness:.5});B(g,7,14,8.5,0.5,1,top,bt);
 for(let i=0;i<4;i++){const y=1+1.75+i*3.5;screwHead(g,4.6,y,top+8.5);B(g,0.2,2.4,2.4,0.3,y-1.2,top+1.2,black)}
 // green 2-way signal terminal
 const gt=M('#2f9a49',{roughness:.5});B(g,7,7,8.5,L-7.5,(W-7)/2,top,gt);
 for(let i=0;i<2;i++){const y=(W-7)/2+1.75+i*3.5;screwHead(g,L-4.5,y,top+8.5);B(g,0.2,2.4,2.4,L-0.7,y-1.2,top+1.2,black)}
 // two D-PAK MOSFETs
 for(const y of [1.6,8.6]){B(g,6,5.8,2.3,13,y,top,black);B(g,1.4,5,0.6,11.6,y+0.4,top,tin);for(let k=0;k<2;k++)B(g,1.6,0.7,0.5,19,y+1+k*3.1,top,tin)}
 for(let i=0;i<4;i++)B(g,1.6,0.8,0.5,21.5+i*2,6.5,top,M('#1a1a1a'));
 B(g,1.6,0.8,0.6,24,12.5,top,M('#ff4040',{emissive:'#900'}));
 return g}
// SHT31-D breakout (GY-SHT31-D), 14 x 10.5, sensor chip on top, 4 pins down with jumper plugs on them
function sht31(){const g=new T.Group(),L=14,W=10.5,t=1.6;
 B(g,L,W,t,0,0,0,M('#5a2d91',{roughness:.5}));
 for(const [x,y] of [[2,2],[2,W-2]])CZ(g,1.2,0.05,x,y,t,tin,12);
 B(g,2.5,2.5,0.9,5.2,(W-2.5)/2,t,M('#6b6f76',{roughness:.4}));
 CZ(g,0.5,0.05,6.45,W/2,t+0.9,black,12);
 for(const [x,y] of [[8.6,2.4],[8.6,6.8],[3,7.6]])B(g,1.6,0.8,0.5,x,y,t,M('#c9b38a',{roughness:.6}));
 for(let i=0;i<4;i++){const y=W/2-3.81+i*2.54;CZ(g,0.75,0.05,L-1.4,y,t,tin,12);
  B(g,2.5,2.5,8.5,L-2.65,y-1.25,-8.5,plastic);B(g,0.64,0.64,1,L-1.72,y-0.32,t,tin)}
 return g}
const SENSOR_UP=[V(1,0,0),V(0,0,1),V(0,-1,0)];          // standing up, chip facing out through the hood's slots
// 5V buck converter board, 63 x 27, parts up to about 13 mm
function buck(){const g=new T.Group(),L=63,W=27,z0=1.5,t=1.6,top=z0+t;
 B(g,L,W,t,0,0,z0,M('#1b4f8f',{roughness:.5}));
 for(const [x,y] of [[2.5,2.5],[L-2.5,2.5],[2.5,W-2.5],[L-2.5,W-2.5]])CZ(g,1.5,0.05,x,y,top,tin,16);
 const bt=M('#1e6fd1',{roughness:.5});
 for(const x of [0.5,L-8]){B(g,7.5,10.2,9.5,x,(W-10.2)/2,top,bt);for(let i=0;i<2;i++){screwHead(g,x+4,(W-10.2)/2+2.54+i*5.08,top+9.5)}}
 const sl=M('#22305e',{roughness:.45});
 for(const [x,y] of [[13,6],[L-13,6]]){CZ(g,4,8.8,x,y,top,sl,28);CZ(g,3.6,0.4,x,y,top+8.8,metal,28);B(g,0.4,7.2,0.1,x-0.2,y-3.6,top+9.15,M('#11182f'))}
 const ring=new T.Mesh(new T.TorusGeometry(5.5,2.6,14,32),M('#e3c33a',{roughness:.6}));ring.position.set(L/2,W/2+2.5,top+2.7);g.add(ring);
 for(let i=0;i<22;i++){const w=new T.Mesh(new T.TorusGeometry(2.85,0.38,6,14),copper);w.rotation.x=Math.PI/2;w.position.set(5.5,0,0);const pv=new T.Group();pv.add(w);pv.rotation.z=i/22*Math.PI*2;pv.position.set(L/2,W/2+2.5,top+2.7);g.add(pv)}
 B(g,10,9,4.5,L/2-5,1.5,top,black);B(g,10,2,0.3,L/2-5,10.3,top,tin);    // regulator
 B(g,5,3,2,L/2+7,2.2,top,black);                                         // diode
 B(g,9.5,4.8,9.5,15,W-6.5,top,M('#2462c8'));CZ(g,1.2,0.8,16.4,W-4.1,top+9.5,brass,12); // trimpot
 B(g,1.6,0.8,0.6,L-14,W-3,top,M('#ff4040',{emissive:'#900'}));
 return g}
// Wago 221-415: clear housing, five orange levers; wire entries on the -Y face
function wago(n=5){const g=new T.Group(),P=n===3?6.23:n===4?6.07:6,L=P*n,D=18.6,H=8.4;
 const clear=new T.MeshStandardMaterial({color:'#e6ecef',transparent:true,opacity:.45,roughness:.2,depthWrite:false});
 B(g,L,D,H,0,0,0,clear).renderOrder=2;
 for(let i=0;i<n;i++){const x=i*P;
  B(g,P-1.4,9,1.2,x+0.7,2,1.5,tin);                                        // clamp springs
  B(g,P-1.4,11.5,2,x+0.7,7,H-0.6,M('#f07d1a',{roughness:.45}));
  B(g,P-2.8,1.5,0.6,x+1.4,16.5,H+1.4,M('#f07d1a'));
 }
 for(let i=0;i<n;i++){const o=new T.Mesh(new T.CylinderGeometry(1.4,1.4,0.3,12),black);o.position.set(i*P+P/2,-0.1,4);g.add(o)}
 return g}
// panel DC jack, axis along +X; the wall's inner face is x = 0
function jack(){const g=new T.Group(),nickel=M('#c3c7cc',{metalness:.8,roughness:.3});
 CX(g,6.2,1.4,-3.9,0,0,nickel,32);CX(g,2.9,0.2,-4,0,0,black,20);CX(g,0.9,0.4,-4.1,0,0,gold,10);
 CX(g,7,2.4,0,0,0,nickel,6);CX(g,5.4,6,2.4,0,0,nickel,32);
 CX(g,5.2,4.5,8.4,0,0,black,24);
 for(const [y,z] of [[0,3.2],[3,-1.8],[-3,-1.8]])B(g,4,1.8,0.4,12.9,y-0.9,z-0.2,tin);
 return g}
// PG7 cable gland with its cable, axis along +X; the wall's inner face is x = 0
function gland(){const g=new T.Group(),gp=M('#2b2d31',{roughness:.6});
 CX(g,8.6,4,-6.5,0,0,gp,6);CX(g,7.3,7,-13.5,0,0,gp,28,7.6);CX(g,4.6,1.2,-14.7,0,0,gp,28,6.2);
 CX(g,8.6,3,0,0,0,gp,6);CX(g,6.2,4.5,3,0,0,M('#3a3c41'),24);
 CX(g,2.7,36,-34,0,0,M('#101113',{roughness:.8}),20);
 return g}

// ---------- placement ----------
const I=[V(1,0,0),V(0,1,0),V(0,0,1)];
const FLIPY=[V(-1,0,0),V(0,1,0),V(0,0,-1)];          // turned over about Y
const ROTZ=[V(0,1,0),V(-1,0,0),V(0,0,1)];            // quarter turn
const BUCK_EDGE=[V(0,1,0),V(0,0,-1),V(-1,0,0)];      // on edge, parts facing inwards
const WAGO_EDGE=[V(1,0,0),V(0,0,-1),V(0,1,0)];       // on edge, wire entries up
const WAGO_EDGE_Y=[V(0,1,0),V(0,0,-1),V(-1,0,0)];    // on edge, along Y, wire entries up
const FLIPX=[V(1,0,0),V(0,-1,0),V(0,0,-1)];          // turned over about X: antenna stays at the front
function put(make,basis,o){const piv=new T.Group();piv.add(make());piv.matrixAutoUpdate=false;piv.matrix.makeBasis(...basis);
 const off=new T.Group();off.add(piv);off.updateMatrixWorld(true);
 if(o.t)off.position.set(...o.t);else{const b=new T.Box3().setFromObject(piv),[mn,mx]=o.box,al=o.al||'mmm';
  for(let k=0;k<3;k++){const a='xyz'[k],m=al[k];off.position[a]=m==='m'?mn[k]-b.min[a]:m==='M'?mx[k]-b.max[a]:(mn[k]+mx[k])/2-(b.min[a]+b.max[a])/2}}
 return off}
function fitBox(b){return{box:[[b[0],b[1],b[2]],[b[0]+b[3],b[1]+b[4],b[2]+b[5]]]}}
function caseParts(k){const L=LAY[k],two=L.mods.length>1,e=L.esp32,et={t:[e[0],e[1]+e[4],e[2]+e[5]]};
 const ps=[
  {n:'Base',stl:k+'_base',c:'#c8ccd2',k:'case',note:'One layer: rails hold every part; '+(two?'three':'two')+' jack holes and a drain in the rear wall; the sensor hood stands 10 mm off the buck\'s wall, away from the warm ESP32; lid screw posts blended into the corners'},
  {n:'Lid',stl:k+'_lid',c:'#c8ccd2',k:'lid',lift:40,note:'Four M3 screws into the corner posts; a presser holds the ESP32 down'},
  {n:'Finder shoe mount',stl:k+'_mount',c:'#b794f4',k:'part',lift:-22,note:'Screwed to the floor from inside (countersunk M3) before the parts go in; its dovetail foot slides into a finder shoe'},
  {n:'ESP32 DevKit',c:'#1b1d24',note:'Upside down on two rails against the far wall, away from the sensor; pins and plugs pointing up, antenna end at the front',items:[[esp32,FLIPX,et]]},
  {n:'Jumper plugs',c:'#2a7de1',note:'Dupont plugs on the pins in use, pointing up',items:[[plugs,FLIPX,et]]}];
 L.mods.forEach((m,i)=>ps.push({n:two?'MOSFET module '+(i+1):'MOSFET module',c:'#8f1f24',note:(two?'Strap '+(i+1)+', f':'F')+'lat between rails, blue terminals towards the jacks',items:[[mosfet,I,fitBox(m)]]}));
 const [bb]=L.buck;
 ps.push({n:'5V buck',c:'#1b4f8f',note:'On edge along the sensor hood\'s wall, parts facing inwards, behind a low rail; it stays much cooler than the ESP32',items:[[buck,WAGO_EDGE,Object.assign(fitBox(bb),{al:'mmc'})]]});
 const ways=L.wagos[0][2];
 ps.push({n:'Wago connectors',c:'#f07d1a',note:`Two ${ways}-way Wagos on edge: 12V and power ground`,items:L.wagos.map(([b])=>[()=>wago(ways),WAGO_EDGE_Y,Object.assign(fitBox(b),{al:'ccc'})])});
 ps.push({n:'Humidity sensor',c:'#5a2d91',note:'SHT31-D board standing in the hood, outside the box: air reaches it through the open end and the slots. Its wires run into the box through the channel past the buck\'s end',items:[[sht31,SENSOR_UP,Object.assign(fitBox(L.sensor),{al:'ccc'})]]});
 ps.push({n:'DC jacks',c:'#c3c7cc',note:L.jacks.map(j=>j[2]).join(', ').replace(/^./,c=>c.toUpperCase())+' on the rear wall',items:L.jacks.map(([y,z])=>[jack,I,{t:[0,y,z]}])});
 return ps}

function geo(b64){const bin=atob(b64),u=new Uint8Array(bin.length);for(let i=0;i<bin.length;i++)u[i]=bin.charCodeAt(i);
 const g=new T.BufferGeometry();g.setAttribute('position',new T.BufferAttribute(new Float32Array(u.buffer),3));g.computeVertexNormals();return g}
const objs=[];
caseParts('single').filter(p=>p.k!=='lid').forEach(p=>{let o;
 if(p.stl){const shell=p.k!=='part';
  o=new T.Mesh(geo(STL[p.stl]),new T.MeshStandardMaterial({color:p.c,roughness:.5,metalness:.05,transparent:shell,opacity:shell?.3:1,
   side:shell?T.DoubleSide:T.FrontSide,depthWrite:!shell,flatShading:true}));o.renderOrder=shell?1:0}
 else{o=new T.Group();p.items.forEach(([mk,b,opt])=>o.add(put(mk,b,opt)))}
 root.add(o);objs.push(o)});
root.updateMatrixWorld(true);
const box=new T.Box3().setFromObject(root),center=box.getCenter(V(0,0,0)),radius=box.getSize(V(0,0,0)).length()/2;
const grid=new T.GridHelper(radius*4,24,0x26303c,0x1a2028);grid.position.y=box.min.y-0.5;grid.material.transparent=true;grid.material.opacity=.45;scene.add(grid);
ctl.target.copy(center);cam.near=radius/60;cam.far=radius*60;
function fit(){const d=radius*Math.max(2.6,3/Math.sqrt(cam.aspect))/Math.min(1,Math.pow(cam.aspect,0.85));cam.position.set(center.x-d*0.5,center.y+d*0.62,center.z+d*0.7);cam.updateProjectionMatrix();ctl.update()}
let fitted=false;
new ResizeObserver(()=>{const w=el.clientWidth,h=el.clientHeight;if(!w||!h)return;renderer.setSize(w,h,false);cam.aspect=w/h;cam.updateProjectionMatrix();if(!fitted){fitted=true;fit()}}).observe(el);
let shown=true;new IntersectionObserver(es=>{shown=es[0].isIntersecting}).observe(el);
(function loop(){requestAnimationFrame(loop);if(!shown||document.hidden)return;ctl.update();renderer.render(scene,cam)})();
}
})();
