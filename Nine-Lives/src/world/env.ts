/** Sky, sun, weather, lamp lights and the wet-street mirror. */
import * as THREE from 'three';
import { U, GLSL_NOISE, waterMat } from './materials';
import { lights, Light } from './city';
import { noReflect } from './geo';
import { clamp, clamp01, damp, lerp, smooth, R, bus } from '../core/util';

export type Weather='clear'|'rain'|'storm'|'fog';
export const env={ hour:9, day:1, weather:'clear' as Weather, next:300, wet:0, rain:0, fog:0, cloud:0.25, night:0, flash:0, timeScale:1, lock:false, inside:0 };
export const scene=new THREE.Scene();
export const camera=new THREE.PerspectiveCamera(62,1,0.12,3200);
export const sun=new THREE.DirectionalLight(0xffffff,3);
const hemi=new THREE.HemisphereLight(0xffffff,0x888888,1);
sun.castShadow=true;sun.shadow.bias=-0.0004;sun.shadow.normalBias=0.045;
const fog=new THREE.FogExp2(0xffffff,0.001);scene.fog=fog;
scene.add(sun,sun.target,hemi);

// hour: zenith, horizon, sun colour, sun power, ambient
const KEY:[number,number,number,number,number,number][]=[
 [0,0x070a24,0x1c1a4a,0x7f9bff,0.42,0.42],[4.6,0x0b0d30,0x2c2258,0x7f9bff,0.4,0.42],[5.9,0x35408f,0xff8f7d,0xffa070,0.9,0.62],[7.2,0x4f8fd6,0xffd0a0,0xffc890,2.5,0.9],[9.5,0x3f8fe0,0xcfe8f2,0xfff0d8,3.5,1.05],
 [14,0x3a8ae0,0xc9e6f3,0xfff4e2,3.7,1.08],[17,0x4a82d2,0xffd9a8,0xffdca6,3.2,1.0],[18.7,0x5560b8,0xff9f78,0xffa868,2.3,1.0],[19.8,0x3a3a88,0xe87a98,0xff8f8a,0.8,0.85],[20.9,0x101038,0x4a2a70,0x7f9bff,0.4,0.45],[24,0x070a24,0x1c1a4a,0x7f9bff,0.42,0.42]];
const cA=new THREE.Color(),cB=new THREE.Color(),grey=new THREE.Color();
const mixK=(h:number,i:number,out:THREE.Color)=>{let k=0;while(k<KEY.length-2&&KEY[k+1][0]<=h)k++;const a=KEY[k],b=KEY[k+1],t=clamp01((h-a[0])/(b[0]-a[0]));if(out)out.copy(cA.set(a[i] as number)).lerp(cB.set(b[i] as number),t);return lerp(a[i] as number,b[i] as number,t);};

