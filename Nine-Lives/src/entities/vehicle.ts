import * as THREE from 'three';
import { caster } from '../world/light';
import { VEH, VDef } from '../data/vehicles';
import { clamp, clamp01, damp, lerp, R, bus, wrapA } from '../core/util';
import { floorAt, pushOut, hit, query, topAt } from '../world/collide';
import { base, isWater, WATER, terrain } from '../world/terrain';
import { U, link } from '../world/materials';
import { Kit } from '../world/props';

/** Paint, chrome, rubber and trim share one material; the shader tells them apart by colour. */
const mkPaint=(cls:string)=>{const m=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.3,metalness:0.25,envMapIntensity:1.25,side:THREE.DoubleSide});m.defines={...m.defines,G_CLS:cls};
  m.onBeforeCompile=s=>{link(s);s.vertexShader='varying vec3 vLP;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvLP=position;');s.fragmentShader='varying vec3 vLP;uniform highp sampler2DArray uSurf;uniform float uWet;float pR,pM,pC;\n'+s.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
   float lm=dot(vColor,vec3(.33)),ch=max(vColor.r,max(vColor.g,vColor.b))-min(vColor.r,min(vColor.g,vColor.b));pC=1.;pR=.24;pM=.12;
   if(lm<.03){pR=.55;pM=0.;pC=.25;}else if(lm>.55&&lm<.72&&ch<.13&&ch>.05){pR=.16;pM=1.;pC=0.;}
   float dirt=texture(uSurf,vec3(vLP.zy*.35,10.)).x*smoothstep(.75,.15,vLP.y);diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.16,.13,.1),dirt*.5*(1.-uWet));pR=mix(pR,.7,dirt*.8);pR*=1.-.4*uWet;`)
   .replace('#include <roughnessmap_fragment>','float roughnessFactor=pR;').replace('#include <metalnessmap_fragment>','float metalnessFactor=pM;')
   .replace('#include <opaque_fragment>',`{vec3 cv=normalize(vViewPosition);float cf=.04+.96*pow(1.-clamp(dot(cv,normal),0.,1.),5.);vec3 cr=normalize((vec4(reflect(-cv,normal),0.)*viewMatrix).xyz);
    #ifdef USE_ENVMAP
    vec3 cc=textureCubeUV(envMap,cr,.03).rgb*envMapIntensity;outgoingLight+=cc*cf*pC*.9;
    #endif
    }\n#include <opaque_fragment>`);};return m;};
const paintMat=mkPaint('.25'),paintMatP=mkPaint('.5');
const burntMat=new THREE.MeshStandardMaterial({color:0x2a2624,roughness:1,side:THREE.DoubleSide});
const winMat=new THREE.MeshStandardMaterial({color:0x0b1216,roughness:0.03,metalness:0.2,transparent:true,opacity:0.6,side:THREE.DoubleSide,envMapIntensity:1.6,depthWrite:false});
const LM=(c:number,k:number)=>new THREE.MeshBasicMaterial({color:new THREE.Color(c).multiplyScalar(k)});
const M={head0:new THREE.MeshStandardMaterial({color:0xf4f4ea,roughness:0.1}),head1:LM(0xfff0cc,4.5),tail0:new THREE.MeshStandardMaterial({color:0x9a1420,roughness:0.2}),tail1:LM(0xff1a22,1.6),tail2:LM(0xff1a22,6),red:LM(0xff1830,7),blue:LM(0x2850ff,8),dark:LM(0x14141c,1),taxi:LM(0xffd070,2.2)};
/** Smooth parametric patch: positions from f(i,j), analytic-ish normals, one colour per quad (null = skip, 1 = glass). */
type V3=[number,number,number];
function patch(n:number,m:number,f:(i:number,j:number)=>V3,col:(i:number,j:number)=>THREE.Color|1|null,out:{b:Kit,g:Kit},flip=1){
  const P:V3[][]=[];for(let i=0;i<=n;i++){P.push([]);for(let j=0;j<=m;j++)P[i].push(f(i,j));}
  const NN:V3[][]=P.map((r,i)=>r.map((_,j)=>{const a=P[Math.min(n,i+1)][j],b=P[Math.max(0,i-1)][j],c=P[i][Math.min(m,j+1)],d=P[i][Math.max(0,j-1)];const ux=a[0]-b[0],uy=a[1]-b[1],uz=a[2]-b[2],vx=c[0]-d[0],vy=c[1]-d[1],vz=c[2]-d[2];let x=uy*vz-uz*vy,y=uz*vx-ux*vz,z=ux*vy-uy*vx;const l=(Math.hypot(x,y,z)||1)*flip;return[x/l,y/l,z/l] as V3;}));
  const A={p:[] as number[],n:[] as number[],c:[] as number[]},Gs={p:[] as number[],n:[] as number[],c:[] as number[]};
  for(let i=0;i<n;i++)for(let j=0;j<m;j++){const k=col(i,j);if(!k)continue;const T=k===1?Gs:A,c=k===1?[0,0,0]:[k.r,k.g,k.b];const q=[[i,j],[i+1,j],[i+1,j+1],[i,j],[i+1,j+1],[i,j+1]];if(flip<0)q.reverse();for(const [a,b] of q){T.p.push(...P[a][b]);T.n.push(...NN[a][b]);T.c.push(...c);}}
  if(A.p.length)out.b.raw(A.p,A.n,A.c,new Array(A.p.length).fill(0));if(Gs.p.length)out.g.raw(Gs.p,Gs.n,Gs.c,new Array(Gs.p.length).fill(0));}
