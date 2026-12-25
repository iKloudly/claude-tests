import * as THREE from 'three';
import { X, Z, NG, vE, hE, nodeExists, districtAt, D, roadDist } from '../world/terrain';
import { parking, props, signals, Park } from '../world/city';
import { Vehicle, vehicles } from '../entities/vehicle';
import { TRAFFIC } from '../data/vehicles';
import { W } from './ctx';
import { bus, clamp, dist2, hash2, R, wrapA } from '../core/util';
import { los } from '../world/collide';
import { terrain } from '../world/terrain';
import { scene, env, camera } from '../world/env';
import { snd } from './audio';
import { Npc, makePed } from '../entities/npc';
import { S, OPT } from '../core/state';

const LANE=2.5;export const DIRS=[[0,1],[1,0],[0,-1],[-1,0]];
export const edge=(i:number,j:number,d:number)=>{const [dx,dz]=DIRS[d],ni=i+dx,nj=j+dz;if(ni<0||nj<0||ni>=NG||nj>=NG)return false;return dx?(dx>0?hE[i][j]:hE[ni][j]):(dz>0?vE[i][j]:vE[i][nj]);};
export const nodeOf=(x:number,z:number)=>{let b=1e9,r=[0,0];for(let i=0;i<NG;i++)for(let j=0;j<NG;j++){if(!nodeExists(i,j))continue;const d=dist2(X[i],Z[j],x,z);if(d<b){b=d;r=[i,j];}}return r as [number,number];};
/** Shortest road route between two nodes (Dijkstra over the grid). */
export function route(a:[number,number],b:[number,number]):[number,number][]{
  const n=NG*NG,dist=new Float64Array(n).fill(1e9),prev=new Int16Array(n).fill(-1),done=new Uint8Array(n),s=a[0]*NG+a[1],t=b[0]*NG+b[1];dist[s]=0;
  for(let k=0;k<n;k++){let u=-1,m=1e9;for(let q=0;q<n;q++)if(!done[q]&&dist[q]<m){m=dist[q];u=q;}if(u<0||u===t)break;done[u]=1;const i=u/NG|0,j=u%NG;for(let d=0;d<4;d++)if(edge(i,j,d)){const ni=i+DIRS[d][0],nj=j+DIRS[d][1],w=dist[u]+Math.abs(X[ni]-X[i])+Math.abs(Z[nj]-Z[j]);if(w<dist[ni*NG+nj]){dist[ni*NG+nj]=w;prev[ni*NG+nj]=u;}}}
  const r:[number,number][]=[];if(dist[t]>=1e9)return r;for(let u=t;u>=0;u=prev[u])r.unshift([u/NG|0,u%NG]);return r;}
/** Points for GPS lines, from any position to any position along roads. */
export function gps(x0:number,z0:number,x1:number,z1:number):{x:number,z:number}[]{const a=nodeOf(x0,z0),b=nodeOf(x1,z1),r=route(a,b).map(([i,j])=>({x:X[i],z:Z[j]}));
  const pr=(x:number,z:number)=>{let b2=1e9,q={x,z};for(let i=0;i<NG;i++)for(let j=0;j<NG;j++)for(const d of [0,1])if(edge(i,j,d)){const ax=X[i],az=Z[j],bx=X[i+DIRS[d][0]],bz=Z[j+DIRS[d][1]];const px=clamp(x,Math.min(ax,bx),Math.max(ax,bx)),pz=clamp(z,Math.min(az,bz),Math.max(az,bz)),dd=dist2(px,pz,x,z);if(dd<b2){b2=dd;q={x:px,z:pz};}}return q;};
  const s=pr(x0,z0),e=pr(x1,z1);if(r.length>1&&dist2(s.x,s.z,r[1].x,r[1].z)<dist2(r[0].x,r[0].z,r[1].x,r[1].z)+1)r.shift();if(r.length>1&&dist2(e.x,e.z,r[r.length-2].x,r[r.length-2].z)<dist2(r[r.length-1].x,r[r.length-1].z,r[r.length-2].x,r[r.length-2].z)+1)r.pop();
  if(dist2(s.x,s.z,e.x,e.z)<70&&(Math.abs(s.x-e.x)<1||Math.abs(s.z-e.z)<1))return[s,e,{x:x1,z:z1}];return[s,...r,e,{x:x1,z:z1}];}