const skyMat=new THREE.ShaderMaterial({side:THREE.BackSide,depthWrite:false,fog:false,uniforms:{uSkyTop:U.uSkyTop,uSkyHor:U.uSkyHor,uSunDir:U.uSunDir,uSunCol:U.uSunCol,uNight:U.uNight,uTime:U.uTime,uCloud:{value:0.3},uFlash:{value:0},uMoon:{value:new THREE.Vector3()}},
  vertexShader:'varying vec3 vD;void main(){vD=position;vec4 p=projectionMatrix*mat4(mat3(modelViewMatrix))*vec4(position,1.);gl_Position=p.xyww;}',
  fragmentShader:GLSL_NOISE+`varying vec3 vD;uniform vec3 uSkyTop,uSkyHor,uSunDir,uSunCol,uMoon;uniform float uNight,uTime,uCloud,uFlash;
  void main(){vec3 d=normalize(vD);float h=max(d.y,0.);vec3 c=mix(uSkyHor,uSkyTop,pow(smoothstep(0.,.62,h),.72));
   float s=max(dot(d,uSunDir),0.);c+=uSunCol*(pow(s,7.)*.16+pow(s,60.)*.25)*(1.-uNight);c+=uSunCol*smoothstep(.9994,.9997,s)*9.*(1.-uNight)*(1.-uCloud*.8);
   if(uNight>.05){vec3 q=d*170.;vec3 iq=floor(q);float st=fract(sin(dot(iq,vec3(12.9,78.2,37.7)))*43758.5);float tw=.6+.4*sin(uTime*2.+st*90.);c+=vec3(.8,.85,1.)*step(.9965,st)*smoothstep(.55,.0,length(fract(q)-.5))*tw*uNight*smoothstep(.02,.3,h)*(1.-uCloud)*1.6;
     float m=dot(d,uMoon);c+=vec3(.9,.92,1.)*smoothstep(.9988,.9991,m)*1.7*uNight*(1.-.5*vn(d.xy*60.));c+=vec3(.35,.4,.7)*pow(max(m,0.),70.)*.4*uNight;}
   if(d.y>.01){vec2 p=d.xz/(d.y+.12)*1.15;p+=uTime*.006;float n=fbm(p)+.5*fbm(p*2.7+4.)*.5;float cv=smoothstep(.78-uCloud*.62,1.08-uCloud*.5,n*1.15);
     float lit=clamp(.5+(fbm(p+uSunDir.xz*.16)-n)*-1.6,0.,1.);vec3 cc=mix(mix(uSkyHor,uSkyTop,.55)*.8,mix(uSkyHor,vec3(1.),.45)+uSunCol*.12,lit)*(1.-uCloud*.42);cc=mix(cc,uSkyTop*1.7+vec3(.05,.03,.09),uNight*.85);
     c=mix(c,cc,cv*smoothstep(.01,.2,d.y)*.88);}
   c+=vec3(.6,.65,.9)*uFlash;gl_FragColor=vec4(c,1.);}`});
const sky=new THREE.Mesh(new THREE.SphereGeometry(1000,32,20),skyMat);sky.frustumCulled=false;sky.renderOrder=-10;scene.add(sky);
// Tiny scene used to bake the ambient environment
const envScene=new THREE.Scene();envScene.add(new THREE.Mesh(sky.geometry,skyMat));const gm=new THREE.MeshBasicMaterial({color:0x777777});const gp=new THREE.Mesh(new THREE.CircleGeometry(900,24),gm);gp.rotation.x=-Math.PI/2;gp.position.y=-14;envScene.add(gp);
let pm:THREE.PMREMGenerator,envRT:THREE.WebGLRenderTarget,envKey='';

// Rain streaks
const RN=2600,rg=new THREE.InstancedBufferGeometry();rg.setAttribute('position',new THREE.BufferAttribute(new Float32Array([-.5,0,0,.5,0,0,.5,1,0,-.5,0,0,.5,1,0,-.5,1,0]),3));
{const a=new Float32Array(RN*4);for(let i=0;i<RN*4;i++)a[i]=Math.random();rg.setAttribute('aR',new THREE.InstancedBufferAttribute(a,4));rg.instanceCount=RN;}
const rainMat=new THREE.ShaderMaterial({transparent:true,depthWrite:false,uniforms:{uTime:U.uTime,uC:{value:new THREE.Vector3()},uA:{value:0},uWind:U.uWind,uCol:{value:new THREE.Color(0.7,0.8,1)}},
  vertexShader:'attribute vec4 aR;uniform float uTime,uWind;uniform vec3 uC;varying float vA;void main(){vec3 b=vec3(36.,20.,36.);vec3 o=aR.xyz*b;o.y-=uTime*(22.+aR.w*9.);o.x+=uWind*o.y*.12;vec3 p=mod(o-uC,b)-b*.5+uC;vec3 rt=vec3(viewMatrix[0][0],viewMatrix[1][0],viewMatrix[2][0]);p+=rt*position.x*.014+vec3(uWind*.12,1.,0.)*position.y*(.5+aR.w*.45);vA=position.y;gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}',
  fragmentShader:'varying float vA;uniform float uA;uniform vec3 uCol;void main(){gl_FragColor=vec4(uCol,uA*(.12+.3*vA));}'});