const cat=(a:number,b:number,c:number,d:number,t:number)=>{const m1=(c-a)*.5,m2=(d-b)*.5,t2=t*t,t3=t2*t;const v=(2*t3-3*t2+1)*b+(t3-2*t2+t)*m1+(-2*t3+3*t2)*c+(t3-t2)*m2;return clamp(v,Math.min(b,c)-.03,Math.max(b,c)+.03);};
/** Loft body sections into a smooth hull with rounded shoulders, a waistline crease and cut wheel arches. */
function loft(k:Kit,st:number[][],c:THREE.Color,under:THREE.Color,arch:{z:number[],r:number,y:number}|null=null){ // [z, halfW, yBottom, yBelt, yTop, crown]
  const S:number[][]=[];for(let i=0;i<st.length-1;i++){const a=st[Math.max(0,i-1)],b=st[i],e=st[i+1],d=st[Math.min(st.length-1,i+2)],n=Math.max(1,Math.round(Math.abs(e[0]-b[0])/.1));for(let q=0;q<n;q++){const t=q/n;S.push([lerp(b[0],e[0],t),...[1,2,3,4].map(x=>cat(a[x],b[x],e[x],d[x],t)),lerp(b[5]??.03,e[5]??.03,t)]);}}S.push([...st[st.length-1].slice(0,5),st[st.length-1][5]??.03]);
  const ring=(s:number[]):V3[]=>{const [z,w,b,m,t,cr]=s,H=m-b;const h:number[][]=[[.7,b],[.9,b+.004],[.965,b+.035],[.99,b+.09],[1,b+.32*H],[1,b+.5*H],[.99,b+.66*H],[.982,b+.735*H],[.988,b+.765*H],[.978,b+.86*H],[.955,b+.95*H],[.925,m],[.88,lerp(m,t,.62)],[.8,t],[.62,t+cr*.45],[.4,t+cr*.78],[.2,t+cr*.95],[0,t+cr]];const R:V3[]=h.map(q=>[q[0]*w,q[1],z]);for(let i=h.length-2;i>=0;i--)R.push([-h[i][0]*w,h[i][1],z]);return R;};
  if(arch)for(const s of S)for(const z of arch.z){const q0=clamp01(1-(Math.abs(s[0]-z)-arch.r*.55)/(arch.r*1.05)),q=q0*q0*(3-2*q0);s[3]=Math.max(s[3],lerp(s[3],arch.y+arch.r+.055,q));}
  const Rg=S.map(ring),M=Rg[0].length-1;
  if(arch)for(const r of Rg)for(let i=0;i<=M;i++){const v=r[i],j=Math.min(i,M-i);for(const z of arch.z){const dz=v[2]-z,dy=v[1]-arch.y,d=Math.hypot(dz,dy);if(d<arch.r&&j<9){const e=arch.r/Math.max(d,.02);if(dy<0&&Math.abs(dz)<arch.r*.75&&v[1]<arch.y){v[1]=arch.y+Math.sqrt(Math.max(0,arch.r*arch.r-dz*dz));}else{v[2]=z+dz*e;v[1]=arch.y+dy*e;}}}}
  const o={b:k,g:k};patch(Rg.length-1,M,(i,j)=>Rg[i][j],()=>c,o,1);
  patch(Rg.length-1,1,(i,j)=>[Rg[i][j?M:0][0],Rg[i][0][1],S[i][0]],()=>under,o,-1);
  for(const e of [0,Rg.length-1]){const r=Rg[e],s=e?-1:1,P:number[]=[],C:number[]=[],N:number[]=[],my=r.reduce((q,v)=>q+v[1],0)/r.length;for(let j=0;j<M;j++){const t=s>0?[r[j],r[j+1]]:[r[j+1],r[j]];P.push(0,my,r[0][2]+s*.035,...t[0],...t[1]);for(const v of [[0,my],t[0],t[1]]){const nx=v[0]*.6,ny=((v[1] as number)-my)*1.4,l=Math.hypot(nx,ny,1);N.push(nx/l,ny/l,s/l);C.push(c.r,c.g,c.b);}}k.raw(P,N,C,new Array(P.length).fill(0));}}
