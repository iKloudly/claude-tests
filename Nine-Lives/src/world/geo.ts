import * as THREE from 'three';
import { Solid, Chunk, chunks, lights, chunkAt, NC } from './city';
import { X, Z, XE, ZE, S, surface, offset, base, terrain, ROAD, WALK, QUAY, nodeExists, vE, hE, NG, districtAt, D, WATER, HALF } from './terrain';
import { cityMat, groundMat, markMat, glassMat, glowMat, waterMat, U } from './materials';
import { hash2 } from '../core/util';
import { casters, solidDepth, linkG, shadowInfo } from './light';

const tmp=new THREE.Color();
class GB{ p:number[]=[];n:number[]=[];c:number[]=[];f:number[]=[];e:number[]=[];ix:number[]=[];
  quad(a:number[],b:number[],c:number[],d:number[],n:number[],col:number[],k:number,seed:number,em:number,u0=0,v0=0,u1=0,v1=0,shade=1){
    // a(b0) b(b1) c(t1) d(t0), counter-clockwise from outside
    const P=[a,b,c,d],uv=[[u0,v0],[u1,v0],[u1,v1],[u0,v1]],s=[shade,shade,1,1],o=this.e.length;
    for(let i=0;i<4;i++){const q=P[i];this.p.push(q[0],q[1],q[2]);this.n.push(n[0],n[1],n[2],0);this.c.push(col[0]*s[i],col[1]*s[i],col[2]*s[i],1);this.f.push(uv[i][0],uv[i][1],k,seed);this.e.push(em);}
    this.ix.push(o,o+1,o+2,o,o+2,o+3);
  }
  tri(a:number[],b:number[],c:number[],n:number[],col:number[],em=0){for(const q of [a,b,c]){this.ix.push(this.e.length);this.p.push(q[0],q[1],q[2]);this.n.push(n[0],n[1],n[2],0);this.c.push(col[0],col[1],col[2],1);this.f.push(0,0,0,0);this.e.push(em);}}
  /** Shared corners and packed normals and colours: half the memory and upload time of plain floats. */
  build(){const g=new THREE.BufferGeometry(),nv=this.e.length,A=(a:any,n:number,z=false)=>new THREE.BufferAttribute(a,n,z);
    g.setAttribute('position',A(new Float32Array(this.p),3));g.setAttribute('normal',A(Int8Array.from(this.n,v=>Math.round(v*127)),4,true));g.setAttribute('color',A(Uint16Array.from(this.c,v=>Math.round(Math.min(1,Math.max(0,v))*65535)),4,true));g.setAttribute('aFac',A(new Float32Array(this.f),4));g.setAttribute('aEm',A(new Float32Array(this.e),1));
    g.setIndex(A(nv>65535?new Uint32Array(this.ix):new Uint16Array(this.ix),1));g.computeBoundingSphere();return g;}
}
const WIN:Record<number,[number,number]>={1:[2.7,3.3],2:[1.9,3.4],3:[3,3.3],5:[3.4,4]};
function emit(b:GB,s:Solid,lod=false){
  tmp.set(s.c);const c=[tmp.r,tmp.g,tmp.b],{x0,y0,z0,x1,y1,z1}=s,W=x1-x0,L=z1-z0,H=y1-y0,k=s.k,sd=s.seed,em=s.em;
  if(s.sh===1||s.sh===2){ // gabled roof, ridge along x or z
    const al=s.sh===1;const m=al?(z0+z1)/2:(x0+x1)/2,dn=al?L/2:W/2,l=Math.hypot(H,dn),ny=dn/l,nn=H/l,u=c.map(v=>v*0.8);
    if(al){b.quad([x0,y0,z1],[x1,y0,z1],[x1,y1,m],[x0,y1,m],[0,ny,nn],c,4,sd,0,0,0,W/3,l/3);b.quad([x1,y0,z0],[x0,y0,z0],[x0,y1,m],[x1,y1,m],[0,ny,-nn],c,4,sd,0,0,0,W/3,l/3);b.tri([x1,y0,z1],[x1,y0,z0],[x1,y1,m],[1,0,0],u);b.tri([x0,y0,z0],[x0,y0,z1],[x0,y1,m],[-1,0,0],u);}
    else{b.quad([x1,y0,z1],[x1,y0,z0],[m,y1,z0],[m,y1,z1],[nn,ny,0],c,4,sd,0,0,0,L/3,l/3);b.quad([x0,y0,z0],[x0,y0,z1],[m,y1,z1],[m,y1,z0],[-nn,ny,0],c,4,sd,0,0,0,L/3,l/3);b.tri([x0,y0,z1],[x1,y0,z1],[m,y1,z1],[0,0,1],u);b.tri([x1,y0,z0],[x0,y0,z0],[m,y1,z0],[0,0,-1],u);}
    b.quad([x0,y0,z0],[x1,y0,z0],[x1,y0,z1],[x0,y0,z1],[0,-1,0],u,0,sd,0);return;}
  if(s.sh>=10){const r=s.sh-9,h=(x:number,z:number)=>{const t=r===1?(x-x0)/W:r===2?(x1-x)/W:r===3?(z-z0)/L:(z1-z)/L;return y0+H*t;};
    const A=[x0,h(x0,z0),z0],B=[x1,h(x1,z0),z0],C=[x1,h(x1,z1),z1],E=[x0,h(x0,z1),z1],lo=y0-1.5;const n=r<3?[r===1?-H/W:H/W,1,0]:[0,1,r===3?-H/L:H/L],q=Math.hypot(n[0],n[1],n[2]);n[0]/=q;n[1]/=q;n[2]/=q;
    b.quad(E,C,B,A,n,c,k||0,sd,0);const u=c.map(v=>v*0.8);b.quad([x0,lo,z1],[x1,lo,z1],C,E,[0,0,1],u,0,sd,0);b.quad([x1,lo,z0],[x0,lo,z0],A,B,[0,0,-1],u,0,sd,0);b.quad([x1,lo,z1],[x1,lo,z0],B,C,[1,0,0],u,0,sd,0);b.quad([x0,lo,z0],[x0,lo,z1],E,A,[-1,0,0],u,0,sd,0);return;}
  const wd=WIN[k],uv=(len:number)=>wd?[Math.max(1,Math.round(len/wd[0])),Math.max(1,Math.round(H/wd[1]))]:[len,H];
  const sh=H>2.5&&!em?0.72:1,[ux,vv]=uv(W),[uz]=uv(L);
  if(L*H>0){} 
  b.quad([x0,y0,z1],[x1,y0,z1],[x1,y1,z1],[x0,y1,z1],[0,0,1],c,k,sd,em,0,0,ux,vv,sh);
  b.quad([x1,y0,z0],[x0,y0,z0],[x0,y1,z0],[x1,y1,z0],[0,0,-1],c,k,sd+.1,em,0,0,ux,vv,sh);
  b.quad([x1,y0,z1],[x1,y0,z0],[x1,y1,z0],[x1,y1,z1],[1,0,0],c,k,sd+.2,em,0,0,uz,vv,sh);
  b.quad([x0,y0,z0],[x0,y0,z1],[x0,y1,z1],[x0,y1,z0],[-1,0,0],c,k,sd+.3,em,0,0,uz,vv,sh);
  const tk=wd||k===4&&H>3?0:k,tc=wd?[.42*c[0]+.2,.42*c[1]+.2,.42*c[2]+.2]:c;
  b.quad([x0,y1,z1],[x1,y1,z1],[x1,y1,z0],[x0,y1,z0],[0,1,0],tc,tk,sd,em,0,0,W,L);
  if(!lod&&y0>0.3)b.quad([x0,y0,z0],[x1,y0,z0],[x1,y0,z1],[x0,y0,z1],[0,-1,0],[c[0]*.7,c[1]*.7,c[2]*.7],0,sd,em);
}

