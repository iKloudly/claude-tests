import * as THREE from 'three';
export const clamp = (v:number,a:number,b:number)=>v<a?a:v>b?b:v;
export const clamp01 = (v:number)=>v<0?0:v>1?1:v;
export const lerp = (a:number,b:number,t:number)=>a+(b-a)*t;
export const smooth = (a:number,b:number,v:number)=>{const t=clamp01((v-a)/(b-a));return t*t*(3-2*t);};
/** Frame-rate independent exponential approach. */
export const damp = (a:number,b:number,k:number,dt:number)=>a+(b-a)*(1-Math.exp(-k*dt));
export const approach = (a:number,b:number,s:number)=>a<b?Math.min(a+s,b):Math.max(a-s,b);
export const TAU=Math.PI*2;
export const wrapA = (a:number)=>{a=(a+Math.PI)%TAU;if(a<0)a+=TAU;return a-Math.PI;};
export const dampA = (a:number,b:number,k:number,dt:number)=>a+wrapA(b-a)*(1-Math.exp(-k*dt));
export type Rng=(()=>number)&{r:(a:number,b:number)=>number,i:(a:number,b:number)=>number,pick:<T>(a:readonly T[])=>T,chance:(p:number)=>boolean};
export function rng(seed:number):Rng{
  let s=(seed*2654435761)>>>0;
  const f=(()=>{s=(s+0x6D2B79F5)>>>0;let t=s;t=Math.imul(t^(t>>>15),t|1);t^=t+Math.imul(t^(t>>>7),t|61);return((t^(t>>>14))>>>0)/4294967296;}) as Rng;
  f.r=(a,b)=>a+(b-a)*f(); f.i=(a,b)=>Math.floor(a+(b-a+1)*f()); f.pick=a=>a[Math.floor(f()*a.length)]; f.chance=p=>f()<p;
  return f;
}
export const R=rng(Date.now()&0xffff);
export function hash2(x:number,y:number){let h=Math.imul(x|0,374761393)+Math.imul(y|0,668265263);h=Math.imul(h^(h>>>13),1274126177);return((h^(h>>>16))>>>0)/4294967296;}
export function noise2(x:number,y:number){const ix=Math.floor(x),iy=Math.floor(y);let fx=x-ix,fy=y-iy;fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);
  return lerp(lerp(hash2(ix,iy),hash2(ix+1,iy),fx),lerp(hash2(ix,iy+1),hash2(ix+1,iy+1),fx),fy);}
export const V=(x=0,y=0,z=0)=>new THREE.Vector3(x,y,z);
export const dist2=(ax:number,az:number,bx:number,bz:number)=>Math.hypot(ax-bx,az-bz);
export const money=(n:number)=>'$'+Math.round(n).toLocaleString('en-US');
export const fmtTime=(t:number)=>{const m=Math.floor(t/60),s=t-m*60;return m+':'+(s<10?'0':'')+s.toFixed(1);};
type H=(p?:any)=>void;
class Bus{ private m=new Map<string,H[]>(); on(e:string,f:H){(this.m.get(e)||this.m.set(e,[]).get(e)).push(f);} emit(e:string,p?:any){const l=this.m.get(e);if(l)for(const f of l)f(p);} }
export const bus=new Bus();
export const col=(h:number|string)=>new THREE.Color(h as any);
