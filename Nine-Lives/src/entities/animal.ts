/** Procedural animals: a distance-field sculpt meshed with surface nets, auto-skinned, and animated with IK gaits. */
import * as THREE from 'three';
import { caster } from '../world/light';
import { clamp, clamp01, damp, dampA, lerp, smooth, TAU, wrapA } from '../core/util';
import { GLSL_NOISE, U, gearMat, moveMat } from '../world/materials';
import { linkG } from '../world/light';
import { Kit } from '../world/props';
import { noReflect } from '../world/geo';

export interface Shape{ id:string; L:number; R:number; leg:number; head:number; neck:number; muz:number; muzR:number; ear:'tri'|'flop'|'long'|'round'|'big'; earS:number; tail:number; tailR:number; tailUp:number; belly:number; s:number; eye:number }
const BASE:Shape={id:'cat',L:1,R:1,leg:1,head:1,neck:1,muz:1,muzR:1,ear:'tri',earS:1,tail:1,tailR:1,tailUp:0.5,belly:0,s:1,eye:1};
const mk=(o:Partial<Shape>):Shape=>({...BASE,...o});
export const SHAPES:Record<string,Shape>={
  tabby:mk({id:'tabby'}), persian:mk({id:'persian',R:1.22,leg:0.84,head:1.14,muz:0.45,earS:0.72,tail:0.82,tailR:2.1,belly:0.5,eye:1.12}),
  black:mk({id:'black',R:0.88,L:1.06,leg:1.05,head:0.95,tail:1.12,tailR:0.85}), coon:mk({id:'coon',R:1.24,L:1.1,leg:1.05,head:1.14,muz:1.25,muzR:1.2,earS:1.2,tail:1.15,tailR:2.3,s:1.14}),
  siamese:mk({id:'siamese',R:0.84,L:1.05,leg:1.1,head:0.92,earS:1.25,muz:1.1,tail:1.1,tailR:0.75}), sphynx:mk({id:'sphynx',R:0.84,leg:1.08,head:0.95,earS:1.6,muz:0.9,tail:1.05,tailR:0.55,neck:1.15,belly:0.4}),
  dog:mk({id:'dog',R:1.12,L:1.1,leg:1.12,head:1.08,muz:2.0,muzR:1.35,ear:'flop',earS:1.15,tail:0.62,tailR:1,tailUp:1,s:1.18,eye:0.85}), shep:mk({id:'shep',R:1.08,L:1.12,leg:1.2,head:1.02,muz:2.1,muzR:1.15,ear:'tri',earS:1.35,tail:0.8,tailR:1.9,tailUp:0.2,s:1.2,eye:0.8}),
  bull:mk({id:'bull',R:1.5,L:0.95,leg:0.86,head:1.3,neck:0.7,muz:1.0,muzR:2.0,ear:'round',earS:0.8,tail:0.25,tailR:1.1,s:1.22,eye:0.8,belly:0.4}),
  raccoon:mk({id:'raccoon',R:1.25,leg:0.82,head:1.08,muz:1.35,ear:'round',earS:1,tail:0.85,tailR:2.2,s:0.98,belly:0.5}), rabbit:mk({id:'rabbit',R:1.08,L:0.86,leg:0.84,head:1.0,muz:0.8,ear:'long',earS:1.5,tail:0.14,tailR:2.2,s:0.95}),
  fox:mk({id:'fox',R:0.92,leg:1.05,muz:1.75,muzR:0.85,earS:1.4,tail:1.0,tailR:2.5,tailUp:0.1,s:1.02}), pig:mk({id:'pig',R:1.6,leg:0.72,head:1.22,neck:0.75,muz:1.25,muzR:1.6,ear:'round',earS:0.85,tail:0.2,tailR:0.6,belly:0.8,s:1.1,eye:0.8}),
  mouse:mk({id:'mouse',R:0.95,L:0.8,leg:0.6,head:0.95,muz:1.3,muzR:0.7,ear:'big',earS:1,tail:1.0,tailR:0.4,tailUp:0.1,s:0.42}), possum:mk({id:'possum',R:1.12,leg:0.82,head:0.92,muz:1.9,muzR:0.75,ear:'round',earS:0.9,tail:1,tailR:0.5,tailUp:0.2,s:0.95}),
};
export const PATS=['Solid','Tabby','Points','Tuxedo','Calico','Bandit','Spots','Saddle','Smoke'];
export interface Coat{ a:number; b:number; c:number; pat:number; eye:number; nose?:number; fur?:number; outfit?:number; oc?:number; od?:number; collar?:number; hat?:string; glasses?:string; skin?:number }

