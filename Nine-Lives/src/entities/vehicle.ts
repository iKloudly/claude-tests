import * as THREE from 'three';
import { VEH, VDef } from '../data/vehicles';
import { clamp, clamp01, damp, lerp, R, bus, wrapA } from '../core/util';
import { floorAt, pushOut, hit, query, topAt } from '../world/collide';
import { base, isWater, WATER, terrain } from '../world/terrain';
import { U } from '../world/materials';
import { Kit } from '../world/props';

const paintMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.3,metalness:0.25,envMapIntensity:1.5,side:THREE.DoubleSide});
const burntMat=new THREE.MeshStandardMaterial({color:0x2a2624,roughness:1,side:THREE.DoubleSide});
const winMat=new THREE.MeshStandardMaterial({color:0x1b2b33,roughness:0.04,metalness:0.5,transparent:true,opacity:0.42,side:THREE.DoubleSide,envMapIntensity:2.2,depthWrite:false});
const LM=(c:number,k:number)=>new THREE.MeshBasicMaterial({color:new THREE.Color(c).multiplyScalar(k)});
const M={head0:new THREE.MeshStandardMaterial({color:0xf4f4ea,roughness:0.1}),head1:LM(0xfff0cc,4.5),tail0:new THREE.MeshStandardMaterial({color:0x9a1420,roughness:0.2}),tail1:LM(0xff1a22,1.6),tail2:LM(0xff1a22,6),red:LM(0xff1830,7),blue:LM(0x2850ff,8),dark:LM(0x14141c,1),taxi:LM(0xffd070,2.2)};
/** Loft symmetrical cross-sections into a faceted hull. */
function loft(st:number[][],c:THREE.Color,under:THREE.Color){ // [z, halfW, yBottom, yBelt, yTop, crown]
  const ring=(s:number[])=>{const [z,w,b,m,t,cr=0.03]=s;return[[w*0.8,b,z],[w,b+(m-b)*0.3,z],[w*0.995,b+(m-b)*0.72,z],[w*0.93,m,z],[w*0.74,t,z],[0,t+cr,z],[-w*0.74,t,z],[-w*0.93,m,z],[-w*0.995,b+(m-b)*0.72,z],[-w,b+(m-b)*0.3,z],[-w*0.8,b,z]];};
  const P:number[]=[],C:number[]=[];const tri=(a:number[],b:number[],d:number[],k:THREE.Color)=>{P.push(...a,...b,...d);for(let i=0;i<3;i++)C.push(k.r,k.g,k.b);};
  // subdivide lengthwise so impacts can crumple panels
  const S:number[][]=[];for(let i=0;i<st.length-1;i++){const n=Math.max(1,Math.round(Math.abs(st[i+1][0]-st[i][0])/0.4));for(let k=0;k<n;k++)S.push(st[i].map((v,q)=>lerp(v,(st[i+1][q]??0.03),k/n)));}S.push(st[st.length-1]);
  const Rg=S.map(ring);for(let i=0;i<Rg.length-1;i++)for(let j=0;j<11;j++){const a=Rg[i][j],b=Rg[i][(j+1)%11],d=Rg[i+1][(j+1)%11],e=Rg[i+1][j],k=j===10?under:c;tri(a,b,d,k);tri(a,d,e,k);}
  for(const r of [Rg[0],Rg[Rg.length-1]])for(let j=1;j<10;j++)tri(r[0],r[j],r[j+1],c);
  const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(P,3));g.setAttribute('color',new THREE.Float32BufferAttribute(C,3));g.computeVertexNormals();g.setAttribute('aEm',new THREE.BufferAttribute(new Float32Array(P.length/3),1));return g;
}
interface VG{ body:THREE.BufferGeometry; glass:THREE.BufferGeometry; head:THREE.BufferGeometry; tail:THREE.BufferGeometry }
const vg=new Map<string,VG>();
function quadG(q:number[][]){const g=new THREE.BufferGeometry();const [a,b,c,d]=q;g.setAttribute('position',new THREE.Float32BufferAttribute([...a,...b,...c,...a,...c,...d],3));g.computeVertexNormals();return g;}
function model(d:VDef,col:number):VG{
  const key=d.id+col;if(vg.has(key))return vg.get(key);
  const c=new THREE.Color(col),dk=new THREE.Color(0x1c1d22),h=d.L/2,w=d.W/2,k=new Kit(),gl=new Kit(),hd=new Kit(),tl=new Kit(),DK=0x1c1d22,CH=0xc8ced6,zf=d.wb/2,zr=-d.wb/2,PC=col;
  if(d.kind==='car'){const lo=d.low,b=d.belt,ho=d.hood;const sport=d.id==='sports',mus=d.id==='muscle';
    k.parts.push(loft([[h,w*0.82,lo+0.1,lo+(ho-lo)*0.62,ho*(sport?0.72:0.86)-0.02],[h-0.16,w*0.95,lo,lo+(ho-lo)*0.72,ho*(sport?0.82:0.93)],[zf,w,lo,b*(sport?0.93:0.96),ho,sport?0.02:0.05],[d.cab[0]-0.05,w,lo,b,b+0.02],[0,w*0.985,lo,b,b+0.02],[d.cab[3]+0.1,w,lo,b+0.01,b+0.03],[zr,w*1.01,lo,b+0.02,b+0.03],[-h+0.2,w*0.96,lo+0.04,b*0.97,b+0.01],[-h,w*0.86,lo+0.16,b*0.88,b*0.93]],c,dk));
    // Greenhouse
    const [z1,z2,z3,z4]=d.cab,wb=w*0.8,wt=d.cw*w/(d.W/2)*1.0*(d.box?1:1)*0.98+0.0,y0=b+0.02,y1=d.roof-0.04,cwT=d.box?w*0.88:Math.max(0.5,w*0.66);void wt;
    const A=(s:number)=>[s*wb,y0,z1],B=(s:number)=>[s*cwT,y1,z2],Cc=(s:number)=>[s*cwT,y1,z3],Dd=(s:number)=>[s*wb*(d.box?1.02:1),y0,z4];
    gl.add(quadG([A(1),A(-1),B(-1),B(1)]),0);if(!d.box)gl.add(quadG([Dd(-1),Dd(1),Cc(1),Cc(-1)]),0);
    const zm=d.box?z2-1.15:lerp(z2,z3,0.42);const mid=(s:number,t:number)=>t?[s*cwT,y1,zm]:[s*lerp(wb,wb*(d.box?1.02:1),0.5),y0,zm];
    for(const s of [1,-1]){gl.add(quadG([A(s),mid(s,0),mid(s,1),B(s)]),0);if(!d.box)gl.add(quadG([mid(s,0),Dd(s),Cc(s),mid(s,1)]),0);else k.add(quadG([mid(s,0),Dd(s),Cc(s),mid(s,1)]),PC);
      const bar=(p:number[],q:number[],t=0.055)=>{const a=new THREE.Vector3(...p as [number,number,number]),e=new THREE.Vector3(...q as [number,number,number]),L=a.distanceTo(e),g=new THREE.BoxGeometry(t,t,L+t*0.6);const m=new THREE.Matrix4().lookAt(a,e,new THREE.Vector3(0,1,0));m.setPosition(a.add(e).multiplyScalar(0.5));g.applyMatrix4(m);k.add(g,PC);};
      bar(A(s),B(s));bar(mid(s,0),mid(s,1),0.05);bar(Cc(s),Dd(s),d.box?0.06:0.09);bar(B(s),Cc(s),0.05);
      k.box(DK,s*(w*0.985),lo+0.05,0,0.03,0.09,d.wb*0.62).box(CH,s*(w*0.97),b-0.16,zm+0.16,0.03,0.03,0.16).box(PC,s*(w+0.09),b+0.1,z1-0.22,0.16,0.1,0.07);}
    if(d.box)k.add(quadG([Dd(-1),Dd(1),Cc(1),Cc(-1)]),PC).box(DK,0,(y0+y1)/2,z4-0.02,0.02,y1-y0,0.02);
    k.box(PC,0,y1+0.025,(z2+z3)/2,cwT*2+0.05,0.05,z2-z3+0.06,0,0,0);
    // Cabin interior
    k.box(DK,0,lo+0.14,(z1+z4)/2,w*1.5,0.05,z1-z4).box(0x3a3f4a,0.4*w/0.9,d.seat[1]+0.02,d.seat[2]-0.12,0.46,0.12,0.5).box(0x3a3f4a,-0.4*w/0.9,d.seat[1]+0.02,d.seat[2]-0.12,0.46,0.12,0.5).box(0x3a3f4a,0.4*w/0.9,d.seat[1]+0.3,d.seat[2]-0.42,0.44,0.5,0.1,0,-0.15).box(0x3a3f4a,-0.4*w/0.9,d.seat[1]+0.3,d.seat[2]-0.42,0.44,0.5,0.1,0,-0.15).box(0x24272e,0,b-0.03,z1-0.28,w*1.5,0.14,0.3);
    k.add(new THREE.TorusGeometry(0.15,0.018,6,14),0x15161a,d.seat[0],b+0.03,z1-0.5,-0.5);
    // Arches, bumpers, grille, lights
    for(const z of [zf,zr])for(const s of [1,-1]){k.cyl(0x101114,s*(w-0.095),d.wr+0.03,z,d.wr*1.2,d.wr*1.2,0.2,16,0,Math.PI/2);k.add(new THREE.TorusGeometry(d.wr*1.24,0.035,5,14,Math.PI),PC,s*(w+0.005),d.wr+0.03,z,0,Math.PI/2);}
    k.box(sport?DK:CH,0,lo+0.13,h+0.0,w*1.72,0.13,0.12).box(sport?DK:CH,0,lo+0.2,-h-0.0,w*1.72,0.13,0.12).box(DK,0,lo+(ho-lo)*0.5,h-0.01,w*0.95,(ho-lo)*0.26,0.06).box(0xf4f4ea,0,lo+0.22,-h-0.065,0.42,0.13,0.015).box(0xf4f4ea,0,lo+0.14,h+0.065,0.42,0.11,0.015);
    for(const s of [1,-1]){hd.box(0xffffff,s*w*0.68,lo+(ho-lo)*0.6,h-0.045,w*0.32,(sport?0.07:0.14),0.08,s*0.18);tl.box(0xffffff,s*w*0.66,lerp(lo,b,0.7),-h+0.03,w*(mus||sport?0.44:0.26),mus||sport?0.08:0.16,0.08);k.cyl(CH,s*w*0.55,lo+0.05,-h-0.03,0.045,0.045,0.16,8,Math.PI/2);}
    if(d.spoiler){k.box(PC,0,b+(sport?0.26:0.14),-h+0.18,w*1.75,0.04,0.3,0,-0.12);for(const s of [1,-1])k.box(DK,s*w*0.6,b+(sport?0.13:0.07),-h+0.2,0.05,sport?0.26:0.14,0.16);}
    if(mus)for(const s of [1,-1])k.box(0xf4f0e6,s*0.2,ho+0.045,zf-0.1,0.16,0.02,1.7,0,-0.0).box(0xf4f0e6,s*0.2,d.roof+0.02,(z2+z3)/2,0.16,0.02,z2-z3);if(mus)k.box(PC,0,ho+0.07,zf-0.25,0.5,0.12,0.7);
    if(d.light==='taxi'){k.box(0x20222a,0,d.roof+0.02,-0.3,0.7,0.05,0.24);for(const s of [1,-1])for(let i=0;i<7;i++)k.box(i%2?0x1c1d22:0xffffff,s*(w+0.0),b-0.09,-1+i*0.3,0.015,0.12,0.15);}
    if(d.light==='police'){k.box(DK,0,d.roof+0.03,(z2+z3)/2+0.2,cwT*1.7,0.05,0.26);if(d.id==='police')for(const s of [1,-1])k.box(0xf4f4f0,s*(w*0.992),(lo+b)/2+0.08,-0.15,0.03,(b-lo)*0.7,1.75).box(0xffc42e,s*(w*1.01),(lo+b)/2+0.1,0.1,0.01,0.2,0.2);}
    if(d.id==='van')for(const s of [1,-1])k.box(0xff7a66,s*(w*0.94),1.5,-0.7,0.03,0.24,2.7).box(0x2fb8ac,s*(w*0.95),1.28,-0.7,0.03,0.1,2.7);
  }else if(d.kind==='bike'){
    k.box(DK,0,0.42,0,0.22,0.3,0.55).cyl(0x8a9098,0,0.36,0.06,0.13,0.13,0.3,10,0,Math.PI/2).ball(PC,0,0.76,0.2,0.2,0.75,10,0.85,1.5).box(0x23252b,0,0.72,-0.35,0.26,0.1,0.75).box(PC,0,0.76,-0.75,0.2,0.12,0.36,0,0.3).cyl(CH,0.09,0.62,0.56,0.025,0.025,0.8,6,-0.42).cyl(CH,-0.09,0.62,0.56,0.025,0.025,0.8,6,-0.42).cyl(DK,0,0.99,0.42,0.018,0.018,0.68,6,0,Math.PI/2).box(PC,0,0.7,0.72,0.16,0.05,0.4).cyl(CH,0.17,0.32,-0.45,0.045,0.06,0.7,8,Math.PI/2-0.15).box(DK,0,0.36,-0.45,0.1,0.07,0.62);
    hd.ball(0xffffff,0,0.86,0.6,0.1,1,10);tl.box(0xffffff,0,0.8,-0.94,0.14,0.06,0.04);gl.add(quadG([[0.16,0.98,0.52],[-0.16,0.98,0.52],[-0.12,1.2,0.4],[0.12,1.2,0.4]]),0);
  }else if(d.kind==='boat'){
    k.parts.push(loft([[h,0.06,0.42,0.72,0.8],[h-0.7,w*0.5,0.05,0.66,0.78],[h-1.7,w*0.86,-0.25,0.62,0.76],[0.5,w,-0.34,0.58,0.72],[0.45,w,-0.34,0.56,0.12],[-h+0.6,w*0.97,-0.32,0.56,0.12],[-h,w*0.92,-0.25,0.54,0.6]],c,new THREE.Color(0x8a2f2f)));
    k.box(0x3a2f2a,0,0.14,-1.1,w*1.7,0.04,3).box(0xfff2df,0.45,0.42,-0.75,0.55,0.4,0.5).box(0xfff2df,-0.45,0.42,-0.75,0.55,0.4,0.5).box(0xfff2df,0,0.42,-2.2,w*1.5,0.45,0.6).box(PC,0,0.75,0.35,w*1.4,0.2,0.4).box(0x24272e,0,0.55,-h-0.15,0.5,0.8,0.4).box(DK,0,-0.2,-h-0.2,0.14,1,0.2);k.add(new THREE.TorusGeometry(0.17,0.02,6,14),0x15161a,0.45,0.82,0.05,-0.6);
    gl.add(quadG([[w*0.85,0.8,0.5],[-w*0.85,0.8,0.5],[-w*0.7,1.25,0.15],[w*0.7,1.25,0.15]]),0);for(const s of [1,-1])hd.box(0xffffff,s*0.3,0.68,h-0.7,0.14,0.08,0.1);tl.box(0xffffff,0,0.66,-h-0.02,0.5,0.06,0.04);
  }else{
    k.parts.push(loft([[h,w*0.8,0.2,0.34,0.4],[h-0.7,w,-0.08,0.3,0.38],[-h,w,-0.12,0.3,0.36]],c,dk));k.box(0x8f7a5a,0,0.42,0.3,w*1.7,0.04,3.6).cyl(DK,0,0.65,-0.2,0.05,0.08,0.5,8).box(0x3a3f4a,0,0.88,-0.25,0.6,0.1,0.5).box(0x3a3f4a,0,1.12,-0.5,0.6,0.5,0.08);
    for(const s of [1,-1]){k.cyl(CH,s*0.75,0.95,-1.3,0.03,0.03,1.3,6,0.35);k.box(PC,s*0.35,1.6,-2.55,0.04,1.1,0.5);}k.box(DK,0,0.95,-1.55,0.6,0.7,0.8).add(new THREE.TorusGeometry(1.0,0.03,6,22),CH,0,1.5,-2.1);for(let i=0;i<4;i++)k.box(CH,0,1.5,-2.14,2,0.018,0.018,0,0,i*Math.PI/4);hd.box(0xffffff,0,0.46,h-0.2,0.3,0.12,0.06);tl.box(0xffffff,0,0.4,-h,0.5,0.06,0.04);
  }
  const g:VG={body:k.build(),glass:gl.parts.length?gl.build():null,head:hd.build(),tail:tl.build()};vg.set(key,g);return g;
}
/* wheels: one instanced mesh for the whole city */
const WG=(()=>{const k=new Kit();k.cyl(0x1b1c20,0,0,0,1,1,0.62,20,0,Math.PI/2).cyl(0x24262b,0,0,0,0.9,0.9,0.66,20,0,Math.PI/2).cyl(0xc3c9d1,0,0,0,0.62,0.62,0.67,16,0,Math.PI/2).cyl(0x2c2f36,0,0,0,0.54,0.54,0.68,16,0,Math.PI/2);for(let i=0;i<5;i++)k.box(0xd2d8df,0,0,0,0.7,0.16,1.12,0,i*Math.PI*2/10);return k.build();})();
export const wheels=new THREE.InstancedMesh(WG,new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.55,metalness:0.2}),400);wheels.frustumCulled=false;wheels.castShadow=true;wheels.count=0;
const propG=new THREE.BoxGeometry(1.9,0.1,0.04);

