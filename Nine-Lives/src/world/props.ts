import * as THREE from 'three';
import { onlyWater } from './geo';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { props, Prop, signals } from './city';
import { propMat, leafMat, leafDepth } from './materials';
import { casters, setStaticFill, solidDepth } from './light';
import { hash2, rng } from '../core/util';

type G=THREE.BufferGeometry;
/** Tiny modelling kit: every call adds a coloured primitive. */
export class Kit{ parts:G[]=[]; em=0;
  add(g:G,c:number,x=0,y=0,z=0,rx=0,ry=0,rz=0,sx=1,sy=1,sz=1){
    if(g.index)g=g.toNonIndexed();g.deleteAttribute('uv');
    g.applyMatrix4(new THREE.Matrix4().compose(new THREE.Vector3(x,y,z),new THREE.Quaternion().setFromEuler(new THREE.Euler(rx,ry,rz)),new THREE.Vector3(sx,sy,sz)));
    const n=g.attributes.position.count,k=new THREE.Color(c),a=new Float32Array(n*3),e=new Float32Array(n).fill(this.em);for(let i=0;i<n;i++){a[i*3]=k.r;a[i*3+1]=k.g;a[i*3+2]=k.b;}
    g.setAttribute('color',new THREE.BufferAttribute(a,3));g.setAttribute('aEm',new THREE.BufferAttribute(e,1));if(!g.attributes.aLf)g.setAttribute('aLf',new THREE.BufferAttribute(new Float32Array(n*3),3));this.parts.push(g);return this;}
  /** Leaf card: a w x h quad at p facing n, with shading normals pointing away from the crown centre. sp = atlas sprite + 1. */
  card(c:number,p:THREE.Vector3,n:THREE.Vector3,w:number,h:number,sp:number,ctr:THREE.Vector3,roll=0,shade=1){const t=new THREE.Vector3(0,1,0).cross(n);if(t.lengthSq()<.01)t.set(1,0,0);t.normalize().applyAxisAngle(n,roll);const b=new THREE.Vector3().crossVectors(n,t),P:number[]=[],N:number[]=[],U:number[]=[],C:number[]=[],k=new THREE.Color(c).multiplyScalar(shade);
    for(const [u,v] of [[0,0],[1,0],[1,1],[0,0],[1,1],[0,1]]){const q=p.clone().addScaledVector(t,(u-.5)*w).addScaledVector(b,(v-.5)*h);P.push(q.x,q.y,q.z);const m=q.clone().sub(ctr).normalize();m.y+=.35;m.normalize();N.push(m.x,m.y,m.z);U.push(u,v,sp);C.push(k.r,k.g,k.b);}
    return this.raw(P,N,C,U);}
  raw(P:number[],N:number[],C:number[],U:number[]){const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(P,3));g.setAttribute('normal',new THREE.Float32BufferAttribute(N,3));g.setAttribute('color',new THREE.Float32BufferAttribute(C,3));g.setAttribute('aEm',new THREE.BufferAttribute(new Float32Array(P.length/3),1));g.setAttribute('aLf',new THREE.Float32BufferAttribute(U,3));this.parts.push(g);return this;}
  /** A crown made of leaf clumps: centre, radius, card count. */
  crown(cs:number[],x:number,y:number,z:number,r:number,n:number,size:number,rn:()=>number,sp=1,flat=.8){const ctr=new THREE.Vector3(x,y-r*.25,z);for(let i=0;i<n;i++){const a=i*2.39996+rn(),h=1-2*(i+.5)/n,q=Math.sqrt(1-h*h),d=r*(.62+.38*rn()),p=new THREE.Vector3(x+Math.cos(a)*q*d,y+h*d*flat,z+Math.sin(a)*q*d),o=new THREE.Vector3(Math.cos(a)*q+(rn()-.5)*1.1,h*.8+(rn()-.2)*.9,Math.sin(a)*q+(rn()-.5)*1.1).normalize();this.card(cs[i%cs.length],p,o,size*(.8+.45*rn()),size*(.8+.45*rn()),sp,ctr,rn()*6.28,.62+.38*Math.min(1,Math.max(0,(h+1)*.62)));}return this;}
  box(c:number,x:number,y:number,z:number,w:number,h:number,d:number,ry=0,rx=0,rz=0){return this.add(new THREE.BoxGeometry(w,h,d),c,x,y,z,rx,ry,rz);}
  cyl(c:number,x:number,y:number,z:number,r0:number,r1:number,h:number,s=10,rx=0,rz=0){return this.add(new THREE.CylinderGeometry(r0,r1,h,s),c,x,y,z,rx,0,rz);}
  ball(c:number,x:number,y:number,z:number,r:number,sy=1,s=10,sx=1,sz=1){return this.add(new THREE.SphereGeometry(r,s,Math.max(5,s*0.7|0)),c,x,y,z,0,0,0,sx,sy,sz);}
  blob(c:number,x:number,y:number,z:number,r:number,seed=1){const g=new THREE.IcosahedronGeometry(r,2),p=g.attributes.position;for(let i=0;i<p.count;i++){const q=1+0.22*(hash2(Math.round(p.getX(i)*40)+seed,Math.round(p.getY(i)*40)+Math.round(p.getZ(i)*40)*7)-0.5);p.setXYZ(i,p.getX(i)*q,p.getY(i)*q*0.82,p.getZ(i)*q);}g.computeVertexNormals();return this.add(g,c,x,y,z);}
  glow(v:number){this.em=v;return this;}
  build(){const g=mergeGeometries(this.parts);g.computeBoundingSphere();return g;}
}
interface PT{ g:()=>G; lo?:()=>G; far:number; leaf?:boolean; dyn?:{m:number,h:[number,number,number],v:number,r?:boolean}; shadow?:boolean }
const K=()=>new Kit();
const palm=(lo=false)=>{const k=K(),H=7,rn=rng(11);const bend=(y:number)=>.62*Math.pow(y/H,2.1);const P:number[]=[],N:number[]=[],C:number[]=[],U:number[]=[],sg=lo?5:10,rs=lo?6:26,c0=new THREE.Color(0x8d7860),c1=new THREE.Color(0x6a563f);
  const ring=(i:number,j:number)=>{const y=i/rs*H,a=j/sg*6.283,r=(.2-.075*(i/rs)+(i<2?.07*(2-i):0))*(lo?1.05:i%2?1.0:1.1);return[bend(y)+Math.cos(a)*r,y,Math.sin(a)*r,Math.cos(a),.12*(i%2?1:-1),Math.sin(a)];};
  for(let i=0;i<rs;i++)for(let j=0;j<sg;j++){const q=[ring(i,j),ring(i+1,j),ring(i+1,j+1),ring(i,j+1)];for(const m of [0,1,2,0,2,3]){const v=q[m],c=(m===0||m===3)?c1:c0;P.push(v[0],v[1],v[2]);N.push(v[3],v[4],v[5]);C.push(c.r,c.g,c.b);U.push(0,0,0);}}
  k.raw(P,N,C,U);const top=bend(H);if(!lo)k.ball(0x6d5136,top,H,0,.26,1.1,8);
  const gr=[0x86a84a,0x739a40,0x94b356,0x648c3c];const F=(a:number,up:number,L:number,col:THREE.Color,w:number)=>{const p:number[]=[],n:number[]=[],cc:number[]=[],u:number[]=[],S=lo?3:7,ca=Math.cos(a),sa=Math.sin(a);const pt=(t:number,s:number)=>{const out=L*t*(1-.13*t),y=up*t*L*.62-t*t*L*.52*(1.25-up*.45)-Math.abs(s)*.2*w;return[top+ca*out-sa*s*w,H+.12+y,sa*out+ca*s*w];};
    for(let i=0;i<S;i++)for(const s of [-1,0])for(const [d,e] of [[0,0],[0,1],[1,1],[0,0],[1,1],[1,0]]){const t=(i+d)/S,q=s+e,v=pt(t,q);p.push(v[0],v[1],v[2]);const nx=ca*.55*t+(-sa)*q*.35,nz=sa*.55*t+ca*q*.35;const l=Math.hypot(nx,1,nz);n.push(nx/l,1/l,nz/l);const sh=.72+.4*t;cc.push(col.r*sh,col.g*sh,col.b*sh);u.push((q+1)*.5,1-t,2);}k.raw(p,n,cc,u);};
  for(let i=0;i<19;i++){const t=i/19,lay=i<6?0:i<13?1:2;F(i*2.39996,[1.25,.72,.12][lay]+rn()*.2,[2.5,3.1,3.0][lay]*(.92+.16*rn()),new THREE.Color(lay===2&&rn()<.35?0x9a8a4c:gr[i%4]),.62);void t;}
  if(!lo)for(let i=0;i<5;i++)k.ball(0x6b4d2c,top+Math.cos(i*1.3)*.24,H-.22,Math.sin(i*1.3)*.24,.12,1,8);return k.build();};