/** Curved cabin: windscreen, roof and rear screen in one surface, split into glass and painted pillars. */
function cabin(k:Kit,gl:Kit,d:VDef,w:number,y0:number,c:THREE.Color){const [z1,z2,z3,z4]=d.cab,y1=d.roof-.02,wb=w*.86,wt=d.box?w*.9:Math.max(.5,w*.68),zm=d.box?z2-1.15:lerp(z2,z3,.42),B=.045;
  const zs:number[]=[];const seg=(a:number,b:number,n:number)=>{for(let i=0;i<n;i++)zs.push(lerp(a,b,i/n));};const pil=.032;seg(z1,z2+.02,9);seg(z2+.02,zm+pil,4);seg(zm+pil,zm-pil,1);seg(zm-pil,z3+.02,5);seg(z3+.02,z4,8);zs.push(z4);
  const us=[-1,-.93,-.82,-.7,-.61,-.555,-.52,-.485,-.45,-.3,-.15,0,.15,.3,.45,.485,.52,.555,.61,.7,.82,.93,1];
  const T=(z:number)=>{let t:number;if(z>z2)t=1-(z-z2)/(z1-z2);else if(z<z3)t=1-(z3-z)/(z3-z4);else t=1;const q=Math.sin(Math.min(1,Math.max(0,t))*Math.PI/2);const e=lerp(t,q,.45);return y0+(y1-y0-B*Math.pow(Math.abs((z-(z2+z3)/2)/((z1-z4)/2)),2)*.6)*Math.min(1,Math.max(0,e));};
  const wid=(y:number)=>{const t=clamp01((y-y0)/(y1-y0));return lerp(wb,wt,t*.75+t*t*.25);};
  patch(zs.length-1,us.length-1,(i,j)=>{const z=zs[i],u=us[j],a=Math.abs(u),s=Math.sign(u),t=T(z),W=wid(t);if(a<=.5){const q=a/.5,rd=Math.pow(q,6)*.03;return[s*W*q*(1-.0),t+B*(1-q*q)*Math.min(1,(t-y0)*4)-rd*Math.min(1,(t-y0)*3),z];}const q=(a-.5)/.5,y=lerp(t-.03*Math.min(1,(t-y0)*3),y0-.05,q);return[s*(wid(Math.max(y0,y))+.012*Math.sin(q*3.14)),y,z];},
   (i,j)=>{const z=(zs[i]+zs[i+1])/2,u=Math.abs((us[j]+us[j+1])/2),t=T(z);if(z>z2+.02||z<z3+.02&&!d.box){if(u<.485)return t>y0+.03&&t<y1-.045?1:c;if(u<.61)return c;return z>z2?(u<.93&&t>y0+.14?1:c):(u<.93&&t>y0+.2&&z>lerp(z3,z4,.5)?1:c);}
     if(u<.555)return c;if(d.box&&z<zm)return c;if(Math.abs(z-zm)<pil)return c;return u<.93?1:c;},{b:k,g:gl},-1);}