/** 0 green, 1 amber, 2 red. axis: 0 = traffic along z, 1 = along x. */
export function lightAt(i:number,j:number,axis:number){if(!signals.has(i*NG+j))return 0;const t=(W.time+hash2(i,j)*18)%18,q=axis?(t+9)%18:t;return q<7?0:q<8.6?1:2;}
export interface AI{ mode:'cruise'|'chase'|'goto'|'race'|'flee'|'wait'; i:number;j:number;d:number; pts:{x:number,z:number,v?:number}[]; want:number; wait:number; stuck:number; rev:number; tgt?:any; path?:{x:number,z:number}[]; pi?:number; stopAt?:{x:number,z:number,i:number,j:number,a:number}|null; angry:number; skill:number; t:number; loop?:boolean; done?:boolean; off?:number }
const right=(d:number)=>[-DIRS[d][1],DIRS[d][0]];
function segment(ai:AI){const [dx,dz]=DIRS[ai.d],[rx,rz]=right(ai.d),i=ai.i,j=ai.j,ni=i+dx,nj=j+dz,L=dx?Math.abs(X[ni]-X[i]):Math.abs(Z[nj]-Z[j]);for(let t=16;t<L-12;t+=9)ai.pts.push({x:X[i]+dx*t+rx*LANE,z:Z[j]+dz*t+rz*LANE});ai.pts.push({x:X[ni]-dx*11.5+rx*LANE,z:Z[nj]-dz*11.5+rz*LANE});ai.stopAt={x:X[ni]-dx*12+rx*LANE,z:Z[nj]-dz*12+rz*LANE,i:ni,j:nj,a:dx?1:0};ai.i=ni;ai.j=nj;}
function turn(ai:AI){const o:number[]=[];for(let d=0;d<4;d++)if((d+2)%4!==ai.d&&edge(ai.i,ai.j,d))o.push(d);let nd:number;if(!o.length){nd=(ai.d+2)%4;}else nd=o.includes(ai.d)&&R()<0.55?ai.d:R.pick(o);
  const [dx,dz]=DIRS[ai.d],[rx,rz]=right(ai.d),[ex,ez]=DIRS[nd],[sx,sz]=right(nd),cx=X[ai.i],cz=Z[ai.j];const a={x:cx-dx*8+rx*LANE,z:cz-dz*8+rz*LANE},b={x:cx+ex*9+sx*LANE,z:cz+ez*9+sz*LANE};const c=nd===ai.d?{x:(a.x+b.x)/2,z:(a.z+b.z)/2}:dx?{x:cx+sx*LANE,z:cz+rz*LANE}:{x:cx+rx*LANE,z:cz+sz*LANE};
  for(let k=1;k<=5;k++){const t=k/5,u=1-t;ai.pts.push({x:u*u*a.x+2*u*t*c.x+t*t*b.x,z:u*u*a.z+2*u*t*c.z+t*t*b.z,v:nd===ai.d?undefined:5.5});}ai.d=nd;segment(ai);}