const limb=(k:Kit,c:number,a:number[],b:number[],r0:number,r1:number)=>{const A=new THREE.Vector3(...a as [number,number,number]),E=new THREE.Vector3(...b as [number,number,number]),L=A.distanceTo(E),g=new THREE.CylinderGeometry(r1,r0,L,7);g.applyQuaternion(new THREE.Quaternion().setFromUnitVectors(new THREE.Vector3(0,1,0),E.clone().sub(A).normalize()));const m=A.add(E).multiplyScalar(.5);k.add(g,c,m.x,m.y,m.z);};
const GR=[0x6f9a45,0x5f8c3d,0x82a84f,0x55803a];
const tree=(lo=false)=>{const k=K(),rn=rng(21),T=0x5d4938;limb(k,T,[0,0,0],[.05,1.5,.03],.21,.15);limb(k,T,[.05,1.45,.03],[-.05,2.9,0],.15,.11);for(const [x,y,z] of [[.95,3.6,.35],[-.9,3.7,-.3],[.1,3.6,-.95],[-.35,3.9,.9],[.1,4.7,.1]])limb(k,T,[-.02,2.35+rn()*.5,0],[x,y,z],.085,.03);
  k.crown(GR,0,4.35,0,1.45,lo?12:30,lo?2.45:1.75,rn);k.crown(GR,1.05,3.75,.4,.95,lo?5:14,lo?1.89:1.35,rn);k.crown(GR,-1.0,3.85,-.35,1.0,lo?5:14,lo?1.96:1.4,rn);k.crown(GR,.15,3.7,-1.05,.9,lo?5:12,lo?1.82:1.3,rn);k.crown(GR,-.4,3.95,1.0,.9,lo?5:12,lo?1.82:1.3,rn);k.crown(GR,.15,5.3,.05,.85,lo?5:12,lo?1.82:1.3,rn);return k.build();};