/* ---------- ground ---------- */
const SC:Record<number,number>={0:0x676670,1:0xc2b6a8,2:0x6da356,3:0xf0d9a8,4:0x7a6a4a,5:0xa9a093,6:0x3a5a5a};
function breaks(a:number,b:number,edges:number[],step:number){const r=[a,b];for(const e of edges)if(e>a+0.01&&e<b-0.01)r.push(e);r.sort((x,y)=>x-y);const o:number[]=[];for(let i=0;i<r.length-1;i++){const n=Math.max(1,Math.ceil((r[i+1]-r[i])/step));for(let k=0;k<n;k++)o.push(r[i]+(r[i+1]-r[i])*k/n);}o.push(b);return o;}
function buildGround(ch:Chunk){
  const x0=XE[ch.i],x1=XE[ch.i+1],z0=ZE[ch.j],z1=ZE[ch.j+1];
  const cx=(x0+x1)/2,cz=(z0+z1)/2,d=districtAt(cx,cz),hilly=(cx<-190&&cz<-40)||cz<-660||cx<-660,mang=d===D.MANGROVE,beach=x1>600;
  const st=mang?3.6:hilly?6.5:beach?10:60,E=[ROAD,WALK];
  const ex:number[]=[x0+7,x0+11,x1-7,x1-11,580+11,604,-190],ez:number[]=[z0+7,z0+11,z1-7,z1-11,QUAY,40];
  const bx=breaks(x0,x1,ex,st),bz=breaks(z0,z1,ez,st);
  const p:number[]=[],n:number[]=[],c:number[]=[],s:number[]=[];const nx=bx.length-1,nz=bz.length-1;
  const sf:number[]=new Array(nx*nz);for(let i=0;i<nx;i++)for(let j=0;j<nz;j++)sf[i*nz+j]=surface((bx[i]+bx[i+1])/2,(bz[j]+bz[j+1])/2);
  const push=(x:number,y:number,z:number,N:number[],t:number,k=1)=>{tmp.set(SC[t]);p.push(x,y,z);n.push(N[0],N[1],N[2]);c.push(tmp.r*k,tmp.g*k,tmp.b*k);s.push(t);};
  const nrm=(x:number,z:number)=>{if(st>20)return[0,1,0];const e=0.8,a=base(x-e,z)-base(x+e,z),b=base(x,z-e)-base(x,z+e),l=Math.hypot(a,2*e,b);return[a/l,2*e/l,b/l];};
  for(let i=0;i<nx;i++)for(let j=0;j<nz;j++){
    const t=sf[i*nz+j],o=offset(t),a=bx[i],b=bx[i+1],e=bz[j],f=bz[j+1];
    const A:[number,number,number]=[a,base(a,e)+o,e],B:[number,number,number]=[b,base(b,e)+o,e],C:[number,number,number]=[b,base(b,f)+o,f],Dd:[number,number,number]=[a,base(a,f)+o,f];
    const na=nrm(a,e),nb=nrm(b,e),nc=nrm(b,f),nd=nrm(a,f);
    push(...A,na,t);push(...Dd,nd,t);push(...C,nc,t);push(...A,na,t);push(...C,nc,t);push(...B,nb,t);
    // Kerbs and quay walls where this patch stands above its neighbour
    const nb4:[number,number,number[],number[],number[]][]=[[i-1,j,Dd as any,A as any,[-1,0,0]],[i+1,j,B as any,C as any,[1,0,0]],[i,j-1,A as any,B as any,[0,0,-1]],[i,j+1,C as any,Dd as any,[0,0,1]]];
    for(const [ii,jj,P,Q,N] of nb4){const mx=(P[0]+Q[0])/2+N[0]*0.5,mz=(P[2]+Q[2])/2+N[2]*0.5;const t2=ii>=0&&jj>=0&&ii<nx&&jj<nz?sf[ii*nz+jj]:surface(mx,mz),o2=offset(t2);if(o2>=o-0.01)continue;const dr=o-o2;
      const q=t===S.ASPHALT?S.WALK:t,P0=[P[0],P[1]-dr,P[2]],Q0=[Q[0],Q[1]-dr,Q[2]];
      push(P0[0],P0[1],P0[2],N,q,.8);push(Q[0],Q[1],Q[2],N,q,1.1);push(Q0[0],Q0[1],Q0[2],N,q,.8);push(P0[0],P0[1],P0[2],N,q,.8);push(P[0],P[1],P[2],N,q,1.1);push(Q[0],Q[1],Q[2],N,q,1.1);}
  }
  const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(p,3));g.setAttribute('normal',new THREE.Float32BufferAttribute(n,3));g.setAttribute('color',new THREE.Float32BufferAttribute(c,3));g.setAttribute('aS',new THREE.Float32BufferAttribute(s,1));g.computeBoundingSphere();
  const m=new THREE.Mesh(g,groundMat);m.receiveShadow=true;m.matrixAutoUpdate=false;return m;
}
function buildMarks(){ // one mesh per chunk would be wasteful: split the map in 9
  const out:THREE.Mesh[]=[];const reg=Array.from({length:9},()=>new GB());
  const G=(x:number,z:number)=>reg[Math.min(2,Math.max(0,Math.floor((x+750)/500)))*3+Math.min(2,Math.max(0,Math.floor((z+750)/500)))];
  const Y=[0.95,0.72,0.22],Wt=[0.85,0.85,0.82];
  const q=(xa:number,za:number,xb:number,zb:number,c:number[])=>{const y=(x:number,z:number)=>base(x,z)+0.02;G(xa,za).quad([xa,y(xa,zb),zb],[xb,y(xb,zb),zb],[xb,y(xb,za),za],[xa,y(xa,za),za],[0,1,0],c,0,0,0);};
  for(let i=0;i<NG;i++)for(let j=0;j<NG;j++){
    for(const ax of [0,1]){if(ax?!(hE[i][j]&&i<NG-1):!(vE[i][j]&&j<NG-1))continue;const L=ax?X[i+1]-X[i]:Z[j+1]-Z[j];
      const m=(t0:number,t1:number,o0:number,o1:number,c:number[])=>ax?q(X[i]+t0,Z[j]+o0,X[i]+t1,Z[j]+o1,c):q(X[i]+o0,Z[j]+t0,X[i]+o1,Z[j]+t1,c);
      const dirt=districtAt(X[i]-1,Z[j]+1)===D.MANGROVE;
      for(let t=15;t<L-17;t+=5){m(t,t+(dirt?2.4:5),-0.2,-0.08,Y);if(!dirt)m(t,t+5,0.08,0.2,Y);}
      if(dirt)continue;
      for(let t=16;t<L-18;t+=7)for(const s of [-1,1])m(t-0.05,t+0.05,s*4.5,s*6.9,Wt);
      for(const e of [8.2,L-10.4])for(let o=-6;o<6;o+=1.3)m(e,e+2.2,o,o+0.65,Wt);
      m(11.4,11.8,-6.6,-0.3,Wt);m(L-11.8,L-11.4,0.3,6.6,Wt);}
  }
  for(const r of reg)if(r.p.length){const me=new THREE.Mesh(r.build(),markMat);me.receiveShadow=true;out.push(me);}return out;
}