/* ---------- sculpt ---------- */
interface Prim{ b:number; a:THREE.Vector3; e:THREE.Vector3; ra:number; rb:number; k:number; sz?:number; leg?:number }
const NB=32; // bone ids
export const B={hips:0,spine:1,chest:2,neck:3,head:4,earL:5,earR:6,t0:7,fUL:13,fLL:14,fPL:15,fUR:16,fLR:17,fPR:18,hUL:19,hLL:20,hFL:21,hPL:22,hUR:23,hLR:24,hFR:25,hPR:26,jaw:27};
const PAR=[-1,0,1,2,3,4,4,0,7,8,9,10,11,2,13,14,2,16,17,0,19,20,21,0,23,24,25,4];
const v=(x:number,y:number,z:number)=>new THREE.Vector3(x,y,z);
interface Built{ geo:THREE.BufferGeometry; J:THREE.Vector3[]; hc:THREE.Vector3; hr:number; hy:number; shape:Shape; eyeGeo:THREE.BufferGeometry; nose:THREE.Vector3 }
function joints(s:Shape){
  const J:THREE.Vector3[]=[],hy=0.43*s.leg,l=s.L;
  J[0]=v(0,hy,-0.22*l);J[1]=v(0,hy+0.015,0);J[2]=v(0,hy+0.01,0.2*l);J[3]=v(0,hy+0.075,0.29*l);J[4]=v(0,hy+0.075+0.13*s.neck,0.29*l+0.1);
  const hr=0.118*s.head;J[5]=v(0.075*s.head,J[4].y+0.115*s.head,J[4].z+0.005);J[6]=v(-J[5].x,J[5].y,J[5].z);
  let p=v(0,hy+0.04,-0.22*l-0.1*s.R);for(let i=0;i<6;i++){J[7+i]=p.clone();const a=lerp(0.1,s.tailUp,i/5);p=p.clone().add(v(0,Math.sin(a)*0.115*s.tail,-Math.cos(a)*0.115*s.tail));}
  J[28]=p;
  const wx=0.082*Math.min(1.35,lerp(1,s.R,0.8));for(const sd of [1,-1]){const o=sd>0?0:3,q=sd>0?0:4;
    J[13+o]=v(sd*wx,hy-0.03,0.2*l);J[14+o]=v(sd*wx*1.04,hy*0.54,0.2*l-0.045);J[15+o]=v(sd*wx,0.045,0.2*l-0.005);
    J[19+q]=v(sd*wx*0.98,hy-0.02,-0.22*l);J[20+q]=v(sd*wx*1.12,hy*0.57,-0.22*l+0.07);J[21+q]=v(sd*wx*1.05,0.125*Math.min(1,s.leg),-0.22*l-0.075);J[22+q]=v(sd*wx*1.05,0.035,-0.22*l-0.02);}
  J[27]=v(0,J[4].y-0.03*s.head,J[4].z+0.05*s.head);return{J,hy,hr};
}
function prims(s:Shape,J:THREE.Vector3[],hr:number):Prim[]{
  const P:Prim[]=[],R=s.R,add=(b:number,a:THREE.Vector3,e:THREE.Vector3,ra:number,rb:number,k=0.03,sz=1,leg=0)=>P.push({b,a,e,ra,rb,k,sz,leg});
  add(0,J[0].clone().add(v(0,-0.012,0)),J[1].clone().add(v(0,-0.012-s.belly*0.03,-0.03)),0.108*R,0.106*R*(1+s.belly*0.16),0.05);
  add(1,J[1].clone().add(v(0,-0.012-s.belly*0.03,0)),J[2].clone().add(v(0,-0.012,-0.02)),0.106*R*(1+s.belly*0.16),0.115*R,0.05);
  add(2,J[2].clone().add(v(0,-0.02,0)),J[2].clone().add(v(0,0.01,0.055*s.L)),0.116*R,0.092*R,0.05);
  add(3,J[3].clone().add(v(0,-0.01,-0.02)),J[4].clone().add(v(0,-0.03,-0.035)),0.084*lerp(1,R,0.8),0.072*lerp(1,s.head,0.7),0.045);
  const h=J[4];add(4,h.clone().add(v(-0.022*s.head,0.01,0)),h.clone().add(v(0.022*s.head,0.01,0)),hr,hr,0.03);
  for(const q of [1,-1])add(4,h.clone().add(v(q*0.052*s.head,-0.036*s.head,0.05*s.head)),h.clone().add(v(q*0.04*s.head,-0.045*s.head,0.07*s.head)),0.056*s.head,0.05*s.head,0.03);
  const mz=0.088*s.head+0.034*s.muz,mr=0.036*s.head*s.muzR;
  add(4,h.clone().add(v(0,-0.03*s.head,0.07*s.head)),h.clone().add(v(0,-0.036*s.head,mz)),mr*1.25,mr*0.92,0.025);
  for(const q of [1,-1])add(4,h.clone().add(v(q*0.018*s.head*s.muzR,-0.046*s.head,mz-0.004)),h.clone().add(v(q*0.018*s.head*s.muzR,-0.046*s.head,mz)),mr*0.72,mr*0.72,0.014);
  add(27,h.clone().add(v(0,-0.07*s.head,0.06*s.head)),h.clone().add(v(0,-0.07*s.head,mz-0.018)),0.03*s.head*s.muzR,0.02*s.head*s.muzR,0.016);
  if(s.id==='pig')add(4,h.clone().add(v(0,-0.034*s.head,mz+0.02)),h.clone().add(v(0,-0.034*s.head,mz+0.035)),0.045,0.045,0.01);
  for(const q of [0,1]){const e=J[5+q],sg=q?-1:1,S=s.earS*s.head;
    if(s.ear==='tri')add(5+q,e.clone().add(v(0,-0.02,0)),e.clone().add(v(sg*0.026*S,0.088*S,-0.008)),0.05*S,0.007,0.014,0.42);
    else if(s.ear==='flop'){add(5+q,e.clone().add(v(sg*0.02,-0.01,0)),e.clone().add(v(sg*0.062*S,-0.085*S,0.008)),0.03*S,0.034*S,0.012,0.6);}
    else if(s.ear==='long')add(5+q,e.clone().add(v(-sg*0.02,-0.02,0)),e.clone().add(v(sg*0.015*S,0.19*S,-0.04)),0.03*S,0.022*S,0.014,0.5);
    else add(5+q,e.clone().add(v(sg*(s.ear==='big'?0.03:0.008),s.ear==='big'?0.02:0,0)),e.clone().add(v(sg*(s.ear==='big'?0.04:0.012),s.ear==='big'?0.05:0.022*S,0)),s.ear==='big'?0.085:0.04*S,s.ear==='big'?0.085:0.034*S,0.012,0.35);}
  for(let i=0;i<6;i++){const a=i/6,f=(t:number)=>0.027*s.tailR*(s.tailR>1.5?0.55+1.0*Math.sin(Math.min(1,t*0.9+0.12)*Math.PI*0.92):1-t*0.42);const e=i<5?J[8+i]:J[28];add(7+i,J[7+i],e,Math.max(0.011,f(a)),Math.max(0.01,f(a+1/6)),0.02);}
  const lr=lerp(1,R,0.55);for(const o of [0,3]){add(13+o,J[13+o],J[14+o],0.055*lr,0.034*lr,0.034,1,1);add(14+o,J[14+o],J[15+o],0.032*lr,0.023*lr,0.014,1,1);add(15+o,J[15+o].clone().add(v(0,-0.012,0.006)),J[15+o].clone().add(v(0,-0.016,0.034)),0.03*lr,0.026*lr,0.012,1,1);}
  for(const o of [0,4]){add(19+o,J[19+o].clone().add(v(0,-0.01,0.012)),J[20+o],0.078*lr,0.044*lr,0.04,1,1);add(20+o,J[20+o],J[21+o],0.038*lr,0.022*lr,0.016,1,1);add(21+o,J[21+o],J[22+o],0.021*lr,0.021*lr,0.012,1,1);add(22+o,J[22+o].clone().add(v(0,-0.006,0.006)),J[22+o].clone().add(v(0,-0.009,0.042)),0.028*lr,0.025*lr,0.012,1,1);}
  return P;
}
const pd=(p:Prim,x:number,y:number,z:number)=>{ // rounded cone, optionally flattened in z about its own axis
  const sz=p.sz,ax=p.a.x,ay=p.a.y,az=p.a.z,bx=p.e.x-ax,by=p.e.y-ay,bz=p.e.z-az;let px=x-ax,py=y-ay,pz=z-az;const L=bx*bx+by*by+bz*bz;
  let t=L>1e-9?(px*bx+py*by+pz*bz)/L:0;t=t<0?0:t>1?1:t;px-=bx*t;py-=by*t;pz=(pz-bz*t)/sz;const d=Math.sqrt(px*px+py*py+pz*pz)-(p.ra+(p.rb-p.ra)*t);return sz<1?d*(sz+0.25):d;};