const mangrove=(lo=false)=>{const k=K(),rn=rng(31),T=0x57483a;for(let i=0;i<8;i++){const a=i/8*6.28,r=.95+.2*rn();limb(k,T,[Math.cos(a)*r,-.4,Math.sin(a)*r],[Math.cos(a)*.42,1.0,Math.sin(a)*.42],.045,.06);limb(k,T,[Math.cos(a)*.42,1.0,Math.sin(a)*.42],[0,1.75,0],.06,.08);}
  limb(k,T,[0,1.65,0],[.1,3.2,0],.19,.12);for(const [x,y,z] of [[1.2,3.6,.5],[-1.1,3.7,-.6],[-.3,3.9,1.1],[.5,3.8,-1.1]])limb(k,T,[.05,2.6,0],[x,y,z],.08,.03);const M=[0x5d7a3a,0x6d8a42,0x4d6a34,0x7a9148];
  k.crown(M,0,4.2,0,1.6,lo?12:30,lo?2.52:1.8,rn,1,.7);k.crown(M,1.35,3.7,.55,1.1,lo?5:14,lo?2.10:1.5,rn,1,.7);k.crown(M,-1.25,3.8,-.65,1.15,lo?5:14,lo?2.10:1.5,rn,1,.7);k.crown(M,-.35,4.0,1.25,1.0,lo?5:12,lo?1.96:1.4,rn,1,.7);
  if(!lo)for(let i=0;i<9;i++)limb(k,0x6d7a52,[Math.cos(i*.9)*1.4,3.2,Math.sin(i*.9)*1.4],[Math.cos(i*.9)*1.42,1.9-rn()*.6,Math.sin(i*.9)*1.42],.012,.02);return k.build();};