/* ---------- signs ---------- */
const atlas=document.createElement('canvas');atlas.width=2048;atlas.height=2048;const actx=atlas.getContext('2d');actx.fillStyle='#000';actx.fillRect(0,0,2048,2048);
const slots=new Map<string,[number,number,number,number]>();let ax=0,ay=0;
const aTex=new THREE.CanvasTexture(atlas);aTex.colorSpace=THREE.SRGBColorSpace;aTex.anisotropy=4;
function slot(text:string,c:string,vert:boolean){const k=text+c+vert;if(slots.has(k))return slots.get(k);
  const w=vert?64:512,h=vert?512:64;const H=vert?512:64;
  // horizontal signs fill the top 1408 rows in 4 columns, vertical ones the bottom band
  let x:number,y:number;if(vert){x=(vi%32)*64;y=1536;vi++;if(vi>32)return slots.values().next().value;}else{x=(hi%4)*512;y=Math.floor(hi/4)*64;hi++;}
  actx.save();actx.beginPath();actx.rect(x,y,w,H);actx.clip();actx.fillStyle='#0b0a10';actx.fillRect(x,y,w,H);actx.textAlign='center';actx.textBaseline='middle';actx.shadowColor=c;
  const draw=(t:string,px:number,py:number,sz:number,mw:number)=>{actx.font=`800 ${sz}px "Trebuchet MS",sans-serif`;actx.shadowBlur=12;actx.fillStyle=c;actx.fillText(t,px,py,mw);actx.shadowBlur=3;actx.fillStyle='#ffffff';actx.globalAlpha=.62;actx.fillText(t,px,py,mw);actx.globalAlpha=1;};
  if(vert){const n=text.length,st=Math.min(48,496/n);for(let i=0;i<n;i++)draw(text[i],x+32,y+256+(i-(n-1)/2)*st,Math.min(44,st*1.05),50);}else draw(text,x+256,y+33,42,486);
  actx.shadowBlur=0;actx.strokeStyle=c;actx.lineWidth=3;actx.strokeRect(x+3,y+3,w-6,H-6);actx.restore();
  const r:[number,number,number,number]=[x/2048,1-(y+h)/2048,(x+w)/2048,1-y/2048];slots.set(k,r);aTex.needsUpdate=true;return r;}