const cache=new Map<string,Built>();
export function sculpt(s:Shape,res:number):Built{
  const ck=s.id+res;if(cache.has(ck))return cache.get(ck);
  const {J,hy,hr}=joints(s),P=prims(s,J,hr);
  const field=(x:number,y:number,z:number)=>{let d=1e3;for(let i=0;i<P.length;i++){const p=P[i],e=pd(p,x,y,z),k=p.k;const h=k-Math.abs(d-e);d=(d<e?d:e)-(h>0?h*h/(4*k):0);}return d;};
  const mn=v(9,9,9),mx=v(-9,-9,-9);for(const p of P)for(const q of [p.a,p.e]){const r=Math.max(p.ra,p.rb)+0.03;mn.min(v(q.x-r,q.y-r,q.z-r));mx.max(v(q.x+r,q.y+r,q.z+r));}
  const nx=Math.ceil((mx.x-mn.x)/res)+1,ny=Math.ceil((mx.y-mn.y)/res)+1,nz=Math.ceil((mx.z-mn.z)/res)+1,F=new Float32Array(nx*ny*nz),I=(i:number,j:number,k:number)=>(i*ny+j)*nz+k;
  // Coarse skip: if far from the surface, neighbours along z can be skipped safely
  for(let i=0;i<nx;i++)for(let j=0;j<ny;j++)for(let k=0;k<nz;){const d=field(mn.x+i*res,mn.y+j*res,mn.z+k*res);F[I(i,j,k)]=d;const sk=Math.abs(d)>res*3?Math.min(nz-k,Math.max(1,Math.floor(Math.abs(d)*0.6/res))):1;for(let q=1;q<sk;q++)F[I(i,j,k+q)]=d;k+=sk;}
  const vid=new Int32Array(nx*ny*nz).fill(-1),pos:number[]=[],idx:number[]=[];
  for(let i=0;i<nx-1;i++)for(let j=0;j<ny-1;j++)for(let k=0;k<nz-1;k++){let m=0;const c=[F[I(i,j,k)],F[I(i+1,j,k)],F[I(i,j+1,k)],F[I(i+1,j+1,k)],F[I(i,j,k+1)],F[I(i+1,j,k+1)],F[I(i,j+1,k+1)],F[I(i+1,j+1,k+1)]];for(let q=0;q<8;q++)if(c[q]<0)m|=1<<q;if(m===0||m===255)continue;
    let x=0,y=0,z=0,n=0;const E=(a:number,b:number)=>{if((c[a]<0)===(c[b]<0))return;const t=c[a]/(c[a]-c[b]);x+=(a&1)+((b&1)-(a&1))*t;y+=((a>>1)&1)+(((b>>1)&1)-((a>>1)&1))*t;z+=(a>>2)+((b>>2)-(a>>2))*t;n++;};
    E(0,1);E(2,3);E(4,5);E(6,7);E(0,2);E(1,3);E(4,6);E(5,7);E(0,4);E(1,5);E(2,6);E(3,7);vid[I(i,j,k)]=pos.length/3;pos.push(mn.x+(i+x/n)*res,mn.y+(j+y/n)*res,mn.z+(k+z/n)*res);}
  const quad=(a:number,b:number,c:number,d:number,f:boolean)=>{if(a<0||b<0||c<0||d<0)return;if(f)idx.push(a,b,c,a,c,d);else idx.push(a,c,b,a,d,c);};
  for(let i=1;i<nx-1;i++)for(let j=1;j<ny-1;j++)for(let k=1;k<nz-1;k++){const s0=F[I(i,j,k)]<0;
    if(s0!==F[I(i+1,j,k)]<0)quad(vid[I(i,j-1,k-1)],vid[I(i,j,k-1)],vid[I(i,j,k)],vid[I(i,j-1,k)],s0);
    if(s0!==F[I(i,j+1,k)]<0)quad(vid[I(i-1,j,k-1)],vid[I(i-1,j,k)],vid[I(i,j,k)],vid[I(i,j,k-1)],s0);
    if(s0!==F[I(i,j,k+1)]<0)quad(vid[I(i-1,j-1,k)],vid[I(i,j-1,k)],vid[I(i,j,k)],vid[I(i-1,j,k)],s0);}
  const n=pos.length/3,nor=new Float32Array(n*3),si=new Uint16Array(n*4),sw=new Float32Array(n*4),info=new Float32Array(n*3),e=0.006,bd=new Float32Array(NB);
  for(let i=0;i<n;i++){let x=pos[i*3],y=pos[i*3+1],z=pos[i*3+2];const gx=field(x+e,y,z)-field(x-e,y,z),gy=field(x,y+e,z)-field(x,y-e,z),gz=field(x,y,z+e)-field(x,y,z-e),l=Math.hypot(gx,gy,gz)||1;
    const d=field(x,y,z);x-=gx/l*d;y-=gy/l*d;z-=gz/l*d;pos[i*3]=x;pos[i*3+1]=y;pos[i*3+2]=z;nor[i*3]=gx/l;nor[i*3+1]=gy/l;nor[i*3+2]=gz/l;
    bd.fill(9);let dm=9,tb=0;for(const p of P){const q=pd(p,x,y,z);if(q<bd[p.b])bd[p.b]=q;if(q<dm){dm=q;tb=p.b;}}
    let ws=0;const w:[number,number][]=[];for(let b=0;b<NB;b++)if(bd[b]<8){const ww=Math.exp(-(bd[b]-dm)/0.016);if(ww>0.02)w.push([ww,b]);}w.sort((a,b)=>b[0]-a[0]);w.length=Math.min(4,w.length);for(const q of w)ws+=q[0];w.forEach((q,k)=>{si[i*4+k]=q[1];sw[i*4+k]=q[0]/ws;});
    info[i*3]=tb>=7&&tb<=12?(tb-7+clamp01((z-J[tb].z)/((tb<12?J[tb+1].z:J[28].z)-J[tb].z||1)))/6:-1; // tail parameter
    info[i*3+1]=tb===4||tb===27?1:tb===5||tb===6?2:0; // head / ear
    info[i*3+2]=tb>=13&&tb<=26?1:0;}
  const geo=new THREE.BufferGeometry();geo.setAttribute('position',new THREE.Float32BufferAttribute(pos,3));geo.setAttribute('normal',new THREE.BufferAttribute(nor,3));geo.setAttribute('aRest',new THREE.Float32BufferAttribute(pos.slice(),3));geo.setAttribute('aInfo',new THREE.BufferAttribute(info,3));geo.setAttribute('skinIndex',new THREE.BufferAttribute(si,4));geo.setAttribute('skinWeight',new THREE.BufferAttribute(sw,4));geo.setIndex(idx);geo.boundingSphere=new THREE.Sphere(v(0,0.4,0),1.4);
  // Eyes: two spheres sharing one mesh; aE is the direction within each eye
  const ep:number[]=[],en:number[]=[],ed:number[]=[],ei:number[]=[];const er=0.043*s.head*s.eye;const sp=new THREE.SphereGeometry(1,20,14);const hc=J[4];
  for(const q of [1,-1]){const o=ep.length/3,dir=v(q*0.44,0.14,0.86).normalize();const c=dir.clone().multiplyScalar(hr*0.95-er*0.42).add(v(q*0.004,0.008,0));const yaw=q*0.32;const sa=sp.attributes.position;for(let i=0;i<sa.count;i++){const x=sa.getX(i),y=sa.getY(i),z=sa.getZ(i),X=x*Math.cos(yaw)+z*Math.sin(yaw),Zz=-x*Math.sin(yaw)+z*Math.cos(yaw);ep.push(c.x+X*er,c.y+y*er*1.06,c.z+Zz*er);en.push(X,y,Zz);ed.push(x,y,z);}for(let i=0;i<sp.index.count;i++)ei.push(sp.index.getX(i)+o);}
  const eg=new THREE.BufferGeometry();eg.setAttribute('position',new THREE.Float32BufferAttribute(ep,3));eg.setAttribute('normal',new THREE.Float32BufferAttribute(en,3));eg.setAttribute('aE',new THREE.Float32BufferAttribute(ed,3));eg.setIndex(ei);
  const mz=0.088*s.head+0.034*s.muz,mr=0.036*s.head*s.muzR;
  const b:Built={geo,J,hc,hr,hy,shape:s,eyeGeo:eg,nose:v(0,-0.02*s.head,mz+mr*0.75)};cache.set(ck,b);return b;
}