const rain=new THREE.Mesh(rg,rainMat);rain.frustumCulled=false;rain.renderOrder=6;scene.add(rain);noReflect.push(rain);

// Pooled point lights follow the nearest lamps and signs
let pool:THREE.PointLight[]=[],slots:(Light|null)[]=[];
export const dynLights:{x:number,y:number,z:number,c:number,i:number,r:number,t:number}[]=[];
export const headA=new THREE.SpotLight(0xfff0d0,0,55,0.5,0.6,1.3);scene.add(headA,headA.target);
export function setLightPool(n:number){for(const l of pool)scene.remove(l);pool=[];slots=[];for(let i=0;i<n;i++){const l=new THREE.PointLight(0xffffff,0,18,1.6);pool.push(l);slots.push(null);scene.add(l);}}
let lt=0;
function updateLights(dt:number,p:THREE.Vector3,indoors:boolean){
  for(let i=dynLights.length-1;i>=0;i--){dynLights[i].t-=dt;if(dynLights[i].t<=0)dynLights.splice(i,1);}
  lt-=dt;if(lt<=0){lt=0.25;const c:[number,Light][]=[];for(const l of lights){if(!l.inside&&env.night<0.05)continue;const d=Math.abs(l.x-p.x)+Math.abs(l.z-p.z)+(l.inside&&!indoors?14:0);if(d<60)c.push([d,l]);}c.sort((a,b)=>a[0]-b[0]);const want=c.slice(0,pool.length).map(q=>q[1]);
    for(let i=0;i<slots.length;i++)if(slots[i]&&!want.includes(slots[i]))slots[i]=null;for(const w of want)if(!slots.includes(w)){const k=slots.indexOf(null);if(k>=0)slots[k]=w;}}
  const nd=Math.min(dynLights.length,Math.ceil(pool.length/2));
  for(let i=0;i<pool.length;i++){const L=pool[i],s=slots[i];if(i>=pool.length-nd){const d=dynLights[pool.length-1-i];L.position.set(d.x,d.y,d.z);L.color.set(d.c);L.intensity=d.i;L.distance=d.r;continue;}
    const t=s?s.i*(s.inside?1:env.night):0;if(s&&(L.position.x!==s.x||L.position.z!==s.z)){L.position.set(s.x,s.y,s.z);L.color.set(s.c);L.distance=s.r;L.intensity=0;}L.intensity=damp(L.intensity,t,7,dt);}
}
/** Planar mirror for wet roads and water. */
export const mirror={rt:null as THREE.WebGLRenderTarget,on:true,scale:0.4};
const vc=new THREE.PerspectiveCamera(),mp=new THREE.Vector3(),ml=new THREE.Vector3(),pl=new THREE.Plane(),cp=new THREE.Vector4(),qq=new THREE.Vector4(),rot=new THREE.Matrix4();
export function renderMirror(r:THREE.WebGLRenderer,w:number,h:number,seaView:boolean){
  const need=mirror.on&&(env.wet>0.08||seaView)&&camera.position.y>0.1;U.uReflOn.value=need?1:0;if(!need)return;
  const W=Math.max(2,Math.floor(w*mirror.scale)),H=Math.max(2,Math.floor(h*mirror.scale));if(!mirror.rt){mirror.rt=new THREE.WebGLRenderTarget(W,H,{type:THREE.HalfFloatType});}if(mirror.rt.width!==W||mirror.rt.height!==H)mirror.rt.setSize(W,H);
  const y=0;camera.updateMatrixWorld();mp.setFromMatrixPosition(camera.matrixWorld);rot.extractRotation(camera.matrixWorld);ml.set(0,0,-1).applyMatrix4(rot);const up=new THREE.Vector3(0,1,0).applyMatrix4(rot);
  vc.position.set(mp.x,2*y-mp.y,mp.z);vc.up.set(up.x,-up.y,up.z);ml.add(mp);vc.lookAt(ml.x,2*y-ml.y,ml.z);vc.projectionMatrix.copy(camera.projectionMatrix);vc.far=camera.far;vc.updateMatrixWorld();
  U.uReflMat.value.set(.5,0,0,.5,0,.5,0,.5,0,0,.5,.5,0,0,0,1).multiply(vc.projectionMatrix).multiply(vc.matrixWorldInverse);
  pl.setFromNormalAndCoplanarPoint(new THREE.Vector3(0,1,0),new THREE.Vector3(0,y-0.05,0)).applyMatrix4(vc.matrixWorldInverse);cp.set(pl.normal.x,pl.normal.y,pl.normal.z,pl.constant);
  const e=vc.projectionMatrix.elements;qq.x=(Math.sign(cp.x)+e[8])/e[0];qq.y=(Math.sign(cp.y)+e[9])/e[5];qq.z=-1;qq.w=(1+e[10])/e[14];cp.multiplyScalar(2/cp.dot(qq));e[2]=cp.x;e[6]=cp.y;e[10]=cp.z+1-0.003;e[14]=cp.w;
  const vis=noReflect.map(o=>o.visible);for(const o of noReflect)o.visible=false;const au=r.shadowMap.autoUpdate;r.shadowMap.autoUpdate=false;U.uRefl.value=null;
  r.setRenderTarget(mirror.rt);r.clear();r.render(scene,vc);r.setRenderTarget(null);r.shadowMap.autoUpdate=au;noReflect.forEach((o,i)=>o.visible=vis[i]);U.uRefl.value=mirror.rt.texture;
}
const WX:Record<Weather,{rain:number,fog:number,cloud:number,wind:number}>={clear:{rain:0,fog:0,cloud:0.25,wind:0.25},rain:{rain:0.65,fog:0.3,cloud:0.85,wind:0.5},storm:{rain:1,fog:0.45,cloud:1,wind:1},fog:{rain:0,fog:1,cloud:0.6,wind:0.1}};
export function setWeather(w:Weather,instant=false){env.weather=w;env.next=R.r(150,320);if(instant){const t=WX[w];env.rain=t.rain;env.fog=t.fog;env.cloud=t.cloud;env.wet=t.rain>0?1:0;}}
export function updateEnv(dt:number,focus:THREE.Vector3,r:THREE.WebGLRenderer,shadowR:number,indoors:boolean,drawDist:number){
  if(!env.lock)env.hour+=dt/60*env.timeScale; // 24 real minutes = 24 hours
  if(env.hour>=24){env.hour-=24;env.day++;bus.emit('newday');}
  env.next-=dt;if(env.next<0){const q=R();setWeather(env.weather!=='clear'?'clear':q<0.45?'clear':q<0.72?'rain':q<0.87?'storm':'fog');}
  const t=WX[env.weather];env.rain=damp(env.rain,t.rain,0.25,dt);env.fog=damp(env.fog,t.fog,0.2,dt);env.cloud=damp(env.cloud,t.cloud,0.25,dt);env.wet=env.rain>0.1?Math.min(1,env.wet+dt*0.09):Math.max(0,env.wet-dt*0.012);
  env.inside=damp(env.inside,indoors?1:0,4,dt);
  if(env.weather==='storm'&&R()<dt*0.09){env.flash=1;bus.emit('thunder');}env.flash=Math.max(0,env.flash-dt*3.2);
  const h=env.hour,a=(h-6)/12.6*Math.PI,isDay=h>5.6&&h<19.9;
  const night=env.night=1-smooth(5.4,7,h)*(1-smooth(18.4,20.2,h));
  const sd=U.uSunDir.value.set(Math.cos(a),Math.max(0.06,Math.sin(a))*0.95,0.42).normalize();
  const moon=skyMat.uniforms.uMoon.value as THREE.Vector3;moon.set(-0.45,0.62,-0.55).normalize();
  mixK(h,1,U.uSkyTop.value);mixK(h,2,U.uSkyHor.value);mixK(h,3,U.uSunCol.value);let sp=mixK(h,4,null),am=mixK(h,5,null);
  const cl=clamp01((env.cloud-0.3)/0.7);grey.setRGB(0.42,0.46,0.52).multiplyScalar(lerp(1,0.09,night));U.uSkyTop.value.lerp(grey,cl*0.8);grey.setRGB(0.62,0.66,0.7).multiplyScalar(lerp(1,0.13,night));U.uSkyHor.value.lerp(grey,cl*0.72);
  sp*=1-cl*0.72;am*=1-cl*0.12;
  U.uTime.value+=dt;U.uNight.value=Math.max(night,cl*0.42);U.uWet.value=env.wet*(1-0*env.inside);U.uRain.value=env.rain;U.uWind.value=damp(U.uWind.value,t.wind,0.3,dt);
  skyMat.uniforms.uCloud.value=env.cloud;skyMat.uniforms.uFlash.value=env.flash*0.8;
  const L=isDay?sd:moon;const dusk=isDay?clamp01(Math.min(h-5.6,19.9-h)*2.2):clamp01(Math.min(Math.abs(h-19.9),Math.abs(h+24-19.9),Math.abs(h-5.6))*2.2);
  sun.color.copy(U.uSunCol.value);sun.intensity=sp*dusk+env.flash*3;
  // Snap the shadow frustum to texels so edges do not crawl
  const c=sun.shadow.camera;if(c.right!==shadowR){c.left=c.bottom=-shadowR;c.right=c.top=shadowR;c.near=1;c.far=420;c.updateProjectionMatrix();}
  const tx=shadowR*2/sun.shadow.mapSize.x;const right=new THREE.Vector3(0,1,0).cross(L).normalize(),up=L.clone().cross(right).normalize();const px=Math.round(focus.dot(right)/tx)*tx,py=Math.round(focus.dot(up)/tx)*tx,pz=focus.dot(L);
  sun.target.position.copy(right).multiplyScalar(px).addScaledVector(up,py).addScaledVector(L,pz);sun.position.copy(sun.target.position).addScaledVector(L,200);sun.target.updateMatrixWorld();
  hemi.color.copy(U.uSkyTop.value).lerp(U.uSkyHor.value,0.45);if(night>0.5)hemi.color.lerp(cA.set(0x8f9cff),0.5*night);hemi.groundColor.copy(U.uSkyHor.value).multiplyScalar(0.55);hemi.intensity=1.35*am*lerp(1,0.8,env.inside)*(1+0.95*night)+env.flash;
  fog.color.copy(U.uSkyHor.value).lerp(U.uSkyTop.value,0.22);fog.density=lerp(0.85/drawDist,Math.max(0.0125,0.85/drawDist),env.fog*env.fog*(1-0.6*env.inside));
  waterMat.uniforms.uFogCol.value.copy(fog.color);waterMat.uniforms.uFogD.value=fog.density;
  sky.position.copy(camera.position);rain.visible=env.rain>0.03&&!indoors;rainMat.uniforms.uA.value=env.rain;rainMat.uniforms.uC.value.copy(camera.position);
  updateLights(dt,focus,indoors);
  const k=Math.floor(h*3)+'|'+Math.floor(env.cloud*4);if(k!==envKey){envKey=k;if(!pm)pm=new THREE.PMREMGenerator(r);gm.color.copy(U.uSkyHor.value).multiplyScalar(0.35);const n=pm.fromScene(envScene,0.02,1,2000);if(envRT)envRT.dispose();envRT=n;scene.environment=n.texture;}
  scene.environmentIntensity=lerp(0.55,0.42,night);
}