interface VG{ body:THREE.BufferGeometry; glass:THREE.BufferGeometry; head:THREE.BufferGeometry; tail:THREE.BufferGeometry }
const vg=new Map<string,VG>();
function quadG(q:number[][]){const g=new THREE.BufferGeometry();const [a,b,c,d]=q;g.setAttribute('position',new THREE.Float32BufferAttribute([...a,...b,...c,...a,...c,...d],3));g.computeVertexNormals();return g;}
function model(d:VDef,col:number):VG{
  const key=d.id+col;if(vg.has(key))return vg.get(key);
  const c=new THREE.Color(col),dk=new THREE.Color(0x1c1d22),h=d.L/2,w=d.W/2,k=new Kit(),gl=new Kit(),hd=new Kit(),tl=new Kit(),DK=0x1c1d22,CH=0xc8ced6,zf=d.wb/2,zr=-d.wb/2,PC=col;
  if(d.kind==='car'){const lo=d.low,b=d.belt,ho=d.hood;const sport=d.id==='sports',mus=d.id==='muscle';
    loft(k,[[h,w*0.80,lo+0.12,lo+(ho-lo)*0.6,ho*(sport?0.7:0.84)-0.03,.01],[h-0.09,w*0.9,lo+.04,lo+(ho-lo)*0.7,ho*(sport?0.78:0.9)-.01,.015],[h-0.34,w*0.965,lo,lo+(ho-lo)*0.8,ho*(sport?0.86:0.955),.025],[zf,w,lo,b*(sport?0.93:0.96),ho,sport?0.02:0.05],[d.cab[0]-0.05,w,lo,b,b+0.02,.03],[0,w*0.985,lo,b,b+0.02,.03],[d.cab[3]+0.1,w,lo,b+0.01,b+0.03,.03],[zr,w*1.01,lo,b+0.02,b+0.03,.03],[-h+0.36,w*0.98,lo+0.02,b*0.99,b+0.02,.03],[-h+0.1,w*0.93,lo+0.09,b*0.95,b-.005,.02],[-h,w*0.84,lo+0.18,b*0.86,b*0.92,.01]],c,dk,{z:[zf,zr],r:d.wr*1.16,y:d.wr+.02});
    const [z1,z2,z3,z4]=d.cab,y0=b+.02,y1=d.roof-.04,cwT=d.box?w*0.88:Math.max(0.5,w*0.66),zm=d.box?z2-1.15:lerp(z2,z3,0.42);cabin(k,gl,d,w,y0,c);
    for(const s of [1,-1]){k.box(DK,s*(w*0.975),lo+0.05,0,0.05,0.1,d.wb*0.6).box(CH,s*(w*0.985),b-0.15,zm+0.2,0.03,0.025,0.17).box(CH,s*(w*0.985),b-0.15,zm-0.75>zr+.5?zm-.75:zm+.2,0.03,0.025,0.17);k.ball(PC,s*(w+0.1),b+0.12,z1-0.2,0.1,.62,10,.95,.6).box(DK,s*(w+.01),b+.08,z1-.2,.14,.03,.04).box(DK,s*w*1.002,(lo+b)*.5+.02,zm+.0,.006,(b-lo)*.8,.012);}
    // Cabin interior
    k.box(DK,0,lo+0.14,(z1+z4)/2,w*1.5,0.05,z1-z4).box(0x3a3f4a,0.4*w/0.9,d.seat[1]+0.02,d.seat[2]-0.12,0.46,0.12,0.5).box(0x3a3f4a,-0.4*w/0.9,d.seat[1]+0.02,d.seat[2]-0.12,0.46,0.12,0.5).box(0x3a3f4a,0.4*w/0.9,d.seat[1]+0.3,d.seat[2]-0.42,0.44,0.5,0.1,0,-0.15).box(0x3a3f4a,-0.4*w/0.9,d.seat[1]+0.3,d.seat[2]-0.42,0.44,0.5,0.1,0,-0.15).box(0x24272e,0,b-0.03,z1-0.28,w*1.5,0.14,0.3);
    k.add(new THREE.TorusGeometry(0.15,0.018,6,14),0x15161a,d.seat[0],b+0.03,z1-0.5,-0.5);
    // Arches, bumpers, grille, lights
    for(const z of [zf,zr])for(const s of [1,-1])k.cyl(0x060607,s*(w-0.3),d.wr+0.03,z,d.wr*1.19,d.wr*1.19,0.06,20,0,Math.PI/2);
    k.add(new THREE.CapsuleGeometry(.065,w*1.5,4,10),mus?CH:DK,0,lo+0.14,h-.0,0,0,Math.PI/2,1,1,.8).add(new THREE.CapsuleGeometry(.065,w*1.5,4,10),mus?CH:DK,0,lo+0.21,-h+.0,0,0,Math.PI/2,1,1,.8).box(DK,0,lo+(ho-lo)*0.5,h+0.012,w*0.92,(ho-lo)*0.24,0.05).box(CH,0,lo+(ho-lo)*0.63,h+0.03,w*0.94,.018,0.03).box(CH,0,lo+(ho-lo)*0.5,h+0.036,w*0.88,.01,0.02).box(CH,0,lo+(ho-lo)*0.44,h+0.036,w*0.86,.01,0.02).box(0xf4f4ea,0,lo+0.22,-h-0.065,0.42,0.13,0.015).box(0xf4f4ea,0,lo+0.14,h+0.065,0.42,0.11,0.015);
    for(const s of [1,-1]){hd.add(new THREE.SphereGeometry(1,14,8),0xffffff,s*w*0.665,lo+(ho-lo)*0.62,h-0.02,0,s*.3,s*(sport?.16:.05),w*.17,sport?.045:.075,.09);k.add(new THREE.SphereGeometry(1,14,8),DK,s*w*0.665,lo+(ho-lo)*0.62,h-0.055,0,s*.3,s*(sport?.16:.05),w*.2,sport?.062:.095,.09);tl.add(new THREE.CapsuleGeometry(1,2.2,3,8),0xffffff,s*w*(mus||sport?.52:.62),lerp(lo,b,0.72),-h+0.035,0,0,Math.PI/2,mus||sport?.034:.055,w*(mus||sport?.13:.075),.07);k.cyl(CH,s*w*0.55,lo+0.05,-h-0.03,0.045,0.045,0.16,8,Math.PI/2);}
    if(d.spoiler){k.box(PC,0,b+(sport?0.26:0.14),-h+0.18,w*1.75,0.04,0.3,0,-0.12);for(const s of [1,-1])k.box(DK,s*w*0.6,b+(sport?0.13:0.07),-h+0.2,0.05,sport?0.26:0.14,0.16);}
    if(mus)for(const s of [1,-1])k.box(0xf4f0e6,s*0.2,ho+0.045,zf-0.1,0.16,0.02,1.7,0,-0.0).box(0xf4f0e6,s*0.2,d.roof+0.02,(z2+z3)/2,0.16,0.02,z2-z3);if(mus)k.box(PC,0,ho+0.07,zf-0.25,0.5,0.12,0.7);
    if(d.light==='taxi'){k.box(0x20222a,0,d.roof+0.02,-0.3,0.7,0.05,0.24);for(const s of [1,-1])for(let i=0;i<7;i++)k.box(i%2?0x1c1d22:0xffffff,s*(w+0.0),b-0.09,-1+i*0.3,0.015,0.12,0.15);}
    if(d.light==='police'){k.box(DK,0,d.roof+0.03,(z2+z3)/2+0.2,cwT*1.7,0.05,0.26);if(d.id==='police')for(const s of [1,-1])k.box(0xf4f4f0,s*(w*0.992),(lo+b)/2+0.08,-0.15,0.03,(b-lo)*0.7,1.75).box(0xffc42e,s*(w*1.01),(lo+b)/2+0.1,0.1,0.01,0.2,0.2);}
    if(d.id==='van')for(const s of [1,-1])k.box(0xff7a66,s*(w*0.94),1.5,-0.7,0.03,0.24,2.7).box(0x2fb8ac,s*(w*0.95),1.28,-0.7,0.03,0.1,2.7);
  }else if(d.kind==='bike'){
    k.add(new THREE.CapsuleGeometry(.13,.34,4,10),PC,0,.74,.42,-.9,0,0,.9,1,.9).add(new THREE.CapsuleGeometry(.1,.4,4,10),0x23252b,0,.76,-.5,1.35,0,0,1.15,1,.7).box(0x2a2c32,0,0.42,0,0.2,0.28,0.5).cyl(0x8a9098,0,0.36,0.06,0.13,0.13,0.3,10,0,Math.PI/2).ball(PC,0,0.76,0.2,0.2,0.75,10,0.85,1.5).box(0x23252b,0,0.72,-0.35,0.26,0.1,0.75).box(PC,0,0.76,-0.75,0.2,0.12,0.36,0,0.3).cyl(CH,0.09,0.62,0.56,0.025,0.025,0.8,6,-0.42).cyl(CH,-0.09,0.62,0.56,0.025,0.025,0.8,6,-0.42).cyl(DK,0,0.99,0.42,0.018,0.018,0.68,6,0,Math.PI/2).box(PC,0,0.7,0.72,0.16,0.05,0.4).cyl(CH,0.17,0.32,-0.45,0.045,0.06,0.7,8,Math.PI/2-0.15).box(DK,0,0.36,-0.45,0.1,0.07,0.62);
    hd.ball(0xffffff,0,0.86,0.6,0.1,1,10);tl.box(0xffffff,0,0.8,-0.94,0.14,0.06,0.04);gl.add(quadG([[0.16,0.98,0.52],[-0.16,0.98,0.52],[-0.12,1.2,0.4],[0.12,1.2,0.4]]),0);
  }else if(d.kind==='boat'){
    loft(k,[[h,0.06,0.42,0.72,0.8],[h-0.7,w*0.5,0.05,0.66,0.78],[h-1.7,w*0.86,-0.25,0.62,0.76],[0.5,w,-0.34,0.58,0.72]],c,new THREE.Color(0x8a2f2f));loft(k,[[0.5,w,-0.34,0.58,0.16],[-h+0.6,w*0.97,-0.32,0.56,0.12],[-h,w*0.92,-0.25,0.54,0.3]],c,new THREE.Color(0x8a2f2f));
    k.box(0x3a2f2a,0,0.14,-1.1,w*1.7,0.04,3).box(0xfff2df,0.45,0.42,-0.75,0.55,0.4,0.5).box(0xfff2df,-0.45,0.42,-0.75,0.55,0.4,0.5).box(0xfff2df,0,0.42,-2.2,w*1.5,0.45,0.6).box(PC,0,0.75,0.35,w*1.4,0.2,0.4).box(0x24272e,0,0.55,-h-0.15,0.5,0.8,0.4).box(DK,0,-0.2,-h-0.2,0.14,1,0.2);k.add(new THREE.TorusGeometry(0.17,0.02,6,14),0x15161a,0.45,0.82,0.05,-0.6);
    gl.add(quadG([[w*0.85,0.8,0.5],[-w*0.85,0.8,0.5],[-w*0.7,1.25,0.15],[w*0.7,1.25,0.15]]),0);for(const s of [1,-1])hd.box(0xffffff,s*0.3,0.68,h-0.7,0.14,0.08,0.1);tl.box(0xffffff,0,0.66,-h-0.02,0.5,0.06,0.04);
  }else{
    loft(k,[[h,w*0.8,0.2,0.34,0.4],[h-0.7,w,-0.08,0.3,0.38],[-h,w,-0.12,0.3,0.36]],c,dk);k.box(0x8f7a5a,0,0.42,0.3,w*1.7,0.04,3.6).cyl(DK,0,0.65,-0.2,0.05,0.08,0.5,8).box(0x3a3f4a,0,0.88,-0.25,0.6,0.1,0.5).box(0x3a3f4a,0,1.12,-0.5,0.6,0.5,0.08);
    for(const s of [1,-1]){k.cyl(CH,s*0.75,0.95,-1.3,0.03,0.03,1.3,6,0.35);k.box(PC,s*0.35,1.6,-2.55,0.04,1.1,0.5);}k.box(DK,0,0.95,-1.55,0.6,0.7,0.8).add(new THREE.TorusGeometry(1.0,0.03,6,22),CH,0,1.5,-2.1);for(let i=0;i<4;i++)k.box(CH,0,1.5,-2.14,2,0.018,0.018,0,0,i*Math.PI/4);hd.box(0xffffff,0,0.46,h-0.2,0.3,0.12,0.06);tl.box(0xffffff,0,0.4,-h,0.5,0.06,0.04);
  }
  const g:VG={body:k.build(),glass:gl.parts.length?gl.build():null,head:hd.build(),tail:tl.build()};vg.set(key,g);return g;
}
/* wheels: one instanced mesh for the whole city */
const WG=(()=>{const k=new Kit();const lathe=(pts:number[][],c:number,n=22)=>{const g=new THREE.LatheGeometry(pts.map(q=>new THREE.Vector2(q[0],q[1])),n);g.rotateZ(Math.PI/2);k.add(g,c);};
  lathe([[.66,-.3],[.8,-.34],[.94,-.31],[1,-.2],[1,.2],[.94,.31],[.8,.34],[.66,.3]],0x17181b);for(const s of [1,-1]){lathe([[.67,s*.3],[.62,s*.33],[.58,s*.24],[.5,s*.12]],0xaab0b8,18);k.cyl(0x1a1b1f,s*.1,0,0,.6,.6,.04,18,0,Math.PI/2);k.cyl(0xb9bfc7,s*.27,0,0,.12,.13,.08,10,0,Math.PI/2);for(let i=0;i<5;i++){const a=i*Math.PI*2/5;k.add(new THREE.BoxGeometry(.07,.52,.13),0xb9bfc7,s*.25,Math.cos(a)*.34,Math.sin(a)*.34,a,0,0);}}return k.build();})();
