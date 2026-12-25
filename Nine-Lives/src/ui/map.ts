import { X, Z, NG, vE, hE, D, districtAt, surface, S as SF, HALF, QUAY, DNAME, isWater, base, WATER } from '../world/terrain';
import { chunks, interiors, pois, landmarks, sardines } from '../world/city';
import { W } from '../systems/ctx';
import { S } from '../core/state';
import { gps } from '../systems/traffic';
import { vehicles } from '../entities/vehicle';
import { clamp, dist2 } from '../core/util';
import { ICON, path } from './icons';
import { perk } from '../core/state';
const N=1500;export const mapCv=document.createElement('canvas');mapCv.width=mapCv.height=N;
export function paintMap(){const c=mapCv.getContext('2d'),im=c.createImageData(N/4,N/4),n=N/4;for(let i=0;i<n;i++)for(let j=0;j<n;j++){const x=i*4-HALF+2,z=j*4-HALF+2,s=surface(x,z),w=isWater(x,z);let k=w||s===SF.SEABED?(districtAt(x,z)===D.MANGROVE?[58,88,88]:[50,92,120]):s===SF.SAND?[196,182,150]:s===SF.GRASS?[104,132,96]:s===SF.DIRT?[106,116,86]:districtAt(x,z)===D.NEON?[142,132,146]:districtAt(x,z)===D.DOWNTOWN?[122,126,140]:districtAt(x,z)===D.DOCKS?[128,126,124]:[140,130,122];im.data.set([k[0],k[1],k[2],255],(j*n+i)*4);}
  const t=document.createElement('canvas');t.width=t.height=n;t.getContext('2d').putImageData(im,0,0);c.imageSmoothingEnabled=true;c.drawImage(t,0,0,N,N);
  for(const ch of chunks)for(const s of ch.solids)if(s.big&&s.y1-Math.max(0,s.y0)>1.5){const h=s.y1;c.fillStyle=h>40?'#6d7484':h>14?'#7e8593':'#90949d';if(s.k===10)c.fillStyle='#6d8f62';c.fillRect(s.x0+HALF,s.z0+HALF,s.x1-s.x0,s.z1-s.z0);}
  c.lineCap='round';for(const [w,col] of [[15,'#3c4350'],[11,'#d9d4c8']] as any){c.lineWidth=w;c.strokeStyle=col;c.beginPath();for(let i=0;i<NG;i++)for(let j=0;j<NG;j++){if(vE[i][j]&&j<NG-1){c.moveTo(X[i]+HALF,Z[j]+HALF);c.lineTo(X[i]+HALF,Z[j+1]+HALF);}if(hE[i][j]&&i<NG-1){c.moveTo(X[i]+HALF,Z[j]+HALF);c.lineTo(X[i+1]+HALF,Z[j]+HALF);}}c.stroke();}
  for(const i of interiors){c.fillStyle='#c98a5e';c.fillRect(i.x0+HALF,i.z0+HALF,i.x1-i.x0,i.z1-i.z0);}}
export interface Blip{x:number,z:number,c:string,i:string,n?:string,big?:boolean,edge?:boolean}
export const nav={wp:null as {x:number,z:number}|null,goal:null as {x:number,z:number}|null,line:[] as {x:number,z:number}[],t:0,extra:[] as (()=>Blip[])[]};
const IC:Record<string,[string,string]>={guns:['target','#ff9a6a'],garage:['wrench','#7fe0d4'],diner:['cup','#f2c0a0'],bank:['bank','#ffc861'],vet:['cross','#ff8a80'],police:['badge','#8fc0ff'],clothes:['shirt','#f29ac0'],club:['music','#c9a0ff'],arcade:['pad','#c9a0ff'],hotel:['bed','#7fe0d4'],mansion:['crown','#ffc861'],shack:['cup','#ff9a6a'],safehouse:['home','#9be8b0'],warehouse:['crate','#d8b880']};
export function blips():Blip[]{const o:Blip[]=[];for(const i of interiors){const q=IC[i.id];if(q)o.push({x:(i.x0+i.x1)/2,z:(i.z0+i.z1)/2,c:q[1],i:q[0],n:i.name});}
  for(const p of pois)if(p.type==='fish')o.push({x:p.x,z:p.z,c:'#8fd0ff',i:'fish',n:'Fishing'});else if(p.type==='business')o.push({x:p.x,z:p.z,c:S.d.biz.includes(p.id)?'#7af0b0':'#b8f5a8',i:'dollar',n:p.name+(S.d.biz.includes(p.id)?' (yours)':' (for sale)')});
  for(const v of vehicles)if(v.own)o.push({x:v.x,z:v.z,c:'#2ee6d6',i:'car',n:'Your '+v.d.name});for(const f of nav.extra)o.push(...f());if(nav.wp)o.push({x:nav.wp.x,z:nav.wp.z,c:'#ff8f5a',i:'pin',n:'Waypoint',big:true,edge:true});return o;}