const SIG=()=>{const k=K();k.cyl(0x3a3f47,0,2.6,0,0.07,0.1,5.2,8);k.cyl(0x3a3f47,0,5.1,-1.8,0.05,0.05,3.7,6,Math.PI/2);k.box(0xe0a92e,0,4.75,-3.3,0.3,1.05,0.36);k.box(0xe0a92e,0,3.1,0,0.3,0.95,0.34);k.box(0x24272e,-0.16,3.1,0,0.02,0.85,0.26);k.box(0x24272e,-0.16,4.75,-3.3,0.02,0.95,0.28);return k.build();};
export const TYPES:Record<string,PT>={
  lamp:{far:260,shadow:true,g:()=>K().cyl(0x3c4852,0,0.25,0,0.12,0.18,0.5,8).cyl(0x3c4852,0,3.1,0,0.06,0.09,6,8).cyl(0x3c4852,0,6.05,0.9,0.045,0.05,1.9,6,Math.PI/2-0.1).box(0x3c4852,0,6.08,1.9,0.34,0.12,0.75).glow(5).box(0xffd9a0,0,6.0,1.9,0.26,0.05,0.62).build()},
  signal:{far:240,shadow:true,g:SIG}, palm:{far:340,leaf:true,shadow:true,g:()=>palm(),lo:()=>palm(true)}, tree:{far:340,leaf:true,shadow:true,g:()=>tree(),lo:()=>tree(true)}, mangrove:{far:300,leaf:true,shadow:true,g:()=>mangrove(),lo:()=>mangrove(true)},
  bush:{far:150,leaf:true,shadow:true,g:()=>{const k=K(),r=rng(41);k.crown([0x5f8f3e,0x6f9f48,0x527f36],0,.38,0,.5,20,.72,r,3,.75);k.crown([0x6f9f48,0x5f8f3e],.4,.3,.2,.34,9,.55,r,3,.8);k.crown([0xff8fb4,0xffb0c8],0,.5,0,.55,6,.42,r,4,.8);return k.build();}},
  reed:{far:120,leaf:true,g:()=>{const k=K(),r=rng(5);for(let i=0;i<14;i++){const h=r.r(1,2.1);k.add(new THREE.ConeGeometry(.035,h,3),i%3?0x7d8f4c:0x97a05a,r.r(-.6,.6),h/2,r.r(-.6,.6),r.r(-.22,.22),r()*3,r.r(-.22,.22));if(i%4===0)k.cyl(0x6b4a2e,r.r(-0.5,0.5),h,r.r(-0.5,0.5),0.05,0.05,0.35,5);}return k.build();}},
  trash:{far:110,shadow:true,dyn:{m:9,h:[0.3,0.5,0.3],v:40,r:true},g:()=>K().cyl(0x3f7f78,0,0,0,0.3,0.25,0.9,12).cyl(0x2f625d,0,0.48,0,0.33,0.33,0.1,12).cyl(0x24302f,0,0.54,0,0.16,0.2,0.04,10).box(0xffc45a,0,0.05,0.285,0.24,0.24,0.02).build()},
  hydrant:{far:110,shadow:true,dyn:{m:22,h:[0.18,0.42,0.18],v:280,r:true},g:()=>K().cyl(0xe04a3a,0,-0.05,0,0.14,0.17,0.65,10).ball(0xe04a3a,0,0.28,0,0.16,0.8).cyl(0xf2c14e,0,0.4,0,0.05,0.05,0.08,6).cyl(0xe04a3a,0,0.02,0,0.08,0.08,0.44,8,0,Math.PI/2).cyl(0xb8392c,0,-0.38,0,0.2,0.2,0.07,10).build()},
  bench:{far:110,shadow:true,dyn:{m:25,h:[0.85,0.4,0.3],v:160},g:()=>{const k=K();for(let i=0;i<4;i++)k.box(0xb0703f,0,0.05,-0.21+i*0.14,1.7,0.05,0.11);for(let i=0;i<3;i++)k.box(0xb0703f,0,0.2+i*0.13,-0.3-i*0.02,1.7,0.1,0.04);for(const s of [-1,1])k.box(0x2f3a42,s*0.7,-0.18,0,0.06,0.44,0.5).box(0x2f3a42,s*0.7,0.2,-0.3,0.06,0.5,0.05);return k.build();}},
  mailbox:{far:100,shadow:true,dyn:{m:18,h:[0.27,0.6,0.25],v:220},g:()=>K().box(0x3466a8,0,0,0,0.54,0.8,0.46).cyl(0x3466a8,0,0.4,0,0.23,0.23,0.54,12,0,Math.PI/2).box(0x1f3f6b,0,0.38,0.235,0.4,0.06,0.02).box(0xffffff,0,0.1,0.235,0.22,0.16,0.01).box(0x2a2f36,0.2,-0.5,0,0.06,0.2,0.4).box(0x2a2f36,-0.2,-0.5,0,0.06,0.2,0.4).build()},
  newsbox:{far:90,shadow:true,dyn:{m:12,h:[0.24,0.5,0.2],v:90},g:()=>K().box(0xffffff,0,0.1,0,0.46,0.7,0.4).box(0x333944,0,0.18,0.205,0.36,0.36,0.01).box(0xdddddd,0,0.12,0.212,0.28,0.2,0.01).box(0x555c66,0,-0.36,0,0.1,0.26,0.1).build()},
  cone:{far:90,shadow:true,dyn:{m:2,h:[0.2,0.33,0.2],v:15,r:true},g:()=>K().add(new THREE.ConeGeometry(0.17,0.6,10),0xff7a2e,0,0.02,0).cyl(0xffffff,0,0.06,0,0.088,0.115,0.13,10).box(0x2a2a2e,0,-0.3,0,0.42,0.05,0.42).build()},
  box:{far:90,shadow:true,dyn:{m:3,h:[0.42,0.34,0.36],v:5},g:()=>K().box(0xcfa06a,0,-0.32,0,0.8,0.04,0.68).box(0xc9985f,0.39,0,0,0.03,0.66,0.68).box(0xc9985f,-0.39,0,0,0.03,0.66,0.68).box(0xd2a56f,0,0,0.33,0.8,0.66,0.03).box(0xd2a56f,0,0,-0.33,0.8,0.66,0.03).box(0xdbb07b,0.5,0.4,0,0.3,0.02,0.66,0,0,0.6).box(0xdbb07b,-0.5,0.4,0,0.3,0.02,0.66,0,0,-0.6).box(0xe6d0a0,0,0.05,0.348,0.14,0.5,0.005).build()},
  crate:{far:110,shadow:true,dyn:{m:14,h:[0.45,0.45,0.45],v:60},g:()=>{const k=K().box(0xa87848,0,0,0,0.84,0.84,0.84);for(const s of [-1,1])for(const t of [-1,1]){k.box(0xc4935c,s*0.4,0,t*0.4,0.12,0.9,0.12).box(0xc4935c,0,s*0.4,t*0.4,0.9,0.12,0.12).box(0xc4935c,s*0.4,t*0.4,0,0.12,0.12,0.9);}return k.build();}},
  barrel:{far:110,shadow:true,dyn:{m:16,h:[0.32,0.48,0.32],v:85,r:true},g:()=>K().cyl(0xc7503f,0,0,0,0.31,0.31,0.94,14).cyl(0x8f362a,0,0.16,0,0.33,0.33,0.05,14).cyl(0x8f362a,0,-0.16,0,0.33,0.33,0.05,14).cyl(0x3b3f45,0,0.475,0,0.29,0.29,0.02,14).cyl(0xffc45a,0,0,0,0.315,0.315,0.16,14).build()},
  pallet:{far:90,shadow:true,dyn:{m:9,h:[0.6,0.08,0.5],v:20},g:()=>{const k=K();for(let i=0;i<5;i++)k.box(0xc09a68,0,0.06,-0.42+i*0.21,1.2,0.03,0.16);for(let i=-1;i<2;i++)k.box(0xa17f52,i*0.52,-0.01,0,0.1,0.1,0.98);return k.build();}},
  dumpster:{far:130,shadow:true,g:()=>K().box(0x3f7d5a,0,0.65,0,2,1.1,1.1).box(0x2c5a41,0,1.24,0.02,2.06,0.09,1.18,0,0.06).box(0x2c5a41,0,0.75,0.57,1.9,0.08,0.05).box(0x24302a,0.8,0.08,0.4,0.16,0.16,0.16).box(0x24302a,-0.8,0.08,0.4,0.16,0.16,0.16).build()},
  stall:{far:170,shadow:true,g:()=>{const k=K();for(const s of [-1,1])for(const t of [-1,1])k.box(0x8a6a4a,s*1.1,1.15,t*0.85,0.07,2.3,0.07);for(let i=0;i<6;i++)k.box(i%2?0xffffff:0xfff2df,-1.1+i*0.44+0.0,2.42,0,0.44,0.05,2.2,0,0.12);k.box(0xb98a5c,0,0.85,0.1,2.3,0.08,1.5).box(0x9a7048,0,0.45,0.75,2.3,0.75,0.05);const r=rng(3);for(let i=0;i<14;i++)k.ball([0xff6f4f,0xffc145,0x5ab85c,0xe0455e,0xb8c9d0][i%5],r.r(-1,1),0.96,r.r(-0.5,0.7),0.1,0.8,6);return k.build();}},
  laundry:{far:110,shadow:true,g:()=>{const k=K().box(0x444444,0,0,0,4.4,0.015,0.015);const c=[0xffffff,0xffe0c0,0xd8f0ff,0xffc8d8];for(let i=0;i<5;i++)k.box(c[i%4],-1.7+i*0.85,-0.36,0,0.55,0.7,0.02,0,0.08*(i%2));return k.build();}},
  planter:{far:130,leaf:true,shadow:true,g:()=>{const r=rng(43);return K().cyl(0xcfc4b2,0,.35,0,.9,.7,.7,20).cyl(0xdcd2c2,0,.68,0,.95,.93,.08,20).cyl(0x4c3a2a,0,.7,0,.82,.82,.05,16).crown([0x5f8f3e,0x6f9f48,0x527f36],0,1.0,0,.62,22,.8,r,3,.7).crown([0xffa0bc,0xffd080],0,1.08,0,.66,8,.44,r,4,.7).build();}},
  fountain:{far:180,shadow:true,g:()=>K().cyl(0xe6d9c6,0,0.35,0,2.2,2.3,0.7,20).cyl(0x5fd4e0,0,0.68,0,1.95,1.95,0.06,20).cyl(0xe6d9c6,0,1,0,0.25,0.4,1.4,10).cyl(0xe6d9c6,0,1.7,0,0.95,0.4,0.25,14).cyl(0xc7f4f8,0,2.05,0,0.05,0.2,0.7,8).build()},
  tank:{far:300,shadow:true,g:()=>{const k=K().cyl(0xa9764c,0,2.3,0,1.1,1.1,2,14).add(new THREE.ConeGeometry(1.3,0.8,14),0x6a4c3a,0,3.7,0).cyl(0x5b4030,0,1.8,0,1.13,1.13,0.07,14).cyl(0x5b4030,0,2.8,0,1.13,1.13,0.07,14);for(const s of [-1,1])for(const t of [-1,1])k.box(0x4a4f55,s*0.7,0.65,t*0.7,0.1,1.3,0.1);return k.build();}},
  dish:{far:130,shadow:true,g:()=>K().cyl(0x8f979c,0,0.4,0,0.05,0.07,0.8,6).add(new THREE.SphereGeometry(0.7,12,6,0,6.3,0,1.1),0xe9edef,0,1.0,0.45,-2.1,0,0).build()},
  umbrella:{far:240,shadow:true,g:()=>{const k=K().cyl(0xeeeeee,0,1.1,0,0.03,0.03,2.2,6);const g=new THREE.ConeGeometry(1.35,0.6,10,1,true);k.add(g,0xffffff,0,2.3,0);const h=new THREE.ConeGeometry(1.35,0.6,10,1,true);h.scale(-1,1,1);k.add(h,0xdddddd,0,2.29,0);return k.build();}},
  lounger:{far:120,shadow:true,dyn:{m:8,h:[0.33,0.2,0.85],v:45},g:()=>K().box(0xffffff,0,0,0.2,0.62,0.07,1.25).box(0xffffff,0,0.2,-0.6,0.62,0.07,0.62,0,0.7).box(0x2fb8ac,0,0.045,0.2,0.4,0.03,1.24).box(0xaaaaaa,0.26,-0.12,0.65,0.04,0.2,0.04).box(0xaaaaaa,-0.26,-0.12,0.65,0.04,0.2,0.04).box(0xaaaaaa,0.26,-0.12,-0.3,0.04,0.2,0.04).box(0xaaaaaa,-0.26,-0.12,-0.3,0.04,0.2,0.04).build()},
  doghouse:{far:120,shadow:true,g:()=>K().box(0xc7564a,0,0.55,0,1.4,1.1,1.6).cyl(0x2a1c18,0,0.5,0.8,0.36,0.36,0.04,12,Math.PI/2).box(0x4f6f86,0.42,1.32,0,1.15,0.08,1.9,0,0,-0.65).box(0x4f6f86,-0.42,1.32,0,1.15,0.08,1.9,0,0,0.65).box(0xfff2df,0,1.0,0.82,0.6,0.16,0.03).build()},
  statue:{far:260,shadow:true,g:()=>{const k=K(),c=0xd8a83a;k.ball(c,0,0.42,0,0.3,1.25,12).ball(c,0,1.0,0.08,0.24,0.95,12).add(new THREE.ConeGeometry(0.09,0.2,5),c,0.13,1.25,0.08).add(new THREE.ConeGeometry(0.09,0.2,5),c,-0.13,1.25,0.08).cyl(c,0.12,0.2,0.24,0.07,0.08,0.45,8).cyl(c,-0.12,0.45,0.32,0.07,0.08,0.45,8,1.2).cyl(c,-0.35,0.25,-0.2,0.05,0.07,0.6,8,0,0.9);return k.build();}},
  mug:{far:28,dyn:{m:0.4,h:[0.07,0.08,0.07],v:12,r:true},g:()=>K().cyl(0xff8f6b,0,0,0,0.07,0.06,0.16,10).cyl(0x5a3622,0,0.078,0,0.06,0.06,0.01,10).add(new THREE.TorusGeometry(0.045,0.014,5,8),0xff8f6b,0.08,0,0).build()},
  plate:{far:28,dyn:{m:0.4,h:[0.13,0.02,0.13],v:10,r:true},g:()=>K().cyl(0xffffff,0,0,0,0.14,0.09,0.03,14).build()},
  vase:{far:35,dyn:{m:1,h:[0.12,0.2,0.12],v:180,r:true},g:()=>K().cyl(0x2f8fa0,0,-0.05,0,0.12,0.08,0.28,12).cyl(0x2f8fa0,0,0.13,0,0.06,0.12,0.1,12).cyl(0xf6efe2,0,-0.02,0,0.121,0.117,0.05,12).ball(0xff7fae,0.04,0.3,0,0.06,1,6).ball(0xffc45a,-0.05,0.33,0.03,0.05,1,6).cyl(0x4d9a4f,0,0.22,0,0.01,0.01,0.18,4).build()},
  bottle:{far:28,dyn:{m:0.6,h:[0.05,0.16,0.05],v:22,r:true},g:()=>K().cyl(0x3f8f5a,0,-0.04,0,0.05,0.05,0.24,9).cyl(0x3f8f5a,0,0.12,0,0.018,0.045,0.1,8).cyl(0xfff2d0,0,-0.03,0,0.052,0.052,0.1,9).build()},
  plant:{far:60,leaf:true,shadow:true,dyn:{m:3,h:[0.18,0.3,0.18],v:55,r:true},g:()=>K().cyl(0xb8613f,0,-0.2,0,0.17,0.12,0.24,14).crown([0x5f8f3e,0x6f9f48],0,.08,0,.2,14,.32,rng(47),3,1).build()},
  laptop:{far:28,dyn:{m:1,h:[0.18,0.03,0.13],v:900},g:()=>K().box(0xb9c0c8,0,-0.015,0,0.36,0.02,0.25).box(0xb9c0c8,0,0.1,-0.14,0.36,0.24,0.015,0,-0.25).glow(1).box(0x7ae0ff,0,0.1,-0.13,0.32,0.2,0.01,0,-0.25).build()},
  book:{far:25,dyn:{m:0.5,h:[0.05,0.14,0.11],v:14},g:()=>K().box(0xc7564a,0,0,0,0.08,0.28,0.2).box(0xfff6e0,0.005,0,0.005,0.06,0.26,0.2).box(0x2fb8ac,0.1,-0.02,0,0.06,0.24,0.18).build()},
  ammo:{far:25,dyn:{m:1.5,h:[0.14,0.1,0.1],v:35},g:()=>K().box(0x5f7a48,0,0,0,0.28,0.18,0.19).box(0xffc145,0,0.0,0.097,0.16,0.08,0.005).box(0x3f5330,0,0.095,0,0.29,0.02,0.2).build()},
  can:{far:25,dyn:{m:1,h:[0.09,0.12,0.09],v:18,r:true},g:()=>K().cyl(0x4f86c0,0,0,0,0.09,0.09,0.23,10).cyl(0xd8dde2,0,0.12,0,0.085,0.085,0.02,10).build()},
  tire:{far:60,shadow:true,dyn:{m:7,h:[0.34,0.12,0.34],v:90,r:true},g:()=>K().add(new THREE.TorusGeometry(0.25,0.1,8,16),0x23252a,0,0,0,Math.PI/2).build()},
  goldbar:{far:50,dyn:{m:6,h:[0.17,0.07,0.09],v:0},g:()=>K().glow(0.25).box(0xffc02e,0,0,0,0.34,0.13,0.17).build()},
  bust:{far:50,shadow:true,dyn:{m:10,h:[0.25,0.6,0.25],v:750},g:()=>K().cyl(0xefe6d8,0,-0.35,0,0.2,0.24,0.5,12).ball(0xf6efe2,0,0.05,0,0.2,1.2,10).ball(0xf6efe2,0,0.4,0.03,0.17,0.95,10).add(new THREE.ConeGeometry(0.06,0.14,5),0xf6efe2,0.09,0.58,0.03).add(new THREE.ConeGeometry(0.06,0.14,5),0xf6efe2,-0.09,0.58,0.03).build()},
  debris:{far:0,dyn:{m:1,h:[0.1,0.05,0.14],v:0},g:()=>K().box(0x6f7680,0,0,0,0.22,0.08,0.3).box(0x3a3f47,0.05,0.05,0.05,0.1,0.05,0.12).build()},
  yarn:{far:80,shadow:true,dyn:{m:1,h:[0.16,0.16,0.16],v:0,r:true},g:()=>K().ball(0xff5c9e,0,0,0,0.16,1,12).add(new THREE.TorusGeometry(0.155,0.02,5,16),0xff8fbe,0,0,0,0.6).add(new THREE.TorusGeometry(0.155,0.02,5,16),0xd9407f,0,0,0,1.8,0.5).add(new THREE.TorusGeometry(0.155,0.02,5,16),0xff8fbe,0,0,0,0.2,1.2).build()},
};
const cache=new Map<string,G>();
export const propGeo=(t:string)=>{let g=cache.get(t);if(!g){g=TYPES[t].g();if(!g.attributes.aEm)g.setAttribute('aEm',new THREE.BufferAttribute(new Float32Array(g.attributes.position.count),1));cache.set(t,g);}return g;};
/** Vertical offset from ground to the geometry's origin (dynamic props are centred on their body). */
export const lift=(t:string,s:number)=>TYPES[t].dyn?TYPES[t].dyn.h[1]*s:0;

