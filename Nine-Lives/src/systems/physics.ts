/** Rapier world for everything that tumbles: knocked-over props, debris and ragdoll tosses. */
import * as THREE from 'three';
import { caster } from '../world/light';
import RAPIER from '@dimforge/rapier3d-compat';
import { boxes, query } from '../world/collide';
import { base, HALF } from '../world/terrain';
import { TYPES, propGeo, lift, propGroup } from '../world/props';
import { Prop } from '../world/city';
import { propMat, leafMat } from '../world/materials';
import { bus } from '../core/util';

let W:RAPIER.World;
export interface Dyn{ b:RAPIER.RigidBody; m:THREE.Object3D; life:number; t:string; v:number; hitDone:boolean; src?:Prop; own?:boolean; gone?:boolean }
export const dyn:Dyn[]=[];
const statics=new Map<number,RAPIER.Collider>();
const kin:{b:RAPIER.RigidBody,o:any}[]=[];
export async function initPhysics(){
  await RAPIER.init();W=new RAPIER.World({x:0,y:-18,z:0});
  const n=150,h=new Float32Array((n+1)*(n+1));for(let i=0;i<=n;i++)for(let j=0;j<=n;j++)h[i*(n+1)+j]=base(-HALF+i*10,-HALF+j*10)+0.12; // column-major: x columns, z rows
  W.createCollider(RAPIER.ColliderDesc.heightfield(n,n,h,{x:HALF*2,y:1,z:HALF*2}));
  if(!import.meta.env.PROD)(window as any).__W=W;
}
/** Rapier only knows about static boxes around the player; they stream in and out. */
let sx=1e9,sz=1e9;
function syncStatics(x:number,z:number){
  if(Math.hypot(x-sx,z-sz)<14)return;sx=x;sz=z;const q=query(x-42,z-42,x+42,z+42),keep=new Set<number>();
  for(const b of q){if(b.y1-b.y0>150)continue;keep.add(b.id);if(!statics.has(b.id)){const c=RAPIER.ColliderDesc.cuboid((b.x1-b.x0)/2,(b.y1-b.y0)/2,(b.z1-b.z0)/2).setTranslation((b.x0+b.x1)/2,(b.y0+b.y1)/2,(b.z0+b.z1)/2).setFriction(0.7);statics.set(b.id,W.createCollider(c));}}
  for(const [id,c] of statics)if(!keep.has(id)||boxes[id].off){W.removeCollider(c,false);statics.delete(id);}
}
export function dropStatic(id:number){const c=statics.get(id);if(c){W.removeCollider(c,false);statics.delete(id);}}
const v3=(x:number,y:number,z:number)=>({x,y,z});
/** Turn a placed prop into a live body and shove it. */
export function knock(p:Prop,ix:number,iy:number,iz:number):Dyn{
  if(!p.on)return null;const T=TYPES[p.t];if(!T?.dyn)return null;p.on=false;if(p.box)p.box.off=true;
  const d=spawn(p.t,p.x,p.y+lift(p.t,p.s),p.z,{ry:p.ry,s:p.s,c:p.c,vx:ix,vy:iy,vz:iz});d.src=p;d.v=T.dyn.v;bus.emit('knock',{p,v:T.dyn.v,x:p.x,y:p.y,z:p.z});return d;
}
export function spawn(t:string,x:number,y:number,z:number,o:{ry?:number,s?:number,c?:number,vx?:number,vy?:number,vz?:number,life?:number,mesh?:THREE.Object3D,h?:[number,number,number],m?:number}={}):Dyn{
  if(dyn.length>90)kill(dyn[0]);
  const T=TYPES[t]?.dyn||{m:o.m||4,h:o.h,v:0,r:false} as any,s=o.s||1,h=o.h||T.h;
  const b=W.createRigidBody(RAPIER.RigidBodyDesc.dynamic().setTranslation(x,y,z).setRotation(new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0,1,0),o.ry||0)).setLinvel(o.vx||0,o.vy||0,o.vz||0).setAngvel(v3((Math.random()-0.5)*7,(Math.random()-0.5)*5,(Math.random()-0.5)*7)).setAngularDamping(0.6).setLinearDamping(0.12));
  const c=T.r?RAPIER.ColliderDesc.cylinder(h[1]*s,h[0]*s):RAPIER.ColliderDesc.cuboid(h[0]*s,h[1]*s,h[2]*s);
  W.createCollider(c.setMass(o.m||T.m).setFriction(0.6).setRestitution(t==='yarn'||t==='tire'?0.55:0.2),b);
  let m=o.mesh,own=false;if(!m){const g=propGeo(t);const ms=new THREE.Mesh(g,TYPES[t].leaf?leafMat:o.c&&o.c!==0xffffff?tint(o.c):propMat);caster(ms);ms.receiveShadow=true;ms.scale.setScalar(s);m=ms;own=true;propGroup.add(m);}
  const d:Dyn={b,m,life:o.life??26,t,v:0,hitDone:false,own};dyn.push(d);return d;
}
const tints=new Map<number,THREE.Material>();
function tint(c:number){let m=tints.get(c);if(!m){m=propMat.clone();m.onBeforeCompile=propMat.onBeforeCompile;(m as any).color.set(c);tints.set(c,m);}return m;}
export function kill(d:Dyn){const i=dyn.indexOf(d);if(i<0)return;dyn.splice(i,1);d.gone=true;W.removeRigidBody(d.b);if(d.own)propGroup.remove(d.m);}
export function push(d:Dyn,x:number,y:number,z:number){const m=d.b.mass();d.b.applyImpulse(v3(x*m,y*m,z*m),true);}
export function blast(x:number,y:number,z:number,r:number,f:number){for(const d of dyn){const p=d.b.translation(),dx=p.x-x,dy=p.y-y+0.5,dz=p.z-z,l=Math.hypot(dx,dy,dz)||1;if(l<r){const k=f*(1-l/r)/l;push(d,dx*k,dy*k+f*0.4*(1-l/r),dz*k);}}}
/** Kinematic pushers (cars, the player) registered per frame by slot. */
export function kinematic(o:{x:number,y:number,z:number,ry:number},h:[number,number,number]){const b=W.createRigidBody(RAPIER.RigidBodyDesc.kinematicPositionBased().setTranslation(o.x,o.y,o.z));W.createCollider(RAPIER.ColliderDesc.cuboid(...h),b);const k={b,o};kin.push(k);return k;}
export function dropKinematic(k:any){const i=kin.indexOf(k);if(i>=0){kin.splice(i,1);W.removeRigidBody(k.b);}}
const q=new THREE.Quaternion(),up=new THREE.Vector3(0,1,0);
let acc=0;
export function stepPhysics(dt:number,x:number,z:number){
  syncStatics(x,z);
  for(const k of kin){k.b.setNextKinematicTranslation(v3(k.o.x,k.o.y,k.o.z));q.setFromAxisAngle(up,k.o.ry);k.b.setNextKinematicRotation(q);}
  acc=Math.min(acc+dt,0.05);while(acc>=1/60){W.step();acc-=1/60;}
  for(let i=dyn.length-1;i>=0;i--){const d=dyn[i],p=d.b.translation(),r=d.b.rotation();d.m.position.set(p.x,p.y,p.z);d.m.quaternion.set(r.x,r.y,r.z,r.w);
    if(!d.hitDone){const v=d.b.linvel();if(d.b.isSleeping()||Math.hypot(v.x,v.y,v.z)<0.4){d.hitDone=true;}}
    d.life-=dt;if(d.life<=0||p.y<-12||Math.hypot(p.x-x,p.z-z)>110)kill(d);}
}
export const physStats=()=>({dyn:dyn.length,statics:statics.size,kin:kin.length});
