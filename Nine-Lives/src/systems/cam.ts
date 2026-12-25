import * as THREE from 'three';
import { camera, env } from '../world/env';
import { W } from './ctx';
import { inp, down, pressed } from '../core/input';
import { OPT, S } from '../core/state';
import { clamp, damp, dampA, wrapA, clamp01, lerp } from '../core/util';
import { raycast, F, floorAt } from '../world/collide';
import { terrain, WATER } from '../world/terrain';
const t=new THREE.Vector3(),look=new THREE.Vector3();
export const cam={yaw:0,pitch:0.22,dist:3.4,zoom:1,idle:0,fov:62,d:3.4,px:0,py:0,pz:0,init:false,cut:null as null|{p:number[],t:number[],p2?:number[],t2?:number[],d:number,e:number,fov?:number},kick:0,photo:false,ox:0};
export function updateCam(dt:number){
  const p=W.p,sens=0.0023*OPT.sens*(p.aim?0.6:1);const v=p.car;
  if(cam.cut){const c=cam.cut;c.e+=dt;const k=clamp01(c.e/c.d),e=k*k*(3-2*k),L=(a:number[],b?:number[])=>b?a.map((q,i)=>lerp(q,b[i],e)):a;const a=L(c.p,c.p2),b=L(c.t,c.t2);camera.position.set(a[0],Math.max(a[1],terrain(a[0],a[2])+0.25),a[2]);camera.lookAt(b[0],b[1],b[2]);const f=c.fov||42;if(camera.fov!==f){camera.fov=f;camera.updateProjectionMatrix();}cam.init=false;return;}
  if(S.mode==='play'||cam.photo){cam.yaw-=inp.mx*sens;cam.pitch=clamp(cam.pitch+inp.my*sens*(OPT.invert?-1:1),-1.15,1.35);if(Math.abs(inp.mx)+Math.abs(inp.my)>0.5)cam.idle=0;else cam.idle+=dt;if(pressed('camera'))cam.zoom=cam.zoom>1.4?0.75:cam.zoom>0.9?1.6:1;}
  if(v&&cam.idle>0.9&&v.speed>3){const back=v.f<-2?Math.PI:0;cam.yaw=dampA(cam.yaw,v.ry+back,clamp(v.speed*0.16,0.6,3.2),dt);cam.pitch=damp(cam.pitch,0.2,1.6,dt);}
  else if(!v&&inp.pad&&cam.idle>1.6&&p.moved>2&&!p.aim)cam.yaw=dampA(cam.yaw,p.yaw,0.9,dt);
  const inside=!!W.interior&&!v,aim=p.aim&&!v;const sp=v?v.speed:p.moved;
  const want=(v?(v.d.kind==='bike'?5:6.4+v.d.L*0.22)+clamp(sp*0.035,0,2):aim?1.75:inside?2.7:3.5+clamp(sp*0.07,0,0.9))*(aim?1:cam.zoom);
  const h=v?1.25+v.d.H*0.35:p.climb?0.55:p.crouch?0.5:0.78;
  const k=v?22:p.ground?16:11;const gx=p.pos.x,gy=(v?v.y:p.y)+h,gz=p.pos.z;
  if(!cam.init||Math.hypot(cam.px-gx,cam.pz-gz)>14){cam.px=gx;cam.py=gy;cam.pz=gz;cam.init=true;cam.d=want;}
  cam.px=v?gx:damp(cam.px,gx,28,dt);cam.pz=v?gz:damp(cam.pz,gz,28,dt);cam.py=damp(cam.py,gy,k*0.8,dt);
  const cp=Math.cos(cam.pitch),fx=Math.sin(cam.yaw)*cp,fz=Math.cos(cam.yaw)*cp,fy=-Math.sin(cam.pitch);cam.ox=damp(cam.ox,aim?0.55:0.0,10,dt);const rx=-Math.cos(cam.yaw)*cam.ox,rz=Math.sin(cam.yaw)*cam.ox;
  let ox=cam.px+rx,oz=cam.pz+rz;if(cam.ox>0.02){const l=Math.hypot(rx,rz)||1,q=raycast(cam.px,cam.py,cam.pz,rx/l,0,rz/l,l+0.2,F.THIN|F.PIPE,false);if(q<l+0.2){const s=Math.max(0,q-0.2)/l;ox=cam.px+rx*s;oz=cam.pz+rz*s;}}
  // Pull in when something blocks the view: whiskers either side avoid sudden pops
  let d=want;const cast=(a:number,b:number)=>{const X=fx+a*Math.cos(cam.yaw),Z=fz-a*Math.sin(cam.yaw),Y=fy+b,l=Math.hypot(X,Y,Z);return raycast(ox,cam.py+(aim?0.12:0),oz,-X/l,-Y/l,-Z/l,want+0.3,F.THIN|F.PIPE|F.GLASS*(inside?0:1));};
  const c0=cast(0,0);if(c0<want+0.3)d=Math.min(d,c0-0.22);for(const [a,b] of [[0.07,0],[-0.07,0],[0,0.06]]){const c=cast(a,b);if(c<want)d=Math.min(d,Math.max(c0<Infinity?c0-0.22:c-0.1,c-0.12));}d=Math.max(0.55,d);
  cam.d=d<cam.d?damp(cam.d,d,30,dt):damp(cam.d,d,5,dt);
  let x=ox-fx*cam.d,y=cam.py+(aim?0.12:0)-fy*cam.d,z=oz-fz*cam.d;const g=Math.max(terrain(x,z)+0.18,WATER+0.25);if(y<g)y=g;
  W.shake=Math.max(0,W.shake-dt*1.7);const s=W.shake*W.shake*OPT.shake*0.35,q=W.time*38;x+=Math.sin(q)*s;y+=Math.sin(q*1.3+1)*s;z+=Math.cos(q*0.9+2)*s;
  camera.position.set(x,y,z);look.set(ox+fx*8,cam.py+(aim?0.12:0)+fy*8,oz+fz*8);camera.lookAt(look);if(s>0)camera.rotateZ(Math.sin(q*0.7)*s*0.12);
  const zo=p.def.abil==='zoomies'&&p.abilT>0?10:0;const fv=OPT.fov+(aim?-14:0)+(v?clamp(sp*0.32,0,16)+(v.boost>0?7:0):p.sprint?5:0)+zo;cam.fov=damp(cam.fov,fv,7,dt);if(Math.abs(camera.fov-cam.fov)>0.02){camera.fov=cam.fov;camera.updateProjectionMatrix();}
  p.a.root.visible=v?true:cam.d>0.8;W.camYaw=cam.yaw;W.camPitch=cam.pitch;void t;void floorAt;void env;void down;void wrapA;
}
