/** Sky, sun, weather, lamp lights and the wet-street mirror. */
import * as THREE from 'three';
import { U, GLSL_NOISE, waterMat } from './materials';
import { lights, Light } from './city';
import { noReflect, onlyWater } from './geo';
import { G, renderShadows } from './light';
import { clamp, clamp01, damp, lerp, smooth, R, bus } from '../core/util';

export type Weather='clear'|'rain'|'storm'|'fog';
export const env={ hour:9, day:1, weather:'clear' as Weather, next:300, wet:0, rain:0, fog:0, cloud:0.25, night:0, flash:0, L:new THREE.Vector3(0,1,0), timeScale:1, lock:false, inside:0 };
export const scene=new THREE.Scene();
export const camera=new THREE.PerspectiveCamera(62,1,0.12,3200);
export const sun=new THREE.DirectionalLight(0xffffff,3);
const hemi=new THREE.HemisphereLight(0xffffff,0x888888,1);
const fog=new THREE.FogExp2(0xffffff,0.001);scene.fog=fog;
scene.add(sun,sun.target,hemi);

// hour: zenith, horizon, sun colour, sun power, ambient
const KEY:[number,number,number,number,number,number][]=[
 [0,0x060a1c,0x141a33,0x9db4ee,0.5,0.34],[4.6,0x0a0f28,0x232544,0x9db4ee,0.46,0.34],[5.9,0x34477a,0xd98d72,0xff9a62,1.3,0.5],[7.2,0x3f74b4,0xe6c3a0,0xffc48c,3.6,0.72],[9.5,0x2f6fb8,0xb9d2e2,0xffe9cc,5.0,0.82],
 [14,0x2a68b2,0xb4d0e2,0xfff2de,5.4,0.86],[17,0x386fae,0xdcc6a4,0xffdcae,4.6,0.78],[18.7,0x46608f,0xe6a478,0xffb27a,3.3,0.7],[19.8,0x2f3a66,0xbd7480,0xff9674,1.1,0.6],[20.9,0x0c1230,0x342a52,0x9db4ee,0.42,0.38],[24,0x060a1c,0x141a33,0x9db4ee,0.5,0.34]];
const cA=new THREE.Color(),cB=new THREE.Color(),grey=new THREE.Color();
const mixK=(h:number,i:number,out:THREE.Color)=>{let k=0;while(k<KEY.length-2&&KEY[k+1][0]<=h)k++;const a=KEY[k],b=KEY[k+1],t=clamp01((h-a[0])/(b[0]-a[0]));if(out)out.copy(cA.set(a[i] as number)).lerp(cB.set(b[i] as number),t);return lerp(a[i] as number,b[i] as number,t);};