/* ---------- coat shader ---------- */
export function coatMat(b:Built,c:Coat,shell=false,cls='.25'){
  const sphynx=(c.fur??1)===0,m=new THREE.MeshStandardMaterial({roughness:sphynx?0.62:0.88,envMapIntensity:0.55});
  const un:any={cA:{value:new THREE.Color(c.a)},cB:{value:new THREE.Color(c.b)},cC:{value:new THREE.Color(c.c)},cN:{value:new THREE.Color(c.nose??0xe88f92)},uPat:{value:c.pat},uH:{value:new THREE.Vector4(b.hc.x,b.hc.y,b.hc.z,b.hr)},uNo:{value:b.nose},uBody:{value:new THREE.Vector4(b.hy,b.shape.L,b.shape.R,b.shape.earS)},uOut:{value:c.outfit||0},cO:{value:new THREE.Color(c.oc??0x2fb8ac)},cP:{value:new THREE.Color(c.od??0xffffff)},uFade:{value:1},uFlash:{value:0},uFur:{value:c.fur??1},uTime:U.uTime,uWind:U.uWind,uWetF:{value:0}};
  m.userData.u=un;m.defines={...m.defines,G_CLS:cls};
  m.onBeforeCompile=s=>{linkG(s);Object.assign(s.uniforms,un);
    s.vertexShader=(shell?'attribute float aShell;varying float vSh;\n':'')+'attribute vec3 aRest;attribute vec3 aInfo;varying vec3 vR;varying vec3 vI;varying vec3 vRN;varying float vO;uniform float uOut,uFur,uTime,uWind;uniform vec4 uBody,uH;\nfloat outMask(vec3 r,vec3 i){if(uOut<.5||i.x>=0.||i.y>.5)return 0.;float z=r.z/uBody.y;float m=smoothstep(uOut>2.5?.02:-.2,uOut>2.5?.03:-.19,z)*(1.-smoothstep(.27,.28,z))*smoothstep(uBody.x*.5,uBody.x*.52,r.y)*(1.-smoothstep(uBody.x+.13,uBody.x+.14,r.y));return m;}\n'
     +s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvR=aRest;vI=aInfo;vRN=normal;vO=outMask(aRest,aInfo);transformed+=normal*vO*.014;'+(shell?'vSh=aShell;float fl=.03*uFur*(aInfo.x>=0.?1.35:1.)*(aInfo.z>.5?mix(.35,1.,smoothstep(.12,.3,aRest.y)):1.)*(aInfo.y>.5?mix(1.,.3,smoothstep(.02,.1,aRest.z-uH.z)):1.)*(aInfo.y>1.5?.35:1.);vec3 dr=normal+vec3(0.,-.35,-.45)*aShell;transformed+=dr*fl*aShell;transformed.x+=sin(uTime*2.+aRest.z*9.)*.004*aShell*(.4+uWind);':''));
    s.fragmentShader=(shell?'varying float vSh;\n':'')+'varying vec3 vR;varying vec3 vI;varying vec3 vRN;varying float vO;uniform vec3 cA,cB,cC,cN,cO,cP;uniform vec4 uH,uBody;uniform vec3 uNo;uniform float uPat,uOut,uFade,uFlash,uFur,uTime;\n'+GLSL_NOISE+`
    float n3(vec3 p){return (vn(p.xy)+vn(p.yz+17.)+vn(p.zx+31.))/3.;}
    vec3 coat(out float rough){vec3 r=vR;vec3 h=(r-uH.xyz)/uH.w;bool head=vI.y>.5&&vI.y<1.5,ear=vI.y>1.5,tail=vI.x>=0.;float leg=vI.z;rough=.9;
      vec3 c=cA;float w=n3(r*14.);float belly=smoothstep(.1,-.65,vRN.y)*step(vI.x,-.5);if(head||ear)belly=0.;
      float muz=head?smoothstep(.95,.55,length((h-vec3(0.,-.38,.92))*vec3(.95,1.15,1.))):0.;float chest=(!head&&!ear&&!tail)?smoothstep(.16*uBody.y,.3*uBody.y,r.z)*smoothstep(.3,-.4,vRN.y)*(1.-leg):0.;
      float paw=leg*(1.-smoothstep(.055,.075,r.y+(w-.5)*.03));
      if(uPat<.5){c=mix(cA,cB,belly*.35);c*=.94+.12*w;}
      else if(uPat<1.5){c=mix(cA,cB,max(max(belly*.75,muz),max(chest*.7,paw*.6)));float st;
        if(tail)st=smoothstep(.1,.5,sin(vI.x*30.));else if(leg>.5)st=smoothstep(.2,.6,sin(r.y*62.+w*3.))*(1.-paw)*.8;
        else if(head){float f=smoothstep(.1,.7,h.y)*step(h.z,.75);st=smoothstep(.25,.6,sin(abs(h.x)*13.+h.y*1.+w*1.4+1.2))*f;st=max(st,smoothstep(.55,.8,sin(h.y*11.+abs(h.x)*6.))*smoothstep(.55,.85,abs(h.x))*(1.-muz));}
        else if(ear)st=0.;else{float q=sin(r.z*44./uBody.y+(w-.5)*7.+abs(vRN.x)*1.2);st=smoothstep(.12,.55,q)*(1.-belly*.85)*(1.-chest);st=max(st,smoothstep(.93,.985,vRN.y)*step(r.z,.25));}
        c=mix(c,cC,st*.82);}
      else if(uPat<2.5){float d=0.;if(tail)d=smoothstep(.0,.25,vI.x);if(ear)d=1.;if(leg>.5)d=1.-smoothstep(.1,.3,r.y);if(head)d=smoothstep(1.35,.45,length(h-vec3(0.,-.15,1.)));c=mix(mix(cA,cB,belly*.5),cC,d);}
      else if(uPat<3.5){c=mix(cA*(.95+.1*w),cB,step(.5,max(max(chest*1.3,paw*1.2),max(muz*1.25,belly*smoothstep(-.1,.2,r.z)*.9))));}
      else if(uPat<4.5){float a=vn(r.zy*7.+r.x*4.),b2=vn(r.zx*6.5+11.);c=cB;c=mix(c,cA,smoothstep(.5,.53,a+.12*vRN.y));c=mix(c,cC,smoothstep(.56,.59,b2+.1*vRN.y));c=mix(c,cB,step(.5,max(muz,paw)));}
      else if(uPat<5.5){c=mix(cA*(.9+.25*w),cB,belly*.5);if(tail)c=mix(cB,cC,smoothstep(-.1,.1,sin(vI.x*32.)));if(paw>.4||leg>.5&&r.y<.12)c=cC;if(head){float m=smoothstep(.34,.22,abs(h.y-.12+abs(h.x)*.35));c=mix(c,cB,smoothstep(.5,.35,abs(h.y-.42+abs(h.x)*.2))*step(.2,h.z));c=mix(c,cC,m*step(.1,h.z));c=mix(c,cB,muz*step(h.y,-.1));}}
      else if(uPat<6.5){c=mix(cA,cB,belly*.6);float a=1.;for(int i=0;i<2;i++){vec2 q=(i==0?r.zy:r.zx)*11.;vec2 g=floor(q);vec2 o=vec2(h21(g),h21(g+7.))*.5+.25;a=min(a,length(fract(q)-o)-.12-.16*h21(g+3.));}c=mix(c,cC,smoothstep(.03,.0,a)*(1.-muz));if(ear)c=cC;}
      else if(uPat<7.5){c=mix(cA,cB,max(belly*.7,max(chest*.6,muz*.0)));float s=smoothstep(-.1,.35,vRN.y+(w-.5)*.5);if(tail)s=.7+.3*step(.7,vI.x);if(leg>.5)s=0.;if(head)s=max(smoothstep(.3,.6,h.y)*.7,muz);if(ear)s=1.;c=mix(c,cC,s);}
      else{c=mix(cA,cB,smoothstep(.2,-.8,vRN.y)*.7);c=mix(c,cC,smoothstep(.2,1.,vRN.y)*.5);if(head)c=mix(c,cB,muz*.6);}
      c*=.9+.2*vn(vec2(r.z*60.,(r.y+r.x)*190.));
      if(ear&&vRN.z>.45)c=mix(cN,c*.8,.25);
      if(head){float nd=length((r-uH.xyz-uNo)*vec3(1.,1.35,.7))/uH.w;float ns=smoothstep(.17,.13,nd);c=mix(c,cN*.85,ns);rough=mix(rough,.25,ns);
        float mx=abs(r.x)/uH.w,my=(r.y-uH.y-uNo.y)/uH.w;float ln=smoothstep(.022,.008,mx)*step(-.33,my)*step(my,-.05);float sm=smoothstep(.03,.01,abs(my+.33-mx*mx*1.6+mx*.12))*step(mx,.34);if(vRN.z>.15)c=mix(c,vec3(.12,.06,.06),max(ln,sm)*.8);}
      if(uFur<.01){float wr=sin(r.z*70.+w*9.)*.5+.5;c*=.9+.1*wr;rough=.55;}
      if(vO>.5){float z=r.z/uBody.y;c=cO;if(uOut<1.5){c=mix(c,cP,step(abs(z-.02),.016)+step(abs(z+.1),.016));}else if(uOut<2.5){vec2 q=vec2(r.z,r.y+r.x)*16.;vec2 g=floor(q);float f=length(fract(q)-.5-.2*(vec2(h21(g),h21(g+5.))-.5));c=mix(c,cP,smoothstep(.34,.3,f+.1*sin(atan(fract(q.y)-.5,fract(q.x)-.5)*5.)));}else if(uOut<3.5){c=mix(c,cP,step(abs(r.x),.012));}else if(uOut<4.5){c=mix(c,vec3(.95,.85,.2),step(abs(z-.05),.02));c=mix(c,cP,step(.9,vRN.y)*step(abs(z-.0),.05));}else{c=mix(c,cP,step(.5,fract(r.y*22.)));}rough=.75;}
      return c;}
    `+s.fragmentShader.replace('#include <color_fragment>',`float cr;vec3 cc=coat(cr);
     ${shell?`if(vO>.02||uFur<.01)discard;vec3 q=vR*215.;vec3 id=floor(q);float hh=h21(id.xy+id.z*7.3);vec3 fq=fract(q)-.5;if(vSh>.35+hh*.75||length(fq)>.72-.42*vSh)discard;cc*=.66+.62*vSh;`:'cc*=mix(1.,.8,step(.01,uFur)*(1.-step(.02,vO)));'}
     diffuseColor.rgb=cc;if(uFade<.99){float dn=h21(floor(gl_FragCoord.xy));if(dn>uFade)discard;}`)
     .replace('#include <roughnessmap_fragment>','float roughnessFactor=cr;')
     .replace('#include <opaque_fragment>','float rim=pow(1.-clamp(dot(normalize(vViewPosition),normal),0.,1.),3.);outgoingLight+=cc*rim*.4*(ambientLightColor+.25);outgoingLight=mix(outgoingLight,vec3(2.2,.5,.4),uFlash);\n#include <opaque_fragment>');};
  m.customProgramCacheKey=()=>'coat'+shell+cls;return m;
}
function eyeMat(iris:number,lid:THREE.Color,cls='.25'){const u:any={uI:{value:new THREE.Color(iris)},uP:{value:0.5},uB:{value:0},uL:{value:new THREE.Vector2()},uF:{value:lid},uSq:{value:0},uNight:U.uNight,uFade:{value:1}};
  const m=new THREE.MeshStandardMaterial({roughness:0.06,envMapIntensity:1.6});m.userData.u=u;m.defines={...m.defines,G_CLS:cls};
  m.onBeforeCompile=s=>{linkG(s);Object.assign(s.uniforms,u);s.vertexShader='attribute vec3 aE;varying vec3 vE;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvE=aE;');
    s.fragmentShader='varying vec3 vE;uniform vec3 uI,uF;uniform float uP,uB,uSq,uNight,uFade;uniform vec2 uL;float eg;\n'+s.fragmentShader.replace('#include <color_fragment>',`vec2 e=vE.xy-uL*.35;float r=length(e);float a=atan(e.y,e.x);vec3 ic=uI*(.55+.75*smoothstep(-.6,.5,-e.y))*(.9+.14*sin(a*24.));ic=mix(ic,uI*.25,smoothstep(.62,.78,r));
      float pw=uP>1.?.52:mix(.09,.5,uP);float pl=smoothstep(.02,-.02,length(e*vec2(1./pw,1./uP>1.?.52:mix(.62,.55,uP)))*pw-pw);vec3 k=mix(ic,vec3(.01),pl);k=mix(k,vec3(.05,.03,.03),smoothstep(.8,.84,r));
      float hl=smoothstep(.17,.13,length(vE.xy-vec2(-.24,.36)))+.6*smoothstep(.08,.05,length(vE.xy-vec2(.22,-.2)));k=mix(k,vec3(1.),clamp(hl,0.,1.));eg=(1.-pl)*.22+hl*.9;
      float lt=mix(.86,-.15,max(uB,uSq*.55)),lb=mix(-.9,-.12,max(uB,uSq*.45));float ld=max(step(lt+vE.x*0.-abs(vE.x)*.12*uSq,vE.y),step(vE.y,lb));if(ld>.5){k=uF*.7;eg=0.;}
      diffuseColor.rgb=k;if(uFade<.99){if(fract(sin(dot(floor(gl_FragCoord.xy),vec2(12.9,78.2)))*43758.5)>uFade)discard;}`).replace('#include <emissivemap_fragment>','totalEmissiveRadiance+=diffuseColor.rgb*eg*(1.+uNight*1.2);');};
  m.customProgramCacheKey=()=>'eye'+cls;return m;}

