/** Static world collision: axis-aligned boxes and ramps in a uniform grid. Fast, allocation-free queries. */
import { terrain } from './terrain';
export interface Box{ x0:number;y0:number;z0:number;x1:number;y1:number;z1:number; f:number; id:number; ramp?:0|1|2|3|4; stamp:number; off?:boolean; }
export const F={ PIPE:1, GLASS:2, SOFT:4, NOCLIMB:8, THIN:16, BOUNCE:32, INTERIOR:64 };
const S=12, OX=-900, N=150;
const cells:Box[][]=Array.from({length:N*N},()=>[]);
export const boxes:Box[]=[];
let stamp=1;
const ci=(v:number)=>{const i=Math.floor((v-OX)/S);return i<0?0:i>=N?N-1:i;};
export function addBox(x0:number,y0:number,z0:number,x1:number,y1:number,z1:number,f=0,ramp:Box['ramp']=0):Box{
  const b:Box={x0:Math.min(x0,x1),y0,z0:Math.min(z0,z1),x1:Math.max(x0,x1),y1,z1:Math.max(z0,z1),f,id:boxes.length,ramp,stamp:0};
  boxes.push(b);
  for(let i=ci(b.x0);i<=ci(b.x1);i++)for(let j=ci(b.z0);j<=ci(b.z1);j++)cells[i*N+j].push(b);
  return b;
}
/** Boxes overlapping the given rect. The returned array is reused between calls. */
const out:Box[]=[];
export function query(x0:number,z0:number,x1:number,z1:number):Box[]{
  out.length=0; stamp++;
  const i0=ci(x0),i1=ci(x1),j0=ci(z0),j1=ci(z1);
  for(let i=i0;i<=i1;i++)for(let j=j0;j<=j1;j++){const c=cells[i*N+j];for(let k=0;k<c.length;k++){const b=c[k];
    if(b.stamp!==stamp&&!b.off&&b.x1>=x0&&b.x0<=x1&&b.z1>=z0&&b.z0<=z1){b.stamp=stamp;out.push(b);}}}
  return out;
}
/** Top surface of a box at a point (ramps rise along +x, -x, +z, -z). */
export function topAt(b:Box,x:number,z:number){
  if(!b.ramp)return b.y1;
  let t=b.ramp===1?(x-b.x0)/(b.x1-b.x0):b.ramp===2?(b.x1-x)/(b.x1-b.x0):b.ramp===3?(z-b.z0)/(b.z1-b.z0):(b.z1-z)/(b.z1-b.z0);
  t=t<0?0:t>1?1:t; return b.y0+(b.y1-b.y0)*t;
}
export let groundBox:Box=null;
/** Highest walkable surface under (x,z) not above y+step. */
export function floorAt(x:number,z:number,y:number,r=0.12,step=0.35){
  let h=terrain(x,z); groundBox=null;
  const q=query(x-r,z-r,x+r,z+r);
  for(let k=0;k<q.length;k++){const b=q[k],t=topAt(b,x,z); if(t<=y+step&&t>h){h=t;groundBox=b;}}
  return h;
}
/** Lowest ceiling above y. */
export function ceilAt(x:number,z:number,y:number,r=0.15){
  let h=1e9;const q=query(x-r,z-r,x+r,z+r);
  for(let k=0;k<q.length;k++){const b=q[k];if(!b.ramp&&b.y0>=y&&b.y0<h&&!(opt.oneWay&&b.y1-b.y0<0.28))h=b.y0;}
  return h;
}
/** One-way platforms: when set, thin slabs (awnings, fire escapes, shelves) do not block from the side or below. */
export const opt={oneWay:false};
export const hit={ box:null as Box, nx:0, nz:0, n:0 };
/** Push a vertical cylinder out of walls. Returns true on contact; details in `hit`. */
export function pushOut(p:{x:number,z:number},y0:number,y1:number,r:number,step=0.35):boolean{
  hit.box=null;hit.n=0;
  for(let it=0;it<3;it++){
    const q=query(p.x-r,p.z-r,p.x+r,p.z+r);let any=false;
    for(let k=0;k<q.length;k++){const b=q[k];
      if(opt.oneWay&&b.y1-b.y0<0.28)continue;
      if(b.y0>=y1||(b.ramp?topAt(b,p.x,p.z):b.y1)<=y0+step)continue;
      const cx=p.x<b.x0?b.x0:p.x>b.x1?b.x1:p.x, cz=p.z<b.z0?b.z0:p.z>b.z1?b.z1:p.z;
      let dx=p.x-cx,dz=p.z-cz;const d2=dx*dx+dz*dz;
      if(d2>=r*r)continue;
      let nx,nz,pen;
      if(d2>1e-9){const d=Math.sqrt(d2);nx=dx/d;nz=dz/d;pen=r-d;}
      else{const l=p.x-b.x0,rr=b.x1-p.x,t=p.z-b.z0,bt=b.z1-p.z,m=Math.min(l,rr,t,bt);nx=0;nz=0;
        if(m===l)nx=-1;else if(m===rr)nx=1;else if(m===t)nz=-1;else nz=1;pen=m+r;}
      p.x+=nx*pen;p.z+=nz*pen;any=true;hit.box=b;hit.nx=nx;hit.nz=nz;hit.n++;
    }
    if(!any)break;
  }
  return hit.n>0;
}
export const ray={ t:0, box:null as Box, nx:0, ny:0, nz:0 };
/** Segment cast against boxes and terrain. Returns hit distance or Infinity. */
export function raycast(ox:number,oy:number,oz:number,dx:number,dy:number,dz:number,max:number,ignore=0,ground=true):number{
  let best=max;ray.box=null;ray.t=Infinity;let found=false;
  const x1=ox+dx*max,z1=oz+dz*max;
  stamp++;
  // March grid cells along the ray (2D DDA).
  let i=ci(ox),j=ci(oz);const ie=ci(x1),je=ci(z1);
  const si=dx>0?1:-1,sj=dz>0?1:-1;
  const tdx=Math.abs(dx)>1e-9?S/Math.abs(dx):1e9,tdz=Math.abs(dz)>1e-9?S/Math.abs(dz):1e9;
  let tx=Math.abs(dx)>1e-9?((OX+(i+(dx>0?1:0))*S)-ox)/dx:1e9,tz=Math.abs(dz)>1e-9?((OX+(j+(dz>0?1:0))*S)-oz)/dz:1e9;
  for(let guard=0;guard<400;guard++){
    const c=cells[i*N+j];
    for(let k=0;k<c.length;k++){const b=c[k];if(b.stamp===stamp||b.off||(b.f&ignore))continue;b.stamp=stamp;
      let t0=0,t1=best,ax=-1,sg=0,a,bb;
      if(Math.abs(dx)<1e-9){if(ox<b.x0||ox>b.x1)continue;}else{a=(b.x0-ox)/dx;bb=(b.x1-ox)/dx;let s=-1;if(a>bb){const q=a;a=bb;bb=q;s=1;}if(a>t0){t0=a;ax=0;sg=s;}if(bb<t1)t1=bb;if(t0>t1)continue;}
      if(Math.abs(dy)<1e-9){if(oy<b.y0||oy>b.y1)continue;}else{a=(b.y0-oy)/dy;bb=(b.y1-oy)/dy;let s=-1;if(a>bb){const q=a;a=bb;bb=q;s=1;}if(a>t0){t0=a;ax=1;sg=s;}if(bb<t1)t1=bb;if(t0>t1)continue;}
      if(Math.abs(dz)<1e-9){if(oz<b.z0||oz>b.z1)continue;}else{a=(b.z0-oz)/dz;bb=(b.z1-oz)/dz;let s=-1;if(a>bb){const q=a;a=bb;bb=q;s=1;}if(a>t0){t0=a;ax=2;sg=s;}if(bb<t1)t1=bb;if(t0>t1)continue;}
      if(ax<0)continue; // started inside
      if(t0<best){best=t0;found=true;ray.box=b;ray.nx=ax===0?sg:0;ray.ny=ax===1?sg:0;ray.nz=ax===2?sg:0;}
    }
    if((i===ie&&j===je)||Math.min(tx,tz)>best)break;
    if(tx<tz){i+=si;tx+=tdx;}else{j+=sj;tz+=tdz;}
    if(i<0||j<0||i>=N||j>=N)break;
  }
  if(ground){const st=Math.max(0.5,Math.min(2,max/24));for(let t=st;t<=best;t+=st){if(oy+dy*t<terrain(ox+dx*t,oz+dz*t)){best=t;found=true;ray.box=null;ray.nx=0;ray.ny=1;ray.nz=0;break;}}}
  ray.t=found?best:Infinity;return ray.t;
}
export function los(ax:number,ay:number,az:number,bx:number,by:number,bz:number){
  const dx=bx-ax,dy=by-ay,dz=bz-az,d=Math.hypot(dx,dy,dz);if(d<0.01)return true;
  return raycast(ax,ay,az,dx/d,dy/d,dz/d,d,F.GLASS|F.THIN,false)===Infinity;
}