const skyMat=new THREE.ShaderMaterial({side:THREE.BackSide,depthWrite:false,fog:false,uniforms:{uSkyTop:U.uSkyTop,uSkyHor:U.uSkyHor,uSunDir:U.uSunDir,uSunCol:U.uSunCol,uNight:U.uNight,uTime:U.uTime,uSurf:U.uSurf,uCloud:{value:0.3},uFlash:{value:0},uMoon:{value:new THREE.Vector3()}},
  vertexShader:'varying vec3 vD;void main(){vD=position;vec4 p=projectionMatrix*mat4(mat3(modelViewMatrix))*vec4(position,1.);gl_Position=p.xyww;}',
  fragmentShader:GLSL_NOISE+`uniform highp sampler2DArray uSurf;float cl(vec2 p){vec4 a=texture(uSurf,vec3(p*.085,10.)),b=texture(uSurf,vec3(p*.31+.2,10.));return a.x*.62+b.x*.27+b.z*.11;}varying vec3 vD;uniform vec3 uSkyTop,uSkyHor,uSunDir,uSunCol,uMoon;uniform float uNight,uTime,uCloud,uFlash;
  void main(){vec3 d=normalize(vD);float h=max(d.y,0.);vec3 c=mix(uSkyHor,uSkyTop,1.-exp(-h*3.4));c=mix(c,uSkyHor*1.12,exp(-h*22.)*.5);
   float s=max(dot(d,uSunDir),0.);c+=uSunCol*(pow(s,6.)*.2+pow(s,48.)*.38+pow(s,400.)*.8)*(1.-uNight)*(1.-uCloud*.55);c+=uSunCol*smoothstep(.99945,.9997,s)*22.*(1.-uNight)*(1.-uCloud*.85);
   if(uNight>.05){vec3 q=d*170.;vec3 iq=floor(q);float st=fract(sin(dot(iq,vec3(12.9,78.2,37.7)))*43758.5);float tw=.6+.4*sin(uTime*2.+st*90.);c+=vec3(.8,.85,1.)*step(.9965,st)*smoothstep(.55,.0,length(fract(q)-.5))*tw*uNight*smoothstep(.02,.3,h)*(1.-uCloud)*1.6;
     float m=dot(d,uMoon);c+=vec3(.9,.92,1.)*smoothstep(.9988,.9991,m)*1.7*uNight*(1.-.5*vn(d.xy*60.));c+=vec3(.35,.4,.7)*pow(max(m,0.),70.)*.4*uNight;}
   if(d.y>.01){vec2 p=d.xz/(d.y+.14)*1.1;p+=uTime*.0045;float n=cl(p);float lo=.66-uCloud*.42,cv=smoothstep(lo,lo+.2,n);
     if(cv>.002){float m2=cl(p+uSunDir.xz*.22/(uSunDir.y+.35));float lit=clamp(.62-(m2-lo)*2.2,0.,1.);float edge=1.-smoothstep(lo,lo+.12,n);vec3 sh=mix(uSkyTop*.75+uSkyHor*.35,uSkyHor*.62,.5),li=uSkyHor*.55+uSunCol*.62;vec3 cc=mix(sh,li,lit*(1.-uCloud*.62));cc+=uSunCol*pow(s,10.)*edge*.9*(1.-uNight);cc=mix(cc,uSkyTop*1.5+vec3(.025,.022,.04),uNight*.9);
     c=mix(c,cc,cv*smoothstep(.01,.16,d.y)*(.8+.18*uCloud));}}
   c+=vec3(.6,.65,.9)*uFlash;gl_FragColor=vec4(c,1.);}`});
const sky=new THREE.Mesh(new THREE.SphereGeometry(1000,32,20),skyMat);sky.frustumCulled=false;sky.renderOrder=-10;scene.add(sky);
// Tiny scene used to bake the ambient environment
const envScene=new THREE.Scene();envScene.add(new THREE.Mesh(sky.geometry,skyMat));const gm=new THREE.MeshBasicMaterial({color:0x777777});const gp=new THREE.Mesh(new THREE.CircleGeometry(900,24),gm);gp.rotation.x=-Math.PI/2;gp.position.y=-14;envScene.add(gp);
const skyl=new THREE.MeshBasicMaterial({color:0x333333}),skyw=new THREE.MeshBasicMaterial({color:0x222222});for(let i=0;i<34;i++){const a=i/34*6.283+Math.sin(i*7)*.05,r=110+40*Math.sin(i*3.1),h=14+44*Math.abs(Math.sin(i*2.7));const m=new THREE.Mesh(new THREE.BoxGeometry(18,h,18),i%4===0?skyw:skyl);m.position.set(Math.cos(a)*r,h/2-14,Math.sin(a)*r);m.rotation.y=-a;envScene.add(m);}
let pm:THREE.PMREMGenerator,envRT:THREE.WebGLRenderTarget,envKey='';

// Rain streaks
const RN=2600,rg=new THREE.InstancedBufferGeometry();rg.setAttribute('position',new THREE.BufferAttribute(new Float32Array([-.5,0,0,.5,0,0,.5,1,0,-.5,0,0,.5,1,0,-.5,1,0]),3));
{const a=new Float32Array(RN*4);for(let i=0;i<RN*4;i++)a[i]=Math.random();rg.setAttribute('aR',new THREE.InstancedBufferAttribute(a,4));rg.instanceCount=RN;}
const rainMat=new THREE.ShaderMaterial({transparent:true,depthWrite:false,uniforms:{uTime:U.uTime,uC:{value:new THREE.Vector3()},uA:{value:0},uWind:U.uWind,uCol:{value:new THREE.Color(0.7,0.8,1)}},
  vertexShader:'attribute vec4 aR;uniform float uTime,uWind;uniform vec3 uC;varying float vA;void main(){vec3 b=vec3(36.,20.,36.);vec3 o=aR.xyz*b;o.y-=uTime*(22.+aR.w*9.);o.x+=uWind*o.y*.12;vec3 p=mod(o-uC,b)-b*.5+uC;vec3 rt=vec3(viewMatrix[0][0],viewMatrix[1][0],viewMatrix[2][0]);p+=rt*position.x*.009+vec3(uWind*.12,1.,0.)*position.y*(.5+aR.w*.45);vA=position.y;gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}',
  fragmentShader:'varying float vA;uniform float uA;uniform vec3 uCol;void main(){gl_FragColor=vec4(uCol,uA*(.06+.2*vA));}'});