/* Instanced field: per-frame culled instances from a bucketed list. */
interface FieldT{ t:string; mesh:THREE.InstancedMesh; lo?:THREE.InstancedMesh; sh?:THREE.InstancedMesh; sf:number; mats:Float32Array[]; list:Prop[]; cap:number; far:number }
export const propGroup=new THREE.Group();
const fields=new Map<string,FieldT>();
const B=60,buckets=new Map<number,{p:Prop,m:Float32Array,c:THREE.Color,f:FieldT}[]>();
const key=(x:number,z:number)=>Math.floor((x+1000)/B)*1000+Math.floor((z+1000)/B);
const o=new THREE.Object3D();
const tintOf=(p:Prop)=>{const c=new THREE.Color(p.t==='signal'?0xffffff:p.c);if(TYPES[p.t].leaf){const h=hash2(p.x*7|0,p.z*7|0),k=.78+.4*hash2(p.z*5|0,p.x*3|0);c.setRGB(c.r*k*(.92+.22*h),c.g*k,c.b*k*(1.05-.25*h));}return c;};
/** Static casters around a point, independent of where the camera looks. Leaves swap to their own cut-out depth material. */
function fillShadow(x:number,z:number,r:number){for(const f of fields.values())if(f.sh)f.sh.count=0;const R=Math.ceil(r/B),bi=Math.floor((x+1000)/B),bj=Math.floor((z+1000)/B);
  for(let i=bi-R;i<=bi+R;i++)for(let j=bj-R;j<=bj+R;j++){const b=buckets.get(i*1000+j);if(b)for(const q of b){const sh=q.f.sh;if(!sh||!q.p.on||sh.count>=sh.instanceMatrix.count)continue;const d=Math.max(Math.abs(q.p.x-x),Math.abs(q.p.z-z));if(d>Math.min(r,q.f.sf))continue;sh.instanceMatrix.array.set(q.m,sh.count++*16);}}
  for(const f of fields.values())if(f.sh){f.sh.visible=f.sh.count>0;const a=f.sh.instanceMatrix;a.clearUpdateRanges();a.addUpdateRange(0,f.sh.count*16);a.needsUpdate=true;}}