let hi=0,vi=0;
const signMat=new THREE.MeshBasicMaterial({map:aTex});
signMat.onBeforeCompile=s=>{linkG(s);s.uniforms.uNight=U.uNight;s.fragmentShader='uniform float uNight;\n'+s.fragmentShader.replace('#include <map_fragment>','#include <map_fragment>\ndiffuseColor.rgb*=mix(.95,3.1,uNight);');};

/* ---------- streaming ---------- */
interface CM{ detail?:THREE.Group; lod:THREE.Mesh; ground:THREE.Mesh }
const cms:CM[]=[];
export const world=new THREE.Group();
export const noReflect:THREE.Object3D[]=[];
/** Reflected in open water, left out of street puddles. */
export const onlyWater:THREE.Object3D[]=[];
function buildDetail(ch:Chunk){
  const g=new THREE.Group(),b=new GB();for(const s of ch.solids)emit(b,s);
  if(b.p.length){const m=new THREE.Mesh(b.build(),cityMat);m.receiveShadow=true;g.add(m);const sh=new THREE.Mesh(m.geometry,solidDepth);sh.matrixAutoUpdate=false;casters.add(sh);g.userData.sh=sh;}
  if(ch.glass.length){const q=new GB();for(const s of ch.glass)emit(q,s);const m=new THREE.Mesh(q.build(),glassMat);g.add(m);}
  if(ch.signs.length){const P:number[]=[],Q:number[]=[],back=new GB();for(const s of ch.signs){const [u0,v0,u1,v1]=slot(s.text,s.c,!!s.vert);const cx=Math.cos(s.ry),sz=-Math.sin(s.ry),hw=s.w/2,hh=s.h/2;const v=(a:number,bb:number)=>P.push(s.x+cx*a*hw,s.y+bb*hh,s.z+sz*a*hw);v(-1,-1);v(1,-1);v(1,1);v(-1,-1);v(1,1);v(-1,1);Q.push(u0,v0,u1,v0,u1,v1,u0,v0,u1,v1,u0,v1);}
    const ge=new THREE.BufferGeometry();ge.setAttribute('position',new THREE.Float32BufferAttribute(P,3));ge.setAttribute('uv',new THREE.Float32BufferAttribute(Q,2));ge.computeBoundingSphere();g.add(new THREE.Mesh(ge,signMat));}
  return g;
}
const glowMeshes:THREE.Mesh[]=[];
function buildGlow(){ const reg=Array.from({length:25},()=>({p:[] as number[],c:[] as number[],u:[] as number[]}));
  for(const l of lights){if(l.inside)continue;const y=terrain(l.x,l.z)+0.05;if(l.y-y>12)continue;const r=reg[Math.min(4,Math.floor((l.x+750)/300))*5+Math.min(4,Math.max(0,Math.floor((l.z+750)/300)))];if(!r)continue;const R=l.r*0.55;tmp.set(l.c);
    const V=[[-1,-1],[-1,1],[1,1],[-1,-1],[1,1],[1,-1]];for(const [a,b] of V){r.p.push(l.x+a*R,y,l.z+b*R);r.c.push(tmp.r,tmp.g,tmp.b);r.u.push(a,b);}}
  for(const r of reg)if(r.p.length){const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(r.p,3));g.setAttribute('color',new THREE.Float32BufferAttribute(r.c,3));g.setAttribute('uv2x',new THREE.Float32BufferAttribute(r.u,2));g.computeBoundingSphere();const m=new THREE.Mesh(g,glowMat);m.renderOrder=2;world.add(m);glowMeshes.push(m);noReflect.push(m);}
}
export let water:THREE.Mesh;
function buildWater(){
  const n=170,span=1560,p:number[]=[],d:number[]=[],ix:number[]=[];for(let i=0;i<=n;i++)for(let j=0;j<=n;j++){const x=-HALF-30+span*i/n,z=-HALF-30+span*j/n;p.push(x,WATER,z);d.push(WATER-(base(x,z)+(z>QUAY&&x>-190?-6:0)));if(i<n&&j<n){const a=i*(n+1)+j;const dm=d; ix.push(a,a+1,a+n+2,a,a+n+2,a+n+1);}}
  // Drop triangles that are entirely under dry land
  const keep:number[]=[];for(let k=0;k<ix.length;k+=3)if(d[ix[k]]>-0.6||d[ix[k+1]]>-0.6||d[ix[k+2]]>-0.6)keep.push(ix[k],ix[k+1],ix[k+2]);
  // Horizon skirt
  const far=(x0:number,z0:number,x1:number,z1:number)=>{const b=p.length/3;p.push(x0,WATER,z0,x0,WATER,z1,x1,WATER,z1,x1,WATER,z0);d.push(9,9,9,9);keep.push(b,b+1,b+2,b,b+2,b+3);};far(780,-3000,4000,3000);far(-4000,780,780,4000);
  const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(p,3));g.setAttribute('aDepth',new THREE.Float32BufferAttribute(d,1));g.setIndex(keep);g.computeBoundingSphere();
  water=new THREE.Mesh(g,waterMat);water.renderOrder=1;world.add(water);noReflect.push(water);
}
export function buildWorld(){
  chunks.forEach((ch,k)=>{const ground=buildGround(ch);world.add(ground);noReflect.push(ground);const b=new GB();for(const s of ch.solids)if(s.big)emit(b,s,true);const lod=new THREE.Mesh(b.build(),cityMat);lod.visible=b.p.length>0;if(lod.visible)world.add(lod);lod.castShadow=false;cms.push({lod,ground});});
  for(const m of buildMarks()){world.add(m);noReflect.push(m);} buildGlow();buildWater();
}
function dropDetail(m:CM){world.remove(m.detail);if(m.detail.userData.sh)casters.remove(m.detail.userData.sh);m.detail.traverse((o:any)=>o.geometry?.dispose());}
/** Builds nearby chunk detail within a time budget and frees distant chunks. */
export let streaming={near:0,built:0};
export function stream(x:number,z:number,dist:number,budget=5){
  const t=performance.now();let pend=0;const order:[number,number][]=[];
  for(let k=0;k<chunks.length;k++){const ch=chunks[k],dx=Math.max(XE[ch.i]-x,0,x-XE[ch.i+1]),dz=Math.max(ZE[ch.j]-z,0,z-ZE[ch.j+1]),d=Math.hypot(dx,dz),m=cms[k];
    if(d<dist){if(!m.detail)order.push([d,k]);else{m.detail.visible=true;m.lod.visible=false;}}
    else if(m.detail&&d>dist*1.35+30){dropDetail(m);m.detail=undefined;m.lod.visible=m.lod.geometry.attributes.position?.count>0;streaming.built--;}}
  order.sort((a,b)=>a[0]-b[0]);
  for(const [,k] of order){if(performance.now()-t>budget){pend++;continue;}const m=cms[k];m.detail=buildDetail(chunks[k]);world.add(m.detail);m.lod.visible=false;streaming.built++;}
  return pend;
}
/** Hide a solid that was baked into a chunk (vault doors and the like) by rebuilding that chunk. */
export function removeSolid(s:Solid){const ch=chunkAt((s.x0+s.x1)/2,(s.z0+s.z1)/2),i=ch.solids.indexOf(s);if(i<0)return;ch.solids.splice(i,1);rebuild(ch);}
export function restoreSolid(s:Solid){const ch=chunkAt((s.x0+s.x1)/2,(s.z0+s.z1)/2);if(!ch.solids.includes(s)){ch.solids.push(s);rebuild(ch);}}
function rebuild(ch:Chunk){const m=cms[chunks.indexOf(ch)];if(m.detail){dropDetail(m);m.detail=buildDetail(ch);world.add(m.detail);shadowInfo.age=99;}}