export const newAI=(o:Partial<AI>={}):AI=>({mode:'cruise',i:0,j:0,d:0,pts:[],want:R.r(9.5,12.5),wait:0,stuck:0,rev:0,angry:0,skill:1,t:0,...o});
export function drivePath(v:Vehicle,pts:{x:number,z:number}[],want:number,o:Partial<AI>={}){v.ai=newAI({mode:'race',path:pts,pi:0,want,...o});v.parked=false;return v.ai;}
/** Steer a vehicle along its queue of points with obstacle and signal awareness. */
export function aiDrive(v:Vehicle,dt:number){
  const ai:AI=v.ai;if(!ai||v.dead)return;ai.t+=dt;let tx=v.x,tz=v.z,want=ai.want;const sp=v.speed;
  if(v.brk>0){v.brk-=dt;v.thr=v.f>0.5?-1:0;return;}
  if(ai.mode==='cruise'){
    while(ai.pts.length&&(dist2(ai.pts[0].x,ai.pts[0].z,v.x,v.z)<3.2+sp*0.16||((ai.pts[0].x-v.x)*v.fx+(ai.pts[0].z-v.z)*v.fz<-0.5&&dist2(ai.pts[0].x,ai.pts[0].z,v.x,v.z)<9)))ai.pts.shift();
    if(ai.pts.length<3)turn(ai);const look=3.5+sp*0.4;let q=ai.pts[0];for(const p of ai.pts){q=p;if(dist2(p.x,p.z,v.x,v.z)>look)break;}tx=q.x;tz=q.z;for(let k=0;k<Math.min(4,ai.pts.length);k++)if(ai.pts[k].v&&dist2(ai.pts[k].x,ai.pts[k].z,v.x,v.z)<14)want=Math.min(want,ai.pts[k].v);
    const s=ai.stopAt;if(s){const al=(s.x-v.x)*v.fx+(s.z-v.z)*v.fz,la=Math.abs((s.x-v.x)*v.fz-(s.z-v.z)*v.fx);const st=lightAt(s.i,s.j,s.a);if(al>-1&&al<26&&la<4&&(st===2||st===1&&al>7)&&ai.angry<8)want=Math.min(want,Math.max(0,(al-1.5)*0.65));}
    if(districtAt(v.x,v.z)===D.MANGROVE)want*=0.8;
  }else if(ai.mode==='race'||ai.mode==='goto'){const P=ai.path;if(!P||ai.pi>=P.length){if(ai.loop)ai.pi=0;else{ai.done=true;v.thr=v.f>1?-1:0;v.hb=true;return;}}const q=P[ai.pi];if(dist2(q.x,q.z,v.x,v.z)<(ai.mode==='race'?8+sp*0.12:5)){ai.pi++;}tx=q.x;tz=q.z;const nx=P[ai.pi+1];if(nx){const d=dist2(q.x,q.z,v.x,v.z),a=Math.abs(wrapA(Math.atan2(nx.x-q.x,nx.z-q.z)-Math.atan2(q.x-v.x,q.z-v.z)));if(a>0.4)want=Math.min(want,Math.max(9.5+ai.skill*2,(d-6)*0.9+9));}}
  else if(ai.mode==='chase'||ai.mode==='flee'){const t=ai.tgt?.pos||ai.tgt,d=dist2(t.x,t.z,v.x,v.z);ai.wait-=dt;
    if(d<46&&los(v.x,v.y+1,v.z,t.x,(t.y||0)+1,t.z)){const l=clamp(d/24,0,1)*0.8;tx=t.x+(t.vx||0)*l;tz=t.z+(t.vz||0)*l;want=Math.min(v.d.top,(t.car||t.d?Math.hypot(t.vx,t.vz):0)+9+d*0.35);ai.path=null;ai.wait=0;if(!W.p.car&&d<13)want=4;}
    else{if(!ai.path||ai.wait<=0){ai.wait=1.6+R();const g=gps(v.x,v.z,t.x,t.z);ai.path=g;ai.pi=1;}const P=ai.path;while(ai.pi<P.length-1&&dist2(P[ai.pi].x,P[ai.pi].z,v.x,v.z)<9+sp*0.2)ai.pi++;tx=P[ai.pi].x;tz=P[ai.pi].z;want=v.d.top*(d>60?0.95:0.8);const nx=P[ai.pi+1];if(nx){const dd=dist2(tx,tz,v.x,v.z),a=Math.abs(wrapA(Math.atan2(nx.x-tx,nx.z-tz)-Math.atan2(tx-v.x,tz-v.z)));if(a>0.5)want=Math.min(want,Math.max(11,dd*0.8));}}}
  else{v.thr=v.f>0.5?-1:0;v.hb=true;return;}
  v.hb=false;
  // Obstacles ahead
  const agg=ai.mode!=='cruise';let block=false;const rng=agg?6+sp*0.5:5+sp*1.05;
  for(const o of vehicles){if(o===v)continue;const dx=o.x-v.x,dz=o.z-v.z;if(Math.abs(dx)>30||Math.abs(dz)>30)continue;const al=dx*v.fx+dz*v.fz-v.d.L/2-o.d.L*0.42,la=dx*v.fz-dz*v.fx;if(al<-1.5||al>rng||Math.abs(la)>(v.d.W+o.d.W)/2+0.25)continue;if(o===ai.tgt?.car)continue;
    if(agg){const sd=la>0?-1:1;tx+=v.fz*sd*3.4;tz+=-v.fx*sd*3.4;if(al<5&&sp>8)want=Math.min(want,sp*0.8);}else{const of=o.vx*v.fx+o.vz*v.fz;want=Math.min(want,Math.max(0,of+(al-2.6)*0.7));if(want<1)block=true;}}
  if(!agg){const chk=(x:number,z:number,y:number)=>{const dx=x-v.x,dz=z-v.z,al=dx*v.fx+dz*v.fz-v.d.L/2,la=Math.abs(dx*v.fz-dz*v.fx);if(al>-0.5&&al<rng&&la<v.d.W/2+0.55&&Math.abs(y-v.y)<1.6){want=Math.min(want,Math.max(0,(al-1.8)*0.8));if(want<1)block=true;}};if(!W.p.car&&W.p.koT<=0)chk(W.p.x,W.p.z,W.p.y);for(const n of W.npcs)if(n.state!=='ko'&&n.state!=='ride'&&Math.abs(n.x-v.x)<26&&Math.abs(n.z-v.z)<26)chk(n.x,n.z,n.y);}
  if(block){ai.angry+=dt;if(ai.angry>2.2&&R()<dt*0.7)snd.horn(v,v.d.kind==='bike'?1.5:R.r(0.85,1.15));}else ai.angry=Math.max(0,ai.angry-dt*2);
  // Stuck recovery
  if(ai.rev>0){ai.rev-=dt;v.thr=-1;v.steer=-v.steer||0.6;return;}
  if(sp<0.7&&want>3){ai.stuck+=dt;if(ai.stuck>(agg?1.1:2.6)){ai.stuck=0;ai.rev=1.1;v.steer=R()<0.5?1:-1;}}else ai.stuck=Math.max(0,ai.stuck-dt);
  const da=wrapA(Math.atan2(tx-v.x,tz-v.z)-v.ry);const tgt=clamp(da*2.3/Math.max(0.5,1-sp*0.012),-1,1);v.steer+=clamp(tgt-v.steer,-dt*6,dt*6);if(Math.abs(da)>1.2)want=Math.min(want,agg?9:4);
  const e=want-v.f;v.thr=e>0.4?clamp(e*0.35,0.12,1):e<-0.8?clamp(e*0.3,-1,0):0;if(want<0.4&&v.f<1.4){v.thr=0;v.hb=true;}
}
/* ---------- population ---------- */
export const traffic={max:18,parked:18,on:true};let tt=0;const parkedV=new Map<Park,Vehicle>();
export function spawnTraffic(x:number,z:number,ry:number,type?:string){const v=new Vehicle(type||R.pick(TRAFFIC),x,z,ry);const n=makePed(x,z);n.role='driver';seat(n,v);return v;}
export function seat(n:Npc,v:Vehicle){n.car=v;v.driver=n;n.set('ride');v.g.add(n.a.root);n.a.root.position.set(v.d.seat[0],v.d.seat[1]-0.2,v.d.seat[2]);n.a.root.rotation.set(0,0,0);n.s.seat=1;n.s.sit=1;for(let k=0;k<30;k++)n.a.update(0.05,n.s);}
export function unseat(n:Npc,side=1){const v=n.car;if(!v)return;n.car=null;if(v.driver===n)v.driver=null;scene.add(n.a.root);n.a.root.scale.setScalar(n.a.shape.s);n.x=v.x+v.fz*side*(v.d.W/2+0.6);n.z=v.z-v.fx*side*(v.d.W/2+0.6);n.y=v.y;n.s.seat=0;n.s.sit=0;n.home={x:n.x,z:n.z,y:n.y,yaw:n.yaw};}
export function updateTraffic(dt:number){
  const p=W.p.pos;tt-=dt;
  for(const v of vehicles)if(v.ai&&v.driver&&!v.driver.isPlayer)aiDrive(v,dt);
  if(tt>0)return;const fill=W.fill>0;tt=fill?0.12:0.4;let moving=0;
  for(const v of [...vehicles]){const d=dist2(v.x,v.z,p.x,p.z);if(v.own||v.mission||v===W.p.lastCar&&d<160)continue;if(v.ai?.mode==='cruise'){if(d>190){if(v.driver?.remove)v.driver.remove();v.remove();continue;}moving++;}
    else if(!v.driver&&!v.parked&&d>120||v.dead&&d>90||v.ai?.mode==='chase'&&d>175){if(v.driver?.remove)v.driver.remove();v.remove();}}
  for(const [k,v] of parkedV){const d=dist2(v.x,v.z,p.x,p.z);if(!vehicles.includes(v)){parkedV.delete(k);continue;}if(v.driver||!v.parked||v.own){if(d>40)parkedV.delete(k);continue;}if(d>150){v.remove();parkedV.delete(k);}}
  if(!traffic.on)return;
  const h=env.hour,busy=h>6.5&&h<20?1:h<1||h>=20?0.7:0.35;const dd=districtAt(p.x,p.z);const want=traffic.max*busy*(dd===D.MANGROVE?0.25:dd===D.HEIGHTS?0.6:1);
  for(let k=0;k<6&&moving<want;k++){const a=R()*6.28,r=R.r(fill?20:60,fill?110:150),[i,j]=nodeOf(p.x+Math.cos(a)*r,p.z+Math.sin(a)*r);const ds=[0,1,2,3].filter(d=>edge(i,j,d));if(!ds.length)continue;const d=R.pick(ds),ai=newAI({i,j,d});segment(ai);const q=R.i(0,Math.max(0,ai.pts.length-4)),s=ai.pts[q],[dx,dz]=DIRS[d];const sd=dist2(s.x,s.z,p.x,p.z);if(sd<(fill?16:50)||sd>185)continue;const e=camera.matrixWorld.elements,front=(s.x-camera.position.x)*-e[8]+(s.z-camera.position.z)*-e[10]>0;if(!fill&&front&&sd<100&&los(camera.position.x,camera.position.y,camera.position.z,s.x,terrain(s.x,s.z)+1,s.z))continue;if(vehicles.some(v=>dist2(v.x,v.z,s.x,s.z)<11))continue;
    ai.pts.splice(0,q+1);const v=spawnTraffic(s.x,s.z,Math.atan2(dx,dz));v.ai=ai;v.vx=dx*7;v.vz=dz*7;moving++;}
  let pk=0;for(const v of parkedV.values())if(v.parked)pk++;
  if(pk<traffic.parked)for(let k=0;k<24;k++){const q=parking[Math.floor(R()*parking.length)],d=dist2(q.x,q.z,p.x,p.z);if(d>120||d<(fill?7:30)||parkedV.has(q)||vehicles.some(v=>dist2(v.x,v.z,q.x,q.z)<5.6))continue;if(!fill&&d<75&&los(camera.position.x,camera.position.y,camera.position.z,q.x,terrain(q.x,q.z)+1,q.z)){const e=camera.matrixWorld.elements;if((q.x-camera.position.x)*-e[8]+(q.z-camera.position.z)*-e[10]>0)continue;}const t=districtAt(q.x,q.z)===D.NEON||q.type?R.pick(['sports','muscle','compact','bike']):R.pick(['compact','van','muscle','compact','bike','taxi']);const v=new Vehicle(q.type||t,q.x,q.z,q.ry);v.parked=true;parkedV.set(q,v);if(++pk>=traffic.parked)break;}
}
/* Signal lamps */
const lampM=new THREE.InstancedMesh(new THREE.SphereGeometry(0.11,8,6),new THREE.MeshBasicMaterial(),260);lampM.frustumCulled=false;lampM.instanceColor=new THREE.InstancedBufferAttribute(new Float32Array(780),3);const sigs=()=>props.filter(p=>p.t==='signal');let sl:any[]=null;const mt=new THREE.Matrix4(),cc=[new THREE.Color(0.2,3.2,0.9),new THREE.Color(3.4,1.9,0.2),new THREE.Color(3.6,0.2,0.2)];
export function updateSignals(){if(!sl){sl=sigs();scene.add(lampM);}const p=W.p.pos;let n=0;for(const s of sl){if(!s.on||Math.abs(s.x-p.x)>170||Math.abs(s.z-p.z)>170||n>250)continue;const i=s.c/NG|0,j=s.c%NG,ax=Math.abs(Math.sin(s.ry))>0.5?0:1,st=lightAt(i,j,ax),c=Math.cos(s.ry),sn=Math.sin(s.ry);for(const [lx,ly,lz] of [[-0.18,3.1+(st-1)*0.27,0],[-0.18,4.75+(st-1)*0.3,-3.3]]){mt.makeTranslation(s.x+lx*c+lz*sn,s.y+ly,s.z-lx*sn+lz*c);lampM.setMatrixAt(n,mt);lampM.setColorAt(n,cc[st]);n++;}}lampM.count=n;lampM.instanceMatrix.needsUpdate=true;lampM.instanceColor.needsUpdate=true;}