export function initProps(){
  const n:Record<string,number>={};for(const p of props)if(p.t!=='keeper')n[p.t]=(n[p.t]||0)+1;
  for(const t in n){const T=TYPES[t];if(!T)throw new Error('prop type '+t);const cap=Math.min(n[t],T.far>200?900:700);
    const mk=(g:G)=>{const m=new THREE.InstancedMesh(g,T.leaf?leafMat:propMat,cap);m.instanceColor=new THREE.InstancedBufferAttribute(new Float32Array(cap*3).fill(1),3);m.instanceMatrix.setUsage(THREE.DynamicDrawUsage);m.instanceColor.setUsage(THREE.DynamicDrawUsage);m.frustumCulled=false;m.receiveShadow=true;m.count=0;m.matrixAutoUpdate=false;propGroup.add(m);return m;};const lg=T.lo?.(),m=mk(propGeo(t)),lo=lg?mk(lg):undefined;if(lo)onlyWater.push(lo);let sh:THREE.InstancedMesh;const big=T.far>=170;if(T.shadow){sh=new THREE.InstancedMesh(lg||propGeo(t),T.leaf?leafDepth:solidDepth,big?cap:Math.min(cap,160));sh.frustumCulled=false;sh.count=0;sh.matrixAutoUpdate=false;casters.add(sh);}fields.set(t,{t,mesh:m,lo,sh,sf:big?1e9:48,mats:[],list:[],cap,far:T.far});}
  setStaticFill(fillShadow);
  for(const p of props){if(p.t==='keeper')continue;const f=fields.get(p.t);o.position.set(p.x,p.y+lift(p.t,p.s),p.z);o.rotation.set(0,p.ry,0);o.scale.setScalar(p.s);o.updateMatrix();
    const k=key(p.x,p.z);(buckets.get(k)||buckets.set(k,[]).get(k)).push({p,m:new Float32Array(o.matrix.elements),c:tintOf(p),f});}
}
function flush(m:THREE.InstancedMesh){m.visible=m.count>0;if(!m.count)return;const a=m.instanceMatrix;a.clearUpdateRanges();a.addUpdateRange(0,m.count*16);a.needsUpdate=true;const c=m.instanceColor;c.clearUpdateRanges();c.addUpdateRange(0,m.count*3);c.needsUpdate=true;}
export function updateProps(px:number,pz:number,cam:THREE.Camera,scale:number){
  for(const f of fields.values()){f.mesh.count=0;if(f.lo)f.lo.count=0;}
  const e=cam.matrixWorld.elements,fx=-e[8],fz=-e[10],l=Math.hypot(fx,fz)||1,ux=fx/l,uz=fz/l,cx=e[12],cz=e[14],R=Math.ceil(340*scale/B),bi=Math.floor((px+1000)/B),bj=Math.floor((pz+1000)/B);
  for(let i=bi-R;i<=bi+R;i++)for(let j=bj-R;j<=bj+R;j++){const b=buckets.get(i*1000+j);if(!b)continue;
    const mx=(i+0.5)*B-1000-cx,mz=(j+0.5)*B-1000-cz,md=Math.hypot(mx,mz);if(md>110&&(mx*ux+mz*uz)<md*0.35)continue;
    for(let k=0;k<b.length;k++){const q=b[k],p=q.p;if(!p.on)continue;const dx=p.x-cx,dz=p.z-cz,d=Math.hypot(dx,dz);if(d>q.f.far*scale)continue;if(d>30&&dx*ux+dz*uz<d*0.4)continue;
      const f=q.f,M=f.lo&&d>50*scale?f.lo:f.mesh;if(M.count>=f.cap)continue;const n=M.count++;M.instanceMatrix.array.set(q.m,n*16);const ca=M.instanceColor.array as Float32Array;ca[n*3]=q.c.r;ca[n*3+1]=q.c.g;ca[n*3+2]=q.c.b;}}
  for(const f of fields.values()){flush(f.mesh);if(f.lo)flush(f.lo);}
}
/** Props near a point, for interaction and collisions. */
const near:Prop[]=[];
export function propsNear(x:number,z:number,r:number,pred?:(p:Prop)=>boolean){near.length=0;const i0=Math.floor((x-r+1000)/B),i1=Math.floor((x+r+1000)/B),j0=Math.floor((z-r+1000)/B),j1=Math.floor((z+r+1000)/B);
  for(let i=i0;i<=i1;i++)for(let j=j0;j<=j1;j++){const b=buckets.get(i*1000+j);if(b)for(const q of b)if(q.p.on&&Math.abs(q.p.x-x)<r&&Math.abs(q.p.z-z)<r&&(!pred||pred(q.p)))near.push(q.p);}return near;}