const rain=new THREE.Mesh(rg,rainMat);rain.frustumCulled=false;rain.renderOrder=6;scene.add(rain);noReflect.push(rain);

// Pooled point lights follow the nearest lamps and signs
let pool:THREE.PointLight[]=[],slots:(Light|null)[]=[];
export const dynLights:{x:number,y:number,z:number,c:number,i:number,r:number,t:number}[]=[];
export const headA=new THREE.SpotLight(0xfff0d0,0,55,0.5,0.6,1.3);scene.add(headA,headA.target);
/** Ten light objects always exist, so changing quality never recompiles shaders; only the first `use` are filled. */
let use=5;
export function setLightPool(n:number){use=n;if(pool.length)return;for(let i=0;i<10;i++){const l=new THREE.PointLight(0xffffff,0,18,1.6);pool.push(l);slots.push(null);scene.add(l);}}
let lt=0;
function updateLights(dt:number,p:THREE.Vector3,indoors:boolean){
  for(let i=dynLights.length-1;i>=0;i--){dynLights[i].t-=dt;if(dynLights[i].t<=0)dynLights.splice(i,1);}
  lt-=dt;if(lt<=0){lt=0.25;const c:[number,Light][]=[];for(const l of lights){if(!l.inside&&env.night<0.05)continue;const d=Math.abs(l.x-p.x)+Math.abs(l.z-p.z)+(l.inside&&!indoors?14:0);if(d<60)c.push([d,l]);}c.sort((a,b)=>a[0]-b[0]);const want=c.slice(0,use).map(q=>q[1]);
    for(let i=0;i<slots.length;i++)if(slots[i]&&!want.includes(slots[i]))slots[i]=null;for(const w of want)if(!slots.includes(w)){const k=slots.indexOf(null);if(k>=0)slots[k]=w;}}
  const nd=Math.min(dynLights.length,Math.ceil(use/2));if(nd){for(let i=0;i<nd;i++)slots[use-1-i]=null;}
  for(let i=0;i<pool.length;i++){const L=pool[i],s=slots[i];if(i>=use-nd&&i<use){const d=dynLights[use-1-i];L.position.set(d.x,d.y,d.z);L.color.set(d.c);L.intensity=d.i;L.distance=d.r;continue;}
    const t=s?s.i*(s.inside?1:env.night):0;if(s&&(L.position.x!==s.x||L.position.z!==s.z)){L.position.set(s.x,s.y,s.z);L.color.set(s.c);L.distance=s.r;L.intensity=0;}L.intensity=damp(L.intensity,t,7,dt);}
  let n=0;for(let i=0;i<pool.length;i++)if(pool[i].intensity>.01)n=i+1;G.gNL.value=n;
}
/** Planar mirror for wet roads and water. */
export const mirror={rt:null as THREE.WebGLRenderTarget,on:true,scale:0.4};void renderShadows;
const vc=new THREE.PerspectiveCamera(),mp=new THREE.Vector3(),ml=new THREE.Vector3(),pl=new THREE.Plane(),cp=new THREE.Vector4(),qq=new THREE.Vector4(),rot=new THREE.Matrix4();
export function renderMirror(r:THREE.WebGLRenderer,w:number,h:number,seaView:boolean){
  const need=mirror.on&&(env.wet>0.08||seaView)&&camera.position.y>0.1;U.uReflOn.value=need?1:0;if(!need)return;
  const W=Math.max(2,Math.floor(w*mirror.scale)),H=Math.max(2,Math.floor(h*mirror.scale));if(!mirror.rt){mirror.rt=new THREE.WebGLRenderTarget(W,H,{type:THREE.HalfFloatType});}if(mirror.rt.width!==W||mirror.rt.height!==H)mirror.rt.setSize(W,H);
  const y=0;camera.updateMatrixWorld();mp.setFromMatrixPosition(camera.matrixWorld);rot.extractRotation(camera.matrixWorld);ml.set(0,0,-1).applyMatrix4(rot);const up=new THREE.Vector3(0,1,0).applyMatrix4(rot);
  vc.position.set(mp.x,2*y-mp.y,mp.z);vc.up.set(up.x,-up.y,up.z);ml.add(mp);vc.lookAt(ml.x,2*y-ml.y,ml.z);vc.projectionMatrix.copy(camera.projectionMatrix);vc.far=camera.far;vc.updateMatrixWorld();
  U.uReflMat.value.set(.5,0,0,.5,0,.5,0,.5,0,0,.5,.5,0,0,0,1).multiply(vc.projectionMatrix).multiply(vc.matrixWorldInverse);
  pl.setFromNormalAndCoplanarPoint(new THREE.Vector3(0,1,0),new THREE.Vector3(0,y-0.05,0)).applyMatrix4(vc.matrixWorldInverse);cp.set(pl.normal.x,pl.normal.y,pl.normal.z,pl.constant);
  const e=vc.projectionMatrix.elements;qq.x=(Math.sign(cp.x)+e[8])/e[0];qq.y=(Math.sign(cp.y)+e[9])/e[5];qq.z=-1;qq.w=(1+e[10])/e[14];cp.multiplyScalar(2/cp.dot(qq));e[2]=cp.x;e[6]=cp.y;e[10]=cp.z+1-0.003;e[14]=cp.w;
  const off=seaView?noReflect:[...noReflect,...onlyWater],vis=off.map(o=>o.visible);for(const o of off)o.visible=false;U.uRefl.value=null;
  r.setRenderTarget(mirror.rt);r.clear();r.render(scene,vc);r.setRenderTarget(null);off.forEach((o,i)=>o.visible=vis[i]);U.uRefl.value=mirror.rt.texture;
}
const WX:Record<Weather,{rain:number,fog:number,cloud:number,wind:number}>={clear:{rain:0,fog:0,cloud:0.25,wind:0.25},rain:{rain:0.65,fog:0.3,cloud:0.85,wind:0.5},storm:{rain:1,fog:0.45,cloud:1,wind:1},fog:{rain:0,fog:1,cloud:0.6,wind:0.1}};
export function setWeather(w:Weather,instant=false){env.weather=w;env.next=R.r(150,320);if(instant){const t=WX[w];env.rain=t.rain;env.fog=t.fog;env.cloud=t.cloud;env.wet=t.rain>0?1:0;}}
export function updateEnv(dt:number,focus:THREE.Vector3,r:THREE.WebGLRenderer,indoors:boolean,drawDist:number){
  if(!env.lock)env.hour+=dt/60*env.timeScale; // 24 real minutes = 24 hours
  if(env.hour>=24){env.hour-=24;env.day++;bus.emit('newday');}
  env.next-=dt;if(env.next<0){const q=R();setWeather(env.weather!=='clear'?'clear':q<0.45?'clear':q<0.72?'rain':q<0.87?'storm':'fog');}
  const t=WX[env.weather];env.rain=damp(env.rain,t.rain,0.25,dt);env.fog=damp(env.fog,t.fog,0.2,dt);env.cloud=damp(env.cloud,t.cloud,0.25,dt);env.wet=env.rain>0.1?Math.min(1,env.wet+dt*0.09):Math.max(0,env.wet-dt*0.012);
  env.inside=damp(env.inside,indoors?1:0,4,dt);
  if(env.weather==='storm'&&R()<dt*0.09){env.flash=1;bus.emit('thunder');}env.flash=Math.max(0,env.flash-dt*3.2);
  const h=env.hour,a=(h-6)/12.6*Math.PI,isDay=h>5.6&&h<19.9;
  const night=env.night=1-smooth(5.4,7,h)*(1-smooth(18.4,20.2,h));
  const sd=U.uSunDir.value.set(Math.cos(a),Math.max(0.13,Math.sin(a))*0.95,0.42).normalize();
  const moon=skyMat.uniforms.uMoon.value as THREE.Vector3;moon.set(-0.45,0.62,-0.55).normalize();
  mixK(h,1,U.uSkyTop.value);mixK(h,2,U.uSkyHor.value);mixK(h,3,U.uSunCol.value);let sp=mixK(h,4,null),am=mixK(h,5,null);
  const cl=clamp01((env.cloud-0.3)/0.7);grey.setRGB(0.42,0.46,0.52).multiplyScalar(lerp(1,0.09,night));U.uSkyTop.value.lerp(grey,cl*0.8);grey.setRGB(0.62,0.66,0.7).multiplyScalar(lerp(1,0.13,night));U.uSkyHor.value.lerp(grey,cl*0.72);
  sp*=1-cl*0.72;am*=1-cl*0.12;
  U.uTime.value+=dt;U.uNight.value=Math.max(night,cl*0.42);U.uWet.value=env.wet*(1-0*env.inside);U.uRain.value=env.rain;U.uWind.value=damp(U.uWind.value,t.wind,0.3,dt);
  skyMat.uniforms.uCloud.value=env.cloud;skyMat.uniforms.uFlash.value=env.flash*0.8;
  const L=isDay?sd:moon;const dusk=isDay?clamp01(Math.min(h-5.6,19.9-h)*2.2):clamp01(Math.min(Math.abs(h-19.9),Math.abs(h+24-19.9),Math.abs(h-5.6))*2.2);
  sun.color.copy(U.uSunCol.value);sun.intensity=sp*dusk+env.flash*3;
  sun.target.position.set(0,0,0);sun.position.copy(L);sun.target.updateMatrixWorld();env.L.copy(L);G.gSunDir.value.copy(L);G.gSunFog.value.copy(U.uSunCol.value).multiplyScalar(isDay?dusk*(1-cl*.85)*(h<8.5||h>17?1:.55):.12);U.uDay.value=lerp(.055,1,1-night)*(1-cl*.35);
  hemi.color.copy(U.uSkyTop.value).lerp(U.uSkyHor.value,0.5);cA.setRGB(1,1,1).multiplyScalar((hemi.color.r+hemi.color.g+hemi.color.b)/3);hemi.color.lerp(cA,.42);hemi.groundColor.copy(U.uSkyHor.value).multiplyScalar(0.3).lerp(cB.copy(U.uSunCol.value).multiplyScalar(.36),isDay?.6*dusk:0);hemi.intensity=2.1*am*lerp(1,0.85,env.inside)*(1+1.6*night)+env.flash*2;
  fog.color.copy(U.uSkyHor.value).lerp(U.uSkyTop.value,0.22);fog.density=lerp(0.00105/Math.max(.6,drawDist/1200),0.016,env.fog*env.fog*(1-0.6*env.inside));
  waterMat.uniforms.uFogCol.value.copy(fog.color);waterMat.uniforms.uFogD.value=fog.density;
  sky.position.copy(camera.position);rain.visible=env.rain>0.03&&!indoors;rainMat.uniforms.uA.value=env.rain;rainMat.uniforms.uC.value.copy(camera.position);
  updateLights(dt,focus,indoors);
  const k=Math.floor(h*(isDay&&(h<9||h>16.5)?2:1))+'|'+Math.floor(env.cloud*2.5);if(k!==envKey){envKey=k;if(!pm){pm=new THREE.PMREMGenerator(r);const o=(pm as any)._setSize;(pm as any)._setSize=function(){o.call(this,128);};}gm.color.copy(U.uSkyHor.value).multiplyScalar(0.3).lerp(cA.copy(U.uSunCol.value).multiplyScalar(.32),isDay?.55:0);skyl.color.copy(gm.color).multiplyScalar(.8);skyw.color.copy(U.uSkyHor.value).multiplyScalar(.6);if(night>.5){skyl.color.setRGB(.03,.03,.045);skyw.color.setRGB(.85,.55,.28);}const n=pm.fromScene(envScene,0.02,1,2000);if(envRT)envRT.dispose();envRT=n;scene.environment=n.texture;}
  scene.environmentIntensity=lerp(0.62,0.5,night);
}
