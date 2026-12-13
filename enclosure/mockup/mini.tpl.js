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

/*PARTS*/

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