export function updateNav(dt:number){nav.t-=dt;if(nav.t>0)return;nav.t=0.7;const g=nav.goal||nav.wp,p=W.p.pos;nav.line=g&&dist2(g.x,g.z,p.x,p.z)>28?gps(p.x,p.z,g.x,g.z):[];if(nav.wp&&dist2(nav.wp.x,nav.wp.z,p.x,p.z)<14)nav.wp=null;}
export function drawBlip(c:CanvasRenderingContext2D,b:Blip,x:number,y:number,s=1){c.save();c.translate(x,y);const r=(b.big?12:10)*s;c.fillStyle='#11151ce6';c.beginPath();c.arc(0,0,r,0,7);c.fill();if(b.big){c.lineWidth=1.8*s;c.strokeStyle=b.c;c.stroke();}c.fillStyle=b.c;if(ICON[b.i]){const k=r*1.3/24;c.scale(k,k);c.translate(-12,-12);c.fill(path(b.i),'evenodd');}else{c.font=`700 ${13*s}px "Segoe UI",system-ui,sans-serif`;c.textAlign='center';c.textBaseline='middle';c.fillText(b.i,0,s);}c.restore();}
export function drawMini(cv:HTMLCanvasElement){const c=cv.getContext('2d'),R=cv.width/2,p=W.p,q=p.pos,z=p.car?1.35-clamp(p.car.speed/70,0,0.45):W.interior?3:1.9,a=W.camYaw;c.setTransform(1,0,0,1,0,0);c.fillStyle='#325c78';c.fillRect(0,0,cv.width,cv.height);c.translate(R,R);c.rotate(a+Math.PI);c.scale(z,z);c.drawImage(mapCv,-(q.x+HALF),-(q.z+HALF));
  if(nav.line.length>1){c.lineWidth=5.5;c.lineJoin='round';c.strokeStyle=nav.goal?'#ffc861':'#ff8f5a';c.beginPath();nav.line.forEach((l,i)=>i?c.lineTo(l.x-q.x,l.z-q.z):c.moveTo(l.x-q.x,l.z-q.z));c.stroke();}
  const w=W.wanted;if(w.stars){c.fillStyle=w.seen>0?'#ff304833':'#4070ff2c';c.strokeStyle=w.seen>0?'#ff3048':'#4070ff';c.lineWidth=2/z*1.5;c.beginPath();c.arc(w.lkx-q.x,w.lkz-q.z,w.radius,0,7);c.fill();c.stroke();}
  c.setTransform(1,0,0,1,0,0);const ca=Math.cos(a+Math.PI),sa=Math.sin(a+Math.PI);const P=(x:number,zz:number,edge:boolean):[number,number]|null=>{const dx=(x-q.x)*z,dz=(zz-q.z)*z;let X_=dx*ca-dz*sa,Y=dx*sa+dz*ca;const l=Math.hypot(X_,Y);if(l>R-15){if(!edge)return null;X_*=(R-15)/l;Y*=(R-15)/l;}return[R+X_,R+Y];};
  const dot=(x:number,zz:number,col:string,r:number)=>{const s=P(x,zz,false);if(!s)return;c.fillStyle=col;c.beginPath();c.arc(s[0],s[1],r,0,7);c.fill();c.strokeStyle='#0d1015';c.lineWidth=1.5;c.stroke();};
  sardines.forEach((s,i)=>{if(!S.d.sard.includes(i)&&dist2(s.x,s.z,q.x,q.z)<(perk('nose')?130:45))dot(s.x,s.z,'#ffc861',4.5);});
  for(const n of W.npcs){if(n.dead)continue;if(n.team==='cop')dot(n.x,n.z,(W.time*3|0)%2&&w.stars?'#ff4050':'#4a80ff',5.5);else if(n.team==='ally')dot(n.x,n.z,'#5ad1ff',5.5);else if(n.hostile&&n.target===p||n.team==='boss'||(n.role==='guard'&&n.keep))dot(n.x,n.z,'#ff4050',5);}
  const bl=blips();for(const b of bl)if(!b.edge){const s=P(b.x,b.z,false);if(s)drawBlip(c,b,s[0],s[1],1.4);}for(const b of bl)if(b.edge){const s=P(b.x,b.z,true);if(s)drawBlip(c,b,s[0],s[1],1.5);}
  c.translate(R,R);c.rotate(-(p.yaw-a));c.fillStyle='#fff';c.strokeStyle='#0d1015';c.lineWidth=3;c.beginPath();c.moveTo(0,-13);c.lineTo(9,10);c.lineTo(0,5);c.lineTo(-9,10);c.closePath();c.stroke();c.fill();c.setTransform(1,0,0,1,0,0);
  const nn=P(q.x,q.z-9999,true);if(nn){c.fillStyle='#fff';c.font='700 17px "Segoe UI",system-ui,sans-serif';c.textAlign='center';c.textBaseline='middle';c.strokeStyle='#0d1015';c.lineWidth=4;c.strokeText('N',nn[0],nn[1]);c.fillText('N',nn[0],nn[1]);}void DNAME;void landmarks;void base;void WATER;void QUAY;}