/** Materials that only appear once something happens (player at the wheel, wrecks, lights on). */
export const rareMats=()=>[paintMatP,burntMat,winMat,...Object.values(M)] as THREE.Material[];
export const wheels=new THREE.InstancedMesh(WG,new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.42,metalness:0.55}),400);wheels.frustumCulled=false;wheels.instanceMatrix.setUsage(THREE.DynamicDrawUsage);caster(wheels);wheels.count=0;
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
    this.body=new THREE.Mesh(undefined,paintMat);caster(this.body);this.body.receiveShadow=true;this.glass=new THREE.Mesh(undefined,winMat);this.glass.renderOrder=3;this.head=new THREE.Mesh(undefined,M.head0);this.tail=new THREE.Mesh(undefined,M.tail0);this.g.add(this.body,this.glass,this.head,this.tail);this.g.rotation.order='YXZ';this.paint(this.color);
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
    const p=this.body.geometry.attributes.position as THREE.BufferAttribute,nn=this.body.geometry.attributes.normal as THREE.BufferAttribute,l=Math.hypot(lx,lz)||1,nx=-lx/l,nz=-lz/l,r=0.75+f*0.6,a=Math.min(0.34,f*0.42);
    for(let i=0;i<p.count;i++){const x=p.getX(i),y=p.getY(i),z=p.getZ(i),d=Math.hypot(x-lx,(y-hy)*0.8,z-lz);if(d<r){const k=(1-d/r)*a,n=Math.sin(x*21.3+y*13.7+z*17.1)*0.5+0.75;if(Math.abs(x)+Math.abs(z)<0.5)continue;p.setXYZ(i,x+nx*k*n,y-k*0.22*n,z+nz*k*n);const j=k*2.6;let a1=nn.getX(i)+Math.sin(y*19+z*23)*j,b1=nn.getY(i)+Math.sin(x*17+z*29)*j,c1=nn.getZ(i)+Math.sin(x*27+y*21)*j;const L=Math.hypot(a1,b1,c1)||1;nn.setXYZ(i,a1/L,b1/L,c1/L);}}
    p.needsUpdate=true;nn.needsUpdate=true;}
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
    const pl=!!this.driver?.isPlayer;if(!this.dead)this.body.material=pl?paintMatP:paintMat;
    if(this.lamps.length){const b=(performance.now()*0.006|0)%2;this.lamps[0].material=this.siren?(b?M.red:M.dark):M.dark;this.lamps[1].material=this.siren?(b?M.dark:M.blue):M.dark;}}
  pushWheels(){const d=this.d;if(!d.wr||wheels.count>395)return;const bk=d.kind==='bike',n=bk?2:4;for(let i=0;i<n;i++){const fr=i<(bk?1:2),s=i%2?-1:1;te.set(this.spin,fr?-0+this.steer*0.45:0,0,'YXZ');tq.setFromEuler(te);const w=d.wr*(bk?0.42:0.62);tp.set(bk?0:s*(d.W/2-w*0.2),d.wr-(this.dead?0.08:0),(fr?1:-1)*d.wb/2*(bk?1.12:1));ts.set(w,d.wr,d.wr);tm.compose(tp,tq,ts);wm.multiplyMatrices(this.g.matrixWorld,tm);wheels.setMatrixAt(wheels.count++,wm);}wheels.instanceMatrix.needsUpdate=true;}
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