export const vehicles:Vehicle[]=[];
export const vehGroup=new THREE.Group();vehGroup.add(wheels);
const tm=new THREE.Matrix4(),tq=new THREE.Quaternion(),te=new THREE.Euler(),ts=new THREE.Vector3(),tp=new THREE.Vector3(),wm=new THREE.Matrix4();
export class Vehicle{
  d:VDef;g=new THREE.Group();body:THREE.Mesh;glass:THREE.Mesh;head:THREE.Mesh;tail:THREE.Mesh;lamps:THREE.Mesh[]=[];fan:THREE.Mesh;
  x:number;y:number;z:number;ry:number;vx=0;vz=0;vy=0;yr=0;steer=0;thr=0;brk=0;hb=false;pitch=0;roll=0;hp:number;spin=0;air=0;slip=0;f=0;lean=0;
  siren=false;lights=false;driver:any=null;owner:any=null;ai:any=null;parked=false;dead=false;fire=0;own=false;boost=0;hornT=0;lastHit=0;color:number;stolen=false;deform=false;cy=0;cz=0;pp=0;rr=0;hitBy:any=null;mission=false;idle=0;damaged=0;kin:any=null;top=1;god=false;
  constructor(type:string,x:number,z:number,ry:number,color?:number,y?:number){
    this.d=VEH[type];this.x=x;this.z=z;this.ry=ry;this.y=y??floorAt(x,z,(terrain(x,z))+0.5,0.5,0.6);if(this.boat)this.y=WATER;this.color=color??R.pick(this.d.colors);this.hp=this.d.hp;
    this.body=new THREE.Mesh(undefined,paintMat);this.body.castShadow=this.body.receiveShadow=true;this.glass=new THREE.Mesh(undefined,winMat);this.glass.renderOrder=3;this.head=new THREE.Mesh(undefined,M.head0);this.tail=new THREE.Mesh(undefined,M.tail0);this.g.add(this.body,this.glass,this.head,this.tail);this.g.rotation.order='YXZ';this.paint(this.color);
    if(this.d.light==='police')for(const s of [1,-1]){const m=new THREE.Mesh(new THREE.BoxGeometry(0.5,0.1,0.2),M.dark);m.position.set(s*0.3,this.d.roof+0.1,(this.d.cab[1]+this.d.cab[2])/2+0.2);this.lamps.push(m);this.g.add(m);}
    if(this.d.light==='taxi'){const m=new THREE.Mesh(new THREE.BoxGeometry(0.5,0.14,0.18),M.taxi);m.position.set(0,this.d.roof+0.11,-0.3);this.g.add(m);}
    if(this.d.kind==='air'){this.fan=new THREE.Mesh(propG,new THREE.MeshStandardMaterial({color:0xd8b060}));this.fan.position.set(0,1.5,-2.1);this.g.add(this.fan);}
    vehGroup.add(this.g);vehicles.push(this);this.sync(0);
  }
  get boat(){return this.d.kind==='boat'||this.d.kind==='air';}
  get speed(){return Math.hypot(this.vx,this.vz);}
  get fx(){return Math.sin(this.ry);} get fz(){return Math.cos(this.ry);}
  paint(c:number){this.color=c;const m=model(this.d,c);if(this.deform)this.body.geometry.dispose();this.deform=false;this.body.geometry=m.body;this.body.material=paintMat;if(m.glass)this.glass.geometry=m.glass;else this.glass.visible=false;this.head.geometry=m.head;this.tail.geometry=m.tail;}
  repair(){this.hp=this.d.hp;this.fire=0;this.dead=false;this.damaged=0;this.paint(this.color);}
  remove(){const i=vehicles.indexOf(this);if(i>=0)vehicles.splice(i,1);this.g.removeFromParent();if(this.deform)this.body.geometry.dispose();bus.emit('vehgone',this);}
  dent(wx:number,wz:number,f:number,hy=0.6){ // push nearby vertices inwards
    if(f<0.05)return;const c=Math.cos(this.ry),s=Math.sin(this.ry),dx=wx-this.x,dz=wz-this.z,lx=dx*c-dz*s,lz=dx*s+dz*c;
    if(!this.deform){this.body.geometry=this.body.geometry.clone();this.deform=true;}
    const p=this.body.geometry.attributes.position as THREE.BufferAttribute,l=Math.hypot(lx,lz)||1,nx=-lx/l,nz=-lz/l,r=0.75+f*0.6,a=Math.min(0.34,f*0.42);
    for(let i=0;i<p.count;i++){const x=p.getX(i),y=p.getY(i),z=p.getZ(i),d=Math.hypot(x-lx,(y-hy)*0.8,z-lz);if(d<r){const k=(1-d/r)*a,n=Math.sin(x*21.3+y*13.7+z*17.1)*0.5+0.75;if(Math.abs(x)+Math.abs(z)<0.5)continue;p.setXYZ(i,x+nx*k*n,y-k*0.22*n,z+nz*k*n);}}
    p.needsUpdate=true;this.body.geometry.computeVertexNormals();}
  damage(n:number,by:any=null){if(this.god||this.dead&&n<999)return;this.hp-=n;this.damaged+=n;if(by)this.hitBy=by;if(this.hp<=0&&!this.dead){if(this.fire<=0){this.fire=0.01;}}}
  explode(){if(this.dead)return;this.dead=true;this.fire=0;this.hp=0;this.body.geometry=this.body.geometry.clone();this.deform=true;const p=this.body.geometry.attributes.position as THREE.BufferAttribute;for(let i=0;i<p.count;i++){const x=p.getX(i),y=p.getY(i),z=p.getZ(i),n=Math.sin(x*9+z*7)*Math.cos(y*11+x*5);p.setXYZ(i,x*(0.94+n*0.05),y*(0.86+n*0.06),z*(0.96+n*0.04));}this.body.geometry.computeVertexNormals();this.body.material=burntMat;this.glass.visible=false;this.head.material=M.dark;this.tail.material=M.dark;this.vy=6;this.siren=false;bus.emit('explode',{x:this.x,y:this.y+0.6,z:this.z,r:7,src:this,by:this.hitBy});}
  circles():number[]{if(this.d.kind==='bike')return[0.4,-0.4];const o=this.d.L/2-this.d.W/2;return[o,0,-o];}
  update(dt:number){
    const d=this.d,fx=this.fx,fz=this.fz,wet=U.uWet.value;
    if(this.parked&&!this.driver&&this.speed<0.05&&!this.air&&!this.fire){this.idle+=dt;return;}
    if(this.fire>0){this.fire+=dt;if(this.fire>5.5){this.explode();return;}}
    let f=this.vx*fx+this.vz*fz,s=this.vx*fz-this.vz*fx;this.f=f; // forward and right-hand slip
    const dmg=lerp(1,0.6,clamp01(1-this.hp/d.hp)),onW=this.boat?isWater(this.x,this.z)||d.kind==='air':true;
    const top=d.top*this.top*(this.boost>0?1.35:1)*dmg*(d.kind==='air'&&!isWater(this.x,this.z)?0.35:1);
    const grounded=this.air<=0;let ax=0;
    if(this.driver===null&&!this.dead){this.thr=0;this.hb=this.parked;}
    if(grounded&&!this.dead&&onW){const t=this.thr;
      if(t>0)ax=f<-0.5?d.acc*1.5:t*d.acc*(this.boost>0?1.6:1)*Math.max(0,1-Math.pow(Math.max(0,f)/top,1.7));
      else if(t<0)ax=f>0.8?t*(this.boat?6:22):f>-top*0.32?t*d.acc*0.65:0;
      ax-=f*(this.boat?0.22:0.055)+Math.sign(f)*Math.min(Math.abs(f)*2,this.hb?9:Math.abs(t)<0.05?(this.boat?1.2:1.9):0.3);}
    if(this.dead||!this.driver)ax-=clamp(f*2.2,-6,6);
    if(grounded){f+=ax*dt;
      const v=Math.abs(f),ms=d.steer*lerp(1,0.2,clamp01(v/42)),st=clamp(this.steer,-1,1)*ms;
      let g=d.grip*(1-wet*0.32)*(this.dead?0.5:1);const slide=Math.abs(s);let brk=1;if(this.hb&&!this.boat)brk=0.16;else if(slide>4.5)brk=0.42;
      const want=this.boat?st*clamp(f*0.55,-2.2,2.2):f*Math.tan(st)/d.wb,lim=(g*2.1)/Math.max(4,v)*(this.hb?1.85:1);
      this.yr=damp(this.yr,clamp(want,-lim,lim)*(this.hb&&v>6?1.35:1),this.boat?2.6:this.hb?5.5:9,dt);
      s=damp(s,0,g*brk,dt);this.slip=slide>1.6&&!this.boat?clamp01((slide-1.6)/5):this.hb&&v>5?0.6:0;
    }else this.yr*=1-dt*0.4;
    this.ry=wrapA(this.ry+this.yr*dt);
    const nfx=Math.sin(this.ry),nfz=Math.cos(this.ry);this.vx=nfx*f+nfz*s;this.vz=nfz*f-nfx*s;
    if(this.boost>0)this.boost-=dt;
    this.x+=this.vx*dt;this.z+=this.vz*dt;
    // Vertical
    if(this.boat&&(isWater(this.x,this.z)||d.kind==='boat')){const by=WATER+Math.sin(U.uTime.value*1.3+this.x*0.1)*0.06+clamp(f/top,0,1)*0.16;this.y=damp(this.y,by,6,dt);this.air=0;this.pp=damp(this.pp,-clamp(f/top,0,1)*0.13-ax*0.004+Math.sin(U.uTime.value*1.1)*0.015,4,dt);this.rr=damp(this.rr,-this.yr*0.16*clamp01(f/8),4,dt);
      if(d.kind==='boat'&&!isWater(this.x+nfx*2,this.z+nfz*2)||d.kind==='boat'&&!isWater(this.x,this.z)){const q=0.6;const gx=base(this.x+q,this.z)-base(this.x-q,this.z),gz=base(this.x,this.z+q)-base(this.x,this.z-q),l=Math.hypot(gx,gz)||1;this.x-=gx/l*dt*4;this.z-=gz/l*dt*4;this.vx*=1-dt*3;this.vz*=1-dt*3;if(l<0.001){this.x-=this.vx*dt*1.5;this.z-=this.vz*dt*1.5;}}}
    else{const hl=d.wb*0.5,hw=d.W*0.4,H=(a:number,b:number)=>floorAt(this.x+nfx*a+nfz*b,this.z+nfz*a-nfx*b,this.y+0.1,0.15,0.55);
      const a=H(hl,hw),b=H(hl,-hw),c=H(-hl,hw),e=H(-hl,-hw),gy=(a+b+c+e)/4;const wy=d.kind!=='air'&&isWater(this.x,this.z);
      if(this.y>gy+0.28||this.vy>1.5){this.air+=dt;this.vy-=20*dt;this.y+=this.vy*dt;if(this.y<=gy){this.y=gy;if(this.vy<-9){bus.emit('land',{v:this,s:-this.vy});this.damage((-this.vy-9)*1.8);}this.vy=0;this.air=0;}this.pitch=damp(this.pitch,-this.vy*0.012,1.5,dt);}
      else{const py=this.y;this.y=damp(this.y,gy,22,dt);this.vy=clamp((this.y-py)/Math.max(dt,0.001),-4,9);if(this.vy<1.5)this.vy=0;this.air=0;const kp=Math.atan2((c+e-a-b)/2,d.wb),kr=Math.atan2((a+c-b-e)/2,d.W*0.8);this.pitch=damp(this.pitch,kp,14,dt);this.roll=damp(this.roll,kr,14,dt);if(this.vy>=1.5&&this.speed>9)this.air=0.001;}
      this.pp=damp(this.pp,clamp(-ax*0.0042,-0.06,0.09),7,dt);this.rr=damp(this.rr,d.kind==='bike'?-clamp(this.yr*f*0.045,-0.75,0.75):clamp(this.yr*f*0.0045,-0.09,0.09),7,dt);
      if(wy&&this.y<WATER-0.6&&!this.dead){this.dead=true;bus.emit('sink',this);}if(wy&&this.y<WATER){this.vx*=1-dt*2;this.vz*=1-dt*2;}}
    this.collide(dt);
    this.spin+=f/Math.max(0.2,d.wr)*dt;
  }
  collide(dt:number){const cs=this.circles(),r=this.d.kind==='bike'?0.35:this.d.W/2*0.97,p={x:0,z:0};
    for(const o of cs){const ox=this.fx*o,oz=this.fz*o;p.x=this.x+ox;p.z=this.z+oz;const bx=p.x,bz=p.z;
      if(pushOut(p,this.y+0.1,this.y+this.d.H*0.8,r,0.5)){const dx=p.x-bx,dz=p.z-bz,l=Math.hypot(dx,dz);if(l<1e-5)continue;const nx=dx/l,nz=dz/l,vn=this.vx*nx+this.vz*nz;this.x+=dx;this.z+=dz;
        if(vn<0){const imp=-vn;const e=imp>6?0.28:0.05;this.vx-=nx*vn*(1+e);this.vz-=nz*vn*(1+e);const tx=this.vx*0.02;void tx;this.vx*=1-0.12;this.vz*=1-0.12;const tq=(ox*nz-oz*nx);this.yr+=clamp(-tq*imp*0.09,-2.4,2.4);
          if(imp>3)this.impact(imp,p.x-nx*r,p.z-nz*r,hit.box);}}}
  }
  impact(s:number,x:number,z:number,what:any){const now=performance.now();if(now-this.lastHit<130)return;this.lastHit=now;this.dent(x,z,clamp01((s-3)/22));this.damage(Math.max(0,s-5)*(this.boat?1.4:1.05)*(this.driver?.isPlayer?0.8:0.6),what);bus.emit('crash',{v:this,s,x,y:this.y+0.6,z,what});}
  sync(dt:number){const g=this.g;g.position.set(this.x,this.y,this.z);g.rotation.set(this.pitch+this.pp,this.ry,this.roll+this.rr);g.updateMatrixWorld();if(this.fan&&this.driver)this.fan.rotation.z+=dt*(12+Math.abs(this.thr)*30);
    const on=!this.dead&&!!this.driver&&(U.uNight.value>0.3||this.lights);if(!this.dead){this.head.material=on?M.head1:M.head0;this.tail.material=this.driver&&(this.thr<0||this.hb)&&this.f>0.5?M.tail2:on?M.tail1:M.tail0;}
    if(this.lamps.length){const b=(performance.now()*0.006|0)%2;this.lamps[0].material=this.siren?(b?M.red:M.dark):M.dark;this.lamps[1].material=this.siren?(b?M.dark:M.blue):M.dark;}}
  pushWheels(){const d=this.d;if(!d.wr||wheels.count>395)return;const bk=d.kind==='bike',n=bk?2:4;for(let i=0;i<n;i++){const fr=i<(bk?1:2),s=i%2?-1:1;te.set(this.spin,fr?-0+this.steer*0.45:0,0,'YXZ');tq.setFromEuler(te);const w=d.wr*(bk?0.42:0.62);tp.set(bk?0:s*(d.W/2-w*0.2),d.wr-(this.dead?0.08:0),(fr?1:-1)*d.wb/2*(bk?1.12:1));ts.set(w,d.wr,d.wr);tm.compose(tp,tq,ts);wm.multiplyMatrices(this.g.matrixWorld,tm);wheels.setMatrixAt(wheels.count++,wm);}}
}
/** Pairwise vehicle collisions using three circles per body. */
export function vehicleContacts(near:Vehicle[]){
  for(let i=0;i<near.length;i++)for(let j=i+1;j<near.length;j++){const a=near[i],b=near[j],dx=b.x-a.x,dz=b.z-a.z;const R2=(a.d.L+b.d.L)/2+0.3;if(dx*dx+dz*dz>R2*R2||Math.abs(a.y-b.y)>1.6)continue;if(a.parked&&b.parked)continue;
    let best=0,bnx=0,bnz=0,bx=0,bz=0,oa=0,ob=0;const ra=a.d.W/2*0.95,rb=b.d.W/2*0.95;
    for(const p of a.circles())for(const q of b.circles()){const ax=a.x+a.fx*p,az=a.z+a.fz*p,cx=b.x+b.fx*q,cz=b.z+b.fz*q,ex=cx-ax,ez=cz-az,l=Math.hypot(ex,ez)||0.01,pen=ra+rb-l;if(pen>best){best=pen;bnx=ex/l;bnz=ez/l;bx=ax+bnx*ra;bz=az+bnz*ra;oa=p;ob=q;}}
    if(best<=0)continue;const ma=a.d.mass,mb=b.d.mass,ta=mb/(ma+mb),tb=1-ta;a.x-=bnx*best*ta;a.z-=bnz*best*ta;b.x+=bnx*best*tb;b.z+=bnz*best*tb;
    const rv=(b.vx-a.vx)*bnx+(b.vz-a.vz)*bnz;if(rv>=0)continue;const J=-(1.25)*rv;a.vx-=bnx*J*ta;a.vz-=bnz*J*ta;b.vx+=bnx*J*tb;b.vz+=bnz*J*tb;
    a.yr+=clamp((a.fx*oa*bnz-a.fz*oa*bnx)*J*ta*0.12,-2,2);b.yr-=clamp((b.fx*ob*bnz-b.fz*ob*bnx)*J*tb*0.12,-2,2);if(b.parked&&-rv>1)b.parked=false;if(a.parked&&-rv>1)a.parked=false;
    if(-rv>3){a.hitBy=b.driver||a.hitBy;b.hitBy=a.driver||b.hitBy;a.impact(-rv*ta*1.5,bx,bz,b);b.impact(-rv*tb*1.5,bx,bz,a);}}
}
export function nearestVehicle(x:number,z:number,y:number,r:number,ok:(v:Vehicle)=>boolean=()=>true){let b:Vehicle=null,bd=r;for(const v of vehicles){const d=Math.hypot(v.x-x,v.z-z)-v.d.W*0.5;if(d<bd&&Math.abs(v.y-y)<2.2&&ok(v)){bd=d;b=v;}}return b;}