/* ---------- accessories ---------- */
export const HATS=['none','cap','beanie','fedora','crown','party','sunhat','police','cowboy','headset'];
export const GLASSES=['none','shades','aviators','round','visor'];
export const OUTFITS=['None','Racing vest','Hawaiian shirt','Tuxedo bib','Hi-vis vest','Striped sweater'];
function headGear(hat:string,gl:string,hr:number,sc:number,eyeY:number){const k=new Kit(),s=sc;
  const top=hr*0.86;
  if(hat==='cap'){k.add(new THREE.SphereGeometry(0.098*s,16,8,0,TAU,0,1.5),0xff5c4f,0,top-0.045*s,0.0,0,0,0,1.08,0.8,1.05).box(0xffffff,0,top-0.02*s,0.125*s,0.13*s,0.012*s,0.11*s,0,0.15);}
  else if(hat==='beanie'){k.add(new THREE.SphereGeometry(0.105*s,16,8,0,TAU,0,1.6),0x2fb8ac,0,top-0.045*s,-0.005,0,0,0,1.05,0.95,1).cyl(0xffc45a,0,top-0.045*s,0,0.11*s,0.112*s,0.035*s,18).ball(0xffc45a,0,top+0.06*s,0,0.026*s);}
  else if(hat==='fedora'||hat==='cowboy'){const c=hat==='fedora'?0x3a3550:0x9a6a3f;k.cyl(c,0,top-0.02*s,0,0.17*s,0.175*s,0.01*s,20).cyl(c,0,top+0.035*s,0,0.075*s,0.1*s,0.1*s,16).cyl(hat==='fedora'?0xff5c9e:0xf2d9a8,0,top+0.0*s,0,0.1*s,0.102*s,0.022*s,16);if(hat==='cowboy')for(const q of [1,-1])k.box(c,q*0.165*s,top+0.005*s,0,0.02*s,0.05*s,0.26*s,0,0,-q*0.5);}
  else if(hat==='crown'){k.glow(0.15).cyl(0xffc62e,0,top+0.01*s,0,0.085*s,0.075*s,0.045*s,10);for(let i=0;i<6;i++){const a=i/6*TAU;k.add(new THREE.ConeGeometry(0.022*s,0.05*s,5),0xffc62e,Math.cos(a)*0.078*s,top+0.055*s,Math.sin(a)*0.078*s).ball(i%2?0xff4f7a:0x4fd8ff,Math.cos(a)*0.086*s,top+0.012*s,Math.sin(a)*0.086*s,0.011*s,1,6);}}
  else if(hat==='party'){k.add(new THREE.ConeGeometry(0.06*s,0.17*s,14),0xff5c9e,0,top+0.06*s,0).ball(0xffc45a,0,top+0.15*s,0,0.022*s).cyl(0x2fb8ac,0,top+0.035*s,0,0.04*s,0.045*s,0.018*s,14);}
  else if(hat==='sunhat'){k.cyl(0xf0dca8,0,top-0.02*s,0,0.2*s,0.215*s,0.01*s,22).add(new THREE.SphereGeometry(0.09*s,14,8,0,TAU,0,1.5),0xf0dca8,0,top-0.015*s,0).cyl(0xff7a66,0,top-0.002*s,0,0.092*s,0.094*s,0.024*s,16);}
  else if(hat==='police'){k.cyl(0x23365e,0,top+0.015*s,0,0.12*s,0.085*s,0.05*s,16).cyl(0x16233f,0,top-0.018*s,0,0.088*s,0.09*s,0.03*s,16).box(0x10151f,0,top-0.03*s,0.09*s,0.12*s,0.01*s,0.07*s,0,0.25).ball(0xffc62e,0,top+0.01*s,0.1*s,0.018*s,1,6);}
  else if(hat==='headset'){k.add(new THREE.TorusGeometry(0.125*s,0.012*s,6,20,Math.PI),0x2a2f3a,0,0.02*s,0).cyl(0xff5c9e,0.13*s,0.01*s,0,0.04*s,0.04*s,0.03*s,12,0,Math.PI/2).cyl(0xff5c9e,-0.13*s,0.01*s,0,0.04*s,0.04*s,0.03*s,12,0,Math.PI/2);}
  if(gl&&gl!=='none'){const z=hr*0.98,y=eyeY,c=gl==='shades'?0x15151c:gl==='aviators'?0x3a5a4a:gl==='round'?0xe08ab8:0x2ee6d6;if(gl==='visor')k.glow(1.5);
    if(gl==='visor')k.add(new THREE.CylinderGeometry(hr*1.12,hr*1.12,0.04*s,18,1,true,-0.95,1.9),c,0,y,0.01*s);
    else for(const q of [1,-1]){if(gl==='shades')k.box(c,q*0.052*s,y,z,0.076*s,0.044*s,0.012*s,q*0.32);else k.cyl(c,q*0.052*s,y-(gl==='aviators'?0.004:0),z,0.036*s,0.036*s,0.012*s,14,Math.PI/2);k.box(gl==='aviators'?0xd8b04a:0x2a2a30,q*0.105*s,y+0.008*s,z*0.52,0.006*s,0.008*s,0.12*s,q*0.25);}
    if(gl!=='visor')k.box(gl==='aviators'?0xd8b04a:0x2a2a30,0,y+0.008*s,z+0.012*s,0.04*s,0.008*s,0.008*s);}
  return k.parts.length?k.build():null;}

