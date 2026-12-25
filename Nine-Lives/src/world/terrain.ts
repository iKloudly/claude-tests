/** Road grid, districts and analytic ground height. Everything else in the world is placed from here. */
import { smooth, noise2, clamp } from '../core/util';
export const HALF=750, WATER=-1, QUAY=640, ROAD=7, WALK=11, CURB=0.15;
export const X=[-660,-540,-420,-300,-190,-80,30,140,250,360,470,580];
export const Z=[-660,-540,-420,-300,-180,-70,40,150,260,370,480,575];
export const XE=[-HALF,...X,HALF], ZE=[-HALF,...Z,HALF];
export const NG=12;
export enum D{ NEON, DOWNTOWN, LITTER, HEIGHTS, DOCKS, MANGROVE, OCEAN }
export const DNAME=['Neon Strip','Downtown','The Litterbox','Catnip Heights','Fishbone Docks','The Mangroves','Clawdia Bay'];
export function districtAt(x:number,z:number):D{
  if(x>690||(z>QUAY&&x>-190))return D.OCEAN;
  if(x<-190)return z>40?D.MANGROVE:D.HEIGHTS;
  if(z>370)return D.DOCKS;
  if(x>360)return D.NEON;
  return z>40?D.LITTER:D.DOWNTOWN;
}
// v[i][j]: road along x=X[i] from Z[j] to Z[j+1].  h[i][j]: road along z=Z[j] from X[i] to X[i+1].
export const vE:boolean[][]=X.map((x,i)=>Z.map((z,j)=>j<NG-1&&(x<-200&&z>=40?x===-420&&z<480:true)));
export const hE:boolean[][]=X.map((x,i)=>Z.map((z,j)=>i<NG-1&&(x<-190&&z>40?z===260:true)));
// Larger lots in the Heights, and a double-wide block for Whisker Park.
vE[3][0]=vE[3][1]=false; hE[1][1]=hE[2][1]=false; vE[1][3]=vE[1][4]=false; hE[0][3]=false; vE[7][4]=false;
const near=(A:number[])=>{const t=new Int8Array(1801);for(let k=0;k<=1800;k++){let b=0;for(let i=1;i<A.length;i++)if(Math.abs(A[i]-(k-900))<Math.abs(A[b]-(k-900)))b=i;t[k]=b;}return t;};
const NX=near(X),NZ=near(Z);
export const nearX=(x:number)=>NX[clamp(Math.round(x)+900,0,1800)], nearZ=(z:number)=>NZ[clamp(Math.round(z)+900,0,1800)];
const segIdx=(A:number[],v:number)=>{for(let i=0;i<A.length-1;i++)if(v<A[i+1])return v<A[0]?-1:i;return -1;};
export const segX=(x:number)=>segIdx(X,x), segZ=(z:number)=>segIdx(Z,z);
export const nodeExists=(i:number,j:number)=>vE[i][j]||(j>0&&vE[i][j-1])||hE[i][j]||(i>0&&hE[i-1][j]);
/** Distance from the nearest road centreline that exists here (Infinity if none). */
export function roadDist(x:number,z:number):number{
  const i=nearX(x),j=nearZ(z),dx=Math.abs(x-X[i]),dz=Math.abs(z-Z[j]);let d=1e9;
  const sz=segZ(z),sx=segX(x);
  if(sz>=0&&vE[i][sz])d=dx; if(sx>=0&&hE[sx][j]&&dz<d)d=dz;
  if(d>ROAD&&nodeExists(i,j)){const m=Math.max(dx,dz);if(m<d)d=m;}
  return d;
}
const mang=(x:number,z:number)=>smooth(-205,-240,x)*smooth(52,85,z);
/** Continuous terrain, without kerbs or the quay drop. */
export function base(x:number,z:number):number{
  let h=0;
  if(x<-195&&z<-45){const m=smooth(-205,-430,x)*smooth(-50,-290,z);h+=m*(22+3*Math.sin(x*0.012)*Math.cos(z*0.014));}
  if(x>612)h-=5.5*smooth(612,740,x);
  const g=mang(x,z);
  if(g>0){let m=noise2(x*0.022+7,z*0.022+3)*2.9+noise2(x*0.07,z*0.07)*0.7-2.75;
    const d=roadDist(x,z);if(d<30)m=m+(0.1-m)*smooth(26,9,d);h+=g*m;}
  if(x<-690)h+=smooth(-690,-748,x)*(z<40?26:0.0); if(z<-690)h+=smooth(-690,-748,z)*30*smooth(700,560,x);
  return h;
}
export enum S{ ASPHALT, WALK, GRASS, SAND, DIRT, CONCRETE, SEABED }
export function surface(x:number,z:number):S{
  if(z>QUAY&&x>-190)return S.SEABED;
  const d=roadDist(x,z);if(d<ROAD)return S.ASPHALT;
  const t=districtAt(x,z);
  if(t===D.MANGROVE)return S.DIRT;
  if(d<WALK)return S.WALK;
  if(x>604)return S.SAND; if(x>580&&t===D.NEON)return S.CONCRETE;
  if(t===D.HEIGHTS||z<-660)return S.GRASS;
  if(t===D.DOWNTOWN&&x>30&&x<250&&z>-180&&z<-70)return S.GRASS;
  return S.CONCRETE;
}
export const offset=(s:S)=>s===S.ASPHALT||s===S.DIRT?0:s===S.SEABED?-6:CURB;
export function terrain(x:number,z:number):number{return base(x,z)+offset(surface(x,z));}
export const isWater=(x:number,z:number)=>base(x,z)+(z>QUAY&&x>-190?-6:0)<WATER-0.25;