/* ---------- rig ---------- */
export interface AS{ speed:number; turn:number; ground:boolean; vy:number; climb:number; crouch:number; sit:number; seat:number; sleep:number; dance:number; ko:number; atk:number; atkT:number; lookY:number; lookP:number; talk:number; aim:number; slope:number; roll:number; swim:number; cower:number; phone:number; angry:number; pounce:number; spin:number }
export const newAS=():AS=>({speed:0,turn:0,ground:true,vy:0,climb:0,crouch:0,sit:0,seat:0,sleep:0,dance:0,ko:0,atk:0,atkT:9,lookY:0,lookP:0,talk:0,aim:0,slope:0,roll:0,swim:0,cower:0,phone:0,angry:0,pounce:0,spin:0});
const q1=new THREE.Quaternion(),q2=new THREE.Quaternion(),q3=new THREE.Quaternion(),qi=new THREE.Quaternion(),e1=new THREE.Euler(),mH=new THREE.Matrix4(),mS=new THREE.Matrix4(),mC=new THREE.Matrix4(),mi=new THREE.Matrix4(),mt=new THREE.Matrix4(),t1=v(0,0,0),t2=v(0,0,0),t3=v(0,0,0),t4=v(0,0,0),d1=v(0,0,0),one=v(1,1,1);
export class Animal{
  root=new THREE.Group();mesh:THREE.SkinnedMesh;bones:THREE.Bone[]=[];b:Built;mat:THREE.Material;eyes:THREE.Mesh;eu:any;cu:any;gear:THREE.Mesh;collar:THREE.Mesh;shell:THREE.SkinnedMesh;mount=new THREE.Group();
  round=false;ph=Math.random();blink=1+Math.random()*4;t=Math.random()*100;sq=0;sqv=0;
  // smoothed pose
  py=0;pp=0;pr=0;sb=0;hy=0;hp=0;sit=0;seat=0;ko=0;cl=0;cr=0;sl=0;da=0;air=0;sw=0;ty=0;pupil=0.4;cw=0;tailY:number[]=[0,0,0,0,0,0];spd=0;lastGround=true;
  constructor(public shape:Shape,public coat:Coat,res=0.026,shells=0){
    this.b=sculpt(shape,res);const J=this.b.J,cls=shells?'.5':'.25',gm=shells?gearMat:moveMat;this.round=!['tabby','persian','black','coon','siamese','sphynx','fox'].includes(shape.id);
    for(let i=0;i<28;i++){const b=new THREE.Bone();this.bones.push(b);const p=PAR[i];if(p<0)b.position.copy(J[i]);else{b.position.copy(J[i]).sub(J[p]);this.bones[p].add(b);}}
    this.mat=coatMat(this.b,coat,false,cls);this.cu=(this.mat as any).userData.u;
    this.mesh=new THREE.SkinnedMesh(this.b.geo,this.mat);this.mesh.add(this.bones[0]);this.bones[0].updateMatrixWorld(true);const sk=new THREE.Skeleton(this.bones);this.mesh.bind(sk,new THREE.Matrix4());caster(this.mesh);this.mesh.receiveShadow=true;this.mesh.boundingSphere=new THREE.Sphere(v(0,0.4,0),1.6);
    if(shells&&(coat.fur??1)>0){const g=new THREE.InstancedBufferGeometry();for(const k in this.b.geo.attributes)g.setAttribute(k,this.b.geo.attributes[k]);g.setIndex(this.b.geo.index);const a=new Float32Array(shells);for(let i=0;i<shells;i++)a[i]=(i+1)/shells;g.setAttribute('aShell',new THREE.InstancedBufferAttribute(a,1));g.instanceCount=shells;
      const sm=coatMat(this.b,coat,true,cls);Object.assign((sm as any).userData.u,{uFlash:this.cu.uFlash,uFade:this.cu.uFade});this.shell=new THREE.SkinnedMesh(g,sm);this.shell.bind(sk,new THREE.Matrix4());this.shell.frustumCulled=false;this.shell.receiveShadow=true;this.root.add(this.shell);noReflect.push(this.shell);}
    const lid=new THREE.Color(coat.pat===2||coat.pat===5?coat.c:coat.a);const em=eyeMat(coat.eye,lid,cls);this.eu=em.userData.u;this.eu.uFade=this.cu.uFade;this.eyes=new THREE.Mesh(this.b.eyeGeo,em);this.bones[4].add(this.eyes);
    const ge=headGear(coat.hat||'none',coat.glasses||'none',this.b.hr,shape.head,0.022*shape.head);if(ge){this.gear=new THREE.Mesh(ge,gm);caster(this.gear);this.bones[4].add(this.gear);}
    if(coat.collar){const k=new Kit(),r=0.094*lerp(1,shape.R,0.85)+0.022*(coat.fur||0);k.add(new THREE.TorusGeometry(r,0.016,6,24),coat.collar,0,0,0,Math.PI/2-0.65).ball(0xffc62e,0,-0.035-r*0.4,r*0.85,0.02,1,8);this.collar=new THREE.Mesh(k.build(),gm);this.collar.position.set(0,0.035,0.03);this.bones[3].add(this.collar);}
    if(shells){const p:number[]=[],mz=0.088*shape.head+0.02;for(const s of [1,-1])for(let i=0;i<4;i++){const y=-0.035+i*0.009-0.01;p.push(s*0.03*shape.head,y*shape.head,mz,s*(0.17+0.02*(i%2))*shape.head,(y*1.2+(i-1.5)*0.026)*shape.head,mz-0.02);}const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(p,3));this.bones[4].add(new THREE.LineSegments(g,new THREE.LineBasicMaterial({color:0xffffff,transparent:true,opacity:0.6})));}
    this.mount.position.set(0,0.125*shape.R,0.02);this.bones[1].add(this.mount);
    this.root.add(this.mesh);this.root.scale.setScalar(shape.s);
  }
  dispose(){this.root.removeFromParent();this.mat.dispose();(this.eyes.material as any).dispose();this.gear?.geometry.dispose();this.collar?.geometry.dispose();if(this.shell){const i=noReflect.indexOf(this.shell);if(i>=0)noReflect.splice(i,1);(this.shell.material as any).dispose();this.shell.geometry.dispose();}this.mesh.skeleton.dispose();}
  set flash(x:number){this.cu.uFlash.value=x;} set fade(x:number){this.cu.uFade.value=x;}
  squash(a:number){this.sqv+=a;}
  private leg(par:THREE.Matrix4,pj:THREE.Vector3,S:number,E:number,W:number,P:number,tx:number,ty:number,tz:number,pole:number,flex:number){
    // Two-bone IK in the parent's space, then keep the paw level
    const J=this.b.J,B=this.bones;mi.copy(par).invert();const T=t1.set(tx,ty,tz).applyMatrix4(mi);const s=t2.copy(J[S]).sub(pj);
    const ru=t3.copy(J[E]).sub(J[S]),a=ru.length(),rl=t4.copy(J[W]).sub(J[E]),b=rl.length();ru.divideScalar(a);rl.divideScalar(b);
    d1.copy(T).sub(s);let d=d1.length();const mxl=a+b-0.002;if(d>mxl)d=mxl;const mnl=Math.abs(a-b)+0.012;if(d<mnl)d=mnl;d1.normalize();
    const ca=clamp((a*a+d*d-b*b)/(2*a*d),-1,1),sa=Math.sqrt(1-ca*ca);
    // pole perpendicular to the limb direction, in the parent's yz plane
    let px=0,py=-d1.z*0+0,pz=pole;const dp=px*d1.x+py*d1.y+pz*d1.z;px-=d1.x*dp;py-=d1.y*dp;pz-=d1.z*dp;const pl=Math.hypot(px,py,pz)||1;px/=pl;py/=pl;pz/=pl;
    const ex=d1.x*ca*a+px*sa*a,ey=d1.y*ca*a+py*sa*a,ez=d1.z*ca*a+pz*sa*a;
    const nu=v(ex/a,ey/a,ez/a),nl=v(d1.x*d-ex,d1.y*d-ey,d1.z*d-ez).normalize();
    q1.setFromUnitVectors(ru,nu);q2.setFromUnitVectors(rl,nl);B[S].quaternion.copy(q1);B[E].quaternion.copy(qi.copy(q1).invert().multiply(q2));
    if(P>=0){ q3.setFromRotationMatrix(par);q3.multiply(q2).invert();e1.set(flex,0,0);qi.setFromEuler(e1);B[W].quaternion.copy(q3).multiply(qi); }
  }
  update(dt:number,s:AS){
    const B=this.bones,J=this.b.J,sh=this.shape,hy=this.b.hy;this.t+=dt;const t=this.t,D=(a:number,b:number,k:number)=>damp(a,b,k,dt);
    const sp=Math.abs(s.speed)/sh.s;this.spd=D(this.spd,sp,12);const run=smooth(5.5,8.5,this.spd),mv=smooth(0.05,0.8,this.spd);
    this.sit=D(this.sit,s.sit,6);this.seat=D(this.seat,s.seat,10);this.ko=D(this.ko,s.ko,7);this.cl=D(this.cl,s.climb,12);this.cr=D(this.cr,s.crouch,12);this.sl=D(this.sl,s.sleep,3);this.da=D(this.da,s.dance,6);this.air=D(this.air,s.ground||s.climb||s.swim?0:1,14);this.sw=D(this.sw,s.swim,6);this.cw=D(this.cw,s.cower,8);
    // stride: longer and quicker with speed
    const stride=lerp(0.42,1.35,smooth(0.5,10,this.spd))*lerp(1,sh.leg,0.6),freq=this.cl>0.5?Math.abs(s.speed)*2.2:this.spd/stride;this.ph=(this.ph+freq*dt)%1;const ph=this.ph;
    const duty=lerp(0.62,0.38,smooth(1,8,this.spd));
    // squash spring
    this.sqv+=(-this.sq*190-this.sqv*15)*dt;this.sq=clamp(this.sq+this.sqv*dt,-0.32,0.3);const sq=this.sq;this.root.scale.set(sh.s*(1-sq*0.5),sh.s*(1+sq),sh.s*(1-sq*0.5));
    const br=Math.sin(t*2.1)*0.004,gal=Math.sin(ph*TAU);
    const beat=Math.sin(t*TAU*2),dn=this.da,seat=this.seat,sit=Math.max(this.sit,seat),ko=this.ko,cl=this.cl,air=this.air;
    let atk=0,atkS=0;if(s.atkT<0.32){const k=s.atkT/0.32;atk=Math.sin(Math.min(1,k*1.35)*Math.PI);atkS=s.atk%2?1:-1;}
    let by=br+(Math.abs(Math.sin(ph*TAU*(run>0.5?1:2)))*lerp(0.018,0.055,run)-0.01)*mv*(1-air);by-=this.cr*0.17*sh.leg+this.cw*0.2;by-=sit*(0.13+0.05*seat)*sh.leg;by-=this.sl*(hy-0.13*sh.R);by-=ko*(hy-0.12*sh.R);by-=this.sw*0.1;by+=dn*(0.1+0.03*Math.abs(beat));
    const flexG=gal*0.3*run*mv*(1-air);
    let pitch=-s.slope+ -clamp(s.vy*0.035,-0.5,0.45)*air+Math.cos(ph*TAU)*0.09*run*mv*(1-air);pitch+=-sit*lerp(0.55,0.95,seat)-dn*1.15;pitch-=atk*0.18;pitch-=s.aim*0.0;
    const roll=clamp(-s.turn*0.05*this.spd*0.35,-0.28,0.28)*(1-air)+s.roll+ko*1.45+dn*Math.sin(t*TAU)*0.14;
    this.pp=D(this.pp,pitch*(1-ko),16);this.pr=D(this.pr,roll,12);
    const spinB=s.spin;
    // hips, spine, chest
    e1.set(this.pp+flexG*0.5+atk*0.1,Math.sin(ph*TAU)*0.05*mv*(1-run)+dn*Math.sin(t*TAU*2)*0.2+spinB,this.pr);B[0].quaternion.setFromEuler(e1);B[0].position.set(dn*Math.sin(t*TAU)*0.05,J[0].y+by-(air*s.pounce)*0.02,J[0].z+sit*0.05+dn*0.16);
    e1.set(-flexG*0.55+this.sl*0.1+this.cr*0.06+sit*0.12-this.cw*0.15,clamp(s.turn*0.12,-0.35,0.35)*mv+this.sl*0.75+Math.sin(ph*TAU+1)*0.04*mv+ko*0.2,0);B[1].quaternion.setFromEuler(e1);
    e1.set(-flexG*0.55-this.sl*0.05+sit*0.1-atk*0.15-this.cr*0.05,clamp(s.turn*0.12,-0.35,0.35)*mv+this.sl*0.75+atk*atkS*0.35,dn*Math.sin(t*TAU*2+1)*0.12);B[2].quaternion.setFromEuler(e1);
    mH.compose(B[0].position,B[0].quaternion,one);mt.compose(B[1].position,B[1].quaternion,one);mS.multiplyMatrices(mH,mt);mt.compose(B[2].position,B[2].quaternion,one);mC.multiplyMatrices(mS,mt);
    // neck and head hold steady and look around
    const idle=1-mv,ly=clamp(s.lookY,-1.15,1.15),lp=clamp(s.lookP,-0.7,0.7);const tot=this.pp;const bob=Math.sin(ph*TAU*2)*0.03*mv;
    e1.set(-tot*0.45*(1-ko)+flexG*0.2+run*0.18*mv+this.sl*0.35-lp*0.35+this.cr*0.22+bob+cl*0.0,ly*0.4+this.sl*0.5+Math.sin(t*0.4)*0.08*idle,-this.pr*0.4*(1-ko));B[3].quaternion.setFromEuler(e1);
    e1.set(-tot*0.5*(1-ko)-run*0.18*mv-lp*0.55+this.sl*0.25-this.cr*0.15-bob+s.talk*Math.sin(t*17)*0.05+dn*beat*0.16+atk*0.1+this.cw*0.5,ly*0.55+this.sl*0.35+Math.sin(t*0.53+1)*0.1*idle,-this.pr*0.45*(1-ko)+Math.sin(t*0.31)*0.05*idle+ko*Math.sin(t*3)*0.06+s.phone*0.25);B[4].quaternion.setFromEuler(e1);
    e1.set(s.talk*(0.12+0.16*Math.abs(Math.sin(t*15)))+(s.angry>0.5?0.18:0)+atk*0.3,0,0);B[27].quaternion.setFromEuler(e1);
    // ears swivel, flatten when scared or fast
    const fl=Math.max(run*0.55,s.angry*1.0,this.cw,air*0.35,ko);const tw=(k:number)=>Math.max(0,Math.sin(t*0.9+k*2.1)*8-7.2)*Math.sin(t*34)*0.35;
    e1.set(-fl*0.75,0.12-fl*0.5+tw(0),-fl*0.5);B[5].quaternion.setFromEuler(e1);e1.set(-fl*0.75,-0.12+fl*0.5+tw(1),fl*0.5);B[6].quaternion.setFromEuler(e1);
    // tail: spring towards a mood pose, lagging turns
    const up=lerp(lerp(0.16,-0.02,run),0.34,(this.air*0.4+(1-mv)*0.35))*(sh.tailR>0?1:1)-this.cr*0.12-this.cw*0.3+s.angry*0.2-this.sl*0.1-sit*0.05+dn*0.15;this.ty=D(this.ty,clamp(-s.turn*0.16,-0.5,0.5),6);
    for(let i=0;i<6;i++){const w=Math.sin(t*(1.7+mv*2.6)-i*0.75)*(0.1+0.07*i/5)*(1-ko)*(1+s.angry*1.2);this.tailY[i]=D(this.tailY[i],this.ty+w+this.sl*0.42,14-i*1.5);const cv=(i===5?-0.35:i===4?-0.1:0)*idle*(1-sit);e1.set((i===0?up*1.4+ -this.pp*0.6:up)*(1-ko)+cv+Math.cos(t*1.3-i*0.6)*0.035+(sit&&i<2?-sit*0.25:0),this.tailY[i],0);B[7+i].quaternion.setFromEuler(e1);}
    // legs
    const pts:[number,number,number,number,number,number][]=[[13,14,15,0,1,0],[16,17,18,0,-1,0],[19,20,21,1,1,22],[23,24,25,1,-1,26]];
    // phase offsets: walk (4-beat) -> trot (diagonal) -> gallop
    const tr=smooth(1.6,3,this.spd);
    for(let k=0;k<4;k++){const L=pts[k],hind=L[3]===1,sd=L[4];const wk=[0.25,0.75,0.0,0.5][k],tt=[0.0,0.5,0.5,0.0][k],gg=[0.5,0.62,0.0,0.12][k];
      let off=wk;if(tr>0)off=lerp(wk,k===0?0.0:k===1?0.5:k===2?0.5*tr:0.5+0.5*tr,tr);if(run>0.02)off=lerp(tt,gg,run);
      const p=(ph+off)%1,stL=Math.min(this.spd*duty/Math.max(freq,0.01),0.56*sh.leg)*mv;let z=0,y=0,fx=0;
      if(p<duty){z=stL*(0.5-p/duty);}else{const q=(p-duty)/(1-duty);z=stL*(-0.5+q-Math.sin(q*TAU)*0.08);y=Math.sin(q*Math.PI)*lerp(0.065,0.15,run)*mv;fx=Math.sin(q*Math.PI)*0.9*mv;}
      if(s.speed<0)z=-z;const rest=J[hind?L[5]:L[2]];let X=rest.x,Y=rest.y+y,Zz=rest.z+z;
      if(!hind&&s.turn)X+=clamp(s.turn*0.02,-0.05,0.05)*mv;
      // state overlays
      if(air>0.01){const st=s.vy>0?1:0.4;const ax=X*1.05,ay=hy-lerp(0.24,0.33,st)*sh.leg+(hind?-0.03:0.09)*(s.vy>0?1:-0.4),az=rest.z+(hind?-0.2*st:0.17*st)+(s.pounce?(hind?-0.1:0.14):0);X=lerp(X,ax,air);Y=lerp(Y,ay+by,air);Zz=lerp(Zz,az,air);}
      if(cl>0.01){const c=Math.sin((ph+(k===0||k===3?0:0.5))*TAU);const cy=0.05,cz=rest.z+c*0.13;X=lerp(X,X*1.35,cl);Y=lerp(Y,cy+Math.max(0,Math.cos((ph+(k===0||k===3?0:0.5))*TAU))*0.05,cl);Zz=lerp(Zz,cz,cl);}
      if(sit>0.01){if(hind){Zz=lerp(Zz,rest.z+0.13,sit);X=lerp(X,X*1.3,sit);}else if(seat>0.01){X=lerp(X,sd*0.09,seat);Y=lerp(Y,hy+0.17,seat);Zz=lerp(Zz,rest.z+0.14,seat);}else Zz=lerp(Zz,rest.z-0.05,sit);}
      if(dn>0.01){if(hind){X=lerp(X,X*1.3,dn);Zz=lerp(Zz,rest.z+0.12,dn);Y=lerp(Y,rest.y+Math.max(0,Math.sin(t*TAU+(sd>0?0:Math.PI)))*0.07,dn);}else{X=lerp(X,sd*(0.16+0.05*Math.sin(t*TAU*2)),dn);Y=lerp(Y,hy+0.3+0.12*Math.sin(t*TAU*2+(sd>0?0:Math.PI)),dn);Zz=lerp(Zz,0.12,dn);}}
      if(this.sl>0.01){X=lerp(X,sd*0.05+0.06,this.sl);Y=lerp(Y,0.03,this.sl);Zz=lerp(Zz,rest.z+(hind?0.16:-0.1),this.sl);}
      if(ko>0.01){X=lerp(X,0.3+0.02*Math.sin(t*5+k),ko);Y=lerp(Y,sd>0?0.05:0.15,ko);Zz=lerp(Zz,rest.z+(hind?-0.08:0.1),ko);}
      if(this.sw>0.01){const c=Math.sin(t*9+(k%3?Math.PI:0));Y=lerp(Y,0.1+c*0.05,this.sw);Zz=lerp(Zz,rest.z+Math.cos(t*9+(k%3?Math.PI:0))*0.12,this.sw);}
      if(atk>0.01&&!hind&&sd===atkS){X=lerp(X,sd*0.05-atkS*0.14*(s.atkT/0.32),atk);Y=lerp(Y,hy+0.12,atk);Zz=lerp(Zz,rest.z+0.33,atk);fx=-0.6*atk;}
      if(s.phone>0.5&&!hind&&sd>0){X=0.1;Y=hy+0.16;Zz=rest.z+0.13;}
      if(hind){const h=0.09+fx*0.02;this.leg(mH,J[0],L[0],L[1],L[2],-1,X,Y+h,Zz-0.055-fx*0.05,1,0);
        // metatarsal points from hock to paw; compute relative to shin
        const R=q3.setFromRotationMatrix(mH).multiply(q1.copy(B[L[0]].quaternion)).multiply(B[L[1]].quaternion).invert();const rd=t3.copy(J[L[5]]).sub(J[L[2]]).normalize();const nd=t4.set(0,-(h),0.055+fx*0.05).normalize();if(ko>0.3)nd.set(0,-0.6,-0.6).normalize();q2.setFromUnitVectors(rd,nd);B[L[2]].quaternion.copy(R).multiply(q2);e1.set(fx*0.9,0,0);B[L[5]].quaternion.copy(q2.invert()).multiply(q1.setFromEuler(e1));}
      else this.leg(mC,J[2],L[0],L[1],L[2],1,X,Y,Zz,-1,fx*0.8+(cl>0.5?-0.5:0));
    }
    // eyes
    this.blink-=dt;if(this.blink<-0.13)this.blink=1.5+Math.random()*4;const bl=this.blink<0?Math.sin((-this.blink/0.13)*Math.PI):0;this.eu.uB.value=Math.max(bl,this.sl>0.4?1:0,ko>0.5?1:0);this.eu.uSq.value=D(this.eu.uSq.value,Math.max(s.angry,this.cr*0.25),8);this.pupil=D(this.pupil,clamp01(0.18+U.uNight.value*0.55+s.crouch*0.35+this.air*0.3+s.cower*0.4),4);this.eu.uP.value=this.round?2:this.pupil;this.eu.uL.value.set(clamp(ly*0.5,-0.4,0.4)+Math.sin(t*0.7)*0.12*idle,clamp(lp,-0.3,0.3));
  }
  /** World position of the head bone. */
  headPos(o:THREE.Vector3){return this.bones[4].getWorldPosition(o);}
}
