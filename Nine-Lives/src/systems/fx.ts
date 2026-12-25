import * as THREE from 'three';
import { scene, dynLights } from '../world/env';
import { noReflect } from '../world/geo';
import { terrain, base } from '../world/terrain';
import { U } from '../world/materials';
import { bus, clamp01, R, lerp } from '../core/util';
const N=1600;const P={x:new Float32Array(N),y:new Float32Array(N),z:new Float32Array(N),vx:new Float32Array(N),vy:new Float32Array(N),vz:new Float32Array(N),l:new Float32Array(N),m:new Float32Array(N),s0:new Float32Array(N),s1:new Float32Array(N),g:new Float32Array(N),d:new Float32Array(N),a:new Float32Array(N)};
const g=new THREE.InstancedBufferGeometry();g.setAttribute('position',new THREE.BufferAttribute(new Float32Array([-1,-1,0,1,-1,0,1,1,0,-1,-1,0,1,1,0,-1,1,0]),3));
const aP=new THREE.InstancedBufferAttribute(new Float32Array(N*4),4),aC=new THREE.InstancedBufferAttribute(new Float32Array(N*4),4),aT=new THREE.InstancedBufferAttribute(new Float32Array(N*3),3);g.setAttribute('aP',aP);g.setAttribute('aC',aC);g.setAttribute('aT',aT);g.instanceCount=N;
const mat=new THREE.ShaderMaterial({transparent:true,depthWrite:false,blending:THREE.CustomBlending,blendSrc:THREE.OneFactor,blendDst:THREE.OneMinusSrcAlphaFactor,uniforms:{uSky:U.uSkyHor,uNight:U.uNight},
 vertexShader:'attribute vec4 aP,aC;attribute vec3 aT;varying vec4 vC;varying vec2 vU;varying vec3 vT;void main(){vU=position.xy;vC=aC;vT=aT;float c=cos(aT.y),s=sin(aT.y);vec2 q=mat2(c,s,-s,c)*position.xy*aP.w;vec4 m=viewMatrix*vec4(aP.xyz,1.);m.xy+=q;gl_Position=aC.a<=.001?vec4(2.,2.,2.,1.):projectionMatrix*m;}',
 fragmentShader:'varying vec4 vC;varying vec2 vU;varying vec3 vT;uniform vec3 uSky;uniform float uNight;void main(){float r=length(vU),a;int k=int(vT.x+.5);if(k==0){a=smoothstep(1.,.1,r);}else if(k==1){float t=atan(vU.x,vU.y);float p=.62+.38*cos(t*5.);a=smoothstep(p,p-.12,r*1.25);}else if(k==2){a=smoothstep(1.,.0,r)*smoothstep(.3,.0,abs(vU.x));}else if(k==3){vec2 q=vU*1.25;q.y+=.25;float h=q.x*q.x+pow(q.y-sqrt(abs(q.x))*.7,2.);a=smoothstep(.62,.52,h);}else if(k==4){float n=sin(vU.x*5.+vT.y*3.)*sin(vU.y*5.-vT.y*2.)*.16;a=smoothstep(1.,.45,r+n);}else{a=smoothstep(.12,.0,abs(r-.86));}a*=vC.a;vec3 c=vC.rgb;if(vT.z<.5&&k!=1&&k!=3)c*=mix(vec3(1.),uSky*.55+.06,clamp(uNight*1.1,0.,.9));gl_FragColor=vec4(c*a,a*(1.-vT.z));}'});
const mesh=new THREE.Mesh(g,mat);mesh.frustumCulled=false;mesh.renderOrder=8;let head=0;
export interface PO{vx?:number,vy?:number,vz?:number,l?:number,s0?:number,s1?:number,g?:number,d?:number,c?:number,a?:number,k?:number,add?:number}
const tc=new THREE.Color();
export function emit(x:number,y:number,z:number,o:PO){const i=head;head=(head+1)%N;P.x[i]=x;P.y[i]=y;P.z[i]=z;P.vx[i]=o.vx||0;P.vy[i]=o.vy||0;P.vz[i]=o.vz||0;P.l[i]=P.m[i]=o.l||0.6;P.s0[i]=o.s0??0.1;P.s1[i]=o.s1??0.3;P.g[i]=o.g||0;P.d[i]=o.d||0;P.a[i]=o.a??1;tc.set(o.c??0xffffff);const e=o.add?3:1;aC.setXYZW(i,tc.r*e,tc.g*e,tc.b*e,P.a[i]);aT.setXYZ(i,o.k||0,Math.random()*6.28,o.add||0);}
const r=()=>Math.random()*2-1;
export const fx={
 dust(x:number,y:number,z:number,n=6,s=1,c=0xd8c8b0){for(let i=0;i<n;i++)emit(x+r()*0.2*s,y+0.06,z+r()*0.2*s,{vx:r()*1.6*s,vy:Math.random()*0.8*s,vz:r()*1.6*s,l:0.5+Math.random()*0.4,s0:0.06*s,s1:0.34*s,c,a:0.4,d:3,k:4});},
 smoke(x:number,y:number,z:number,c=0x555555,s=1,a=0.4){emit(x+r()*0.15*s,y,z+r()*0.15*s,{vx:r()*0.4,vy:1.1+Math.random(),vz:r()*0.4,l:1.3+Math.random(),s0:0.2*s,s1:1.1*s,c,a,k:4,d:0.6});},
 fire(x:number,y:number,z:number,s=1){emit(x+r()*0.3*s,y,z+r()*0.3*s,{vy:1.6+Math.random()*1.6,vx:r()*0.4,vz:r()*0.4,l:0.4+Math.random()*0.3,s0:0.34*s,s1:0.05,c:Math.random()<0.5?0xff8a2a:0xffc23a,add:1,a:0.8,k:4});},
 sparks(x:number,y:number,z:number,n=8,c=0xffc860){for(let i=0;i<n;i++)emit(x,y,z,{vx:r()*5,vy:Math.random()*4.5,vz:r()*5,l:0.25+Math.random()*0.35,s0:0.05,s1:0.01,c,add:1,g:-12});},
 stars(x:number,y:number,z:number,n=6){for(let i=0;i<n;i++){const a=i/n*6.28;emit(x,y,z,{vx:Math.cos(a)*2.4,vy:1.6+Math.random(),vz:Math.sin(a)*2.4,l:0.7,s0:0.14,s1:0.05,c:0xffd23a,k:1,g:-4});}},
 hearts(x:number,y:number,z:number,n=4){for(let i=0;i<n;i++)emit(x+r()*0.25,y,z+r()*0.25,{vy:0.9+Math.random()*0.5,vx:r()*0.3,l:1.1,s0:0.1,s1:0.15,c:0xff5c9e,k:3});},
 fur(x:number,y:number,z:number,c=0xf0c090,n=7){for(let i=0;i<n;i++)emit(x,y,z,{vx:r()*2.2,vy:Math.random()*2,vz:r()*2.2,l:0.8,s0:0.05,s1:0.09,c,a:0.8,d:3,g:-1.5,k:4});},
 splash(x:number,y:number,z:number,n=14,s=1){for(let i=0;i<n;i++)emit(x+r()*0.3*s,y,z+r()*0.3*s,{vx:r()*2*s,vy:2+Math.random()*3*s,vz:r()*2*s,l:0.6,s0:0.1*s,s1:0.22*s,c:0xe6fbff,a:0.65,g:-11,k:4});},
 ring(x:number,y:number,z:number,s:number,c=0xffffff,l=0.4){emit(x,y,z,{l,s0:0.2,s1:s,c,add:1,k:5,a:0.8});},
 boom(x:number,y:number,z:number,s=1){for(let i=0;i<26;i++)emit(x+r()*0.6*s,y+Math.random()*0.6,z+r()*0.6*s,{vx:r()*5*s,vy:Math.random()*5*s,vz:r()*5*s,l:0.4+Math.random()*0.45,s0:0.7*s,s1:0.1,c:i%2?0xff8a2a:0xffd05a,add:1,d:2.5,k:4});for(let i=0;i<22;i++)emit(x+r()*s,y+Math.random(),z+r()*s,{vx:r()*3*s,vy:1.5+Math.random()*3,vz:r()*3*s,l:1.6+Math.random()*1.3,s0:0.6*s,s1:2.4*s,c:0x3a3634,a:0.6,d:1.3,k:4});this.sparks(x,y,z,20);this.ring(x,y+0.4,z,6*s,0xffc27a,0.35);dynLights.push({x,y:y+1.5,z,c:0xffa04a,i:260*s,r:26,t:0.22});},
 muzzle(x:number,y:number,z:number,c=0xffd9a0){emit(x,y,z,{l:0.08,s0:0.28,s1:0.1,c,add:1,k:1});dynLights.push({x,y,z,c,i:26,r:8,t:0.06});},
 trail(x:number,y:number,z:number,c:number,s=0.12,a=0.5){emit(x,y,z,{l:0.45,s0:s,s1:s*0.2,c,a,add:1});},
 emitStar(x:number,y:number,z:number){const a=Math.random()*6.28;emit(x+Math.cos(a)*0.3,y,z+Math.sin(a)*0.3,{vx:-Math.sin(a)*1.2,vz:Math.cos(a)*1.2,vy:0.25,l:0.6,s0:0.09,s1:0.04,c:0xffd23a,k:1});},
 money(x:number,y:number,z:number,n=5){for(let i=0;i<n;i++)emit(x,y,z,{vx:r()*1.6,vy:2+Math.random()*1.5,vz:r()*1.6,l:0.8,s0:0.08,s1:0.06,c:0x7fe08a,g:-7});},
};
/* Skid marks: ring buffer of ground quads */
const SK=900,sp=new Float32Array(SK*18),sa=new Float32Array(SK*6);const sg=new THREE.BufferGeometry();const spa=new THREE.BufferAttribute(sp,3),saa=new THREE.BufferAttribute(sa,1);sg.setAttribute('position',spa);sg.setAttribute('aA',saa);
const sm=new THREE.Mesh(sg,new THREE.ShaderMaterial({transparent:true,depthWrite:false,polygonOffset:true,polygonOffsetFactor:0,polygonOffsetUnits:-5,vertexShader:'attribute float aA;varying float v;void main(){v=aA;gl_Position=projectionMatrix*viewMatrix*vec4(position,1.);}',fragmentShader:'varying float v;void main(){gl_FragColor=vec4(.03,.03,.035,v);}'}));sm.frustumCulled=false;let sh=0;
export function skid(x0:number,z0:number,x1:number,z1:number,w:number,a:number,y:number){const dx=x1-x0,dz=z1-z0,l=Math.hypot(dx,dz);if(l<0.05||l>3)return;const nx=-dz/l*w,nz=dx/l*w,i=sh*18;sh=(sh+1)%SK;y+=0.025;sp.set([x0+nx,y,z0+nz,x0-nx,y,z0-nz,x1-nx,y,z1-nz,x0+nx,y,z0+nz,x1-nx,y,z1-nz,x1+nx,y,z1+nz],i);sa.fill(a,i/3,i/3+6);spa.addUpdateRange(i,18);saa.addUpdateRange(i/3,6);spa.needsUpdate=saa.needsUpdate=true;}
/* Mission markers */
const mkMat=(c:number)=>new THREE.ShaderMaterial({transparent:true,depthWrite:false,side:THREE.DoubleSide,blending:THREE.AdditiveBlending,uniforms:{c:{value:new THREE.Color(c)},uTime:U.uTime},vertexShader:'varying float h;varying float a;void main(){h=uv.y;a=uv.x;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',fragmentShader:'varying float h;varying float a;uniform vec3 c;uniform float uTime;void main(){float s=.75+.25*sin(a*40.+uTime*3.);gl_FragColor=vec4(c*2.,1.)*pow(1.-h,2.2)*.75*s;}'});
const mkG=new THREE.CylinderGeometry(1,1,1,28,1,true);mkG.translate(0,0.5,0);const arG=new THREE.ConeGeometry(0.22,0.42,4);arG.rotateX(Math.PI);
export class Marker{g=new THREE.Group();a:THREE.Mesh;r:number;constructor(public x:number,public y:number,public z:number,r=1.6,c=0xffc145,h=2.2){this.r=r;const m=new THREE.Mesh(mkG,mkMat(c));m.scale.set(r,h,r);m.renderOrder=5;this.a=new THREE.Mesh(arG,new THREE.MeshBasicMaterial({color:new THREE.Color(c).multiplyScalar(1.6)}));this.g.add(m,this.a);this.g.position.set(x,y,z);scene.add(this.g);noReflect.push(this.g);marks.push(this);}
 move(x:number,y:number,z:number){this.x=x;this.y=y;this.z=z;this.g.position.set(x,y,z);}
 dispose(){this.g.removeFromParent();const i=marks.indexOf(this);if(i>=0)marks.splice(i,1);const j=noReflect.indexOf(this.g);if(j>=0)noReflect.splice(j,1);}}
const marks:Marker[]=[];
export function initFx(){scene.add(mesh,sm);noReflect.push(sm);}
export function updateFx(dt:number){
  for(let i=0;i<N;i++){if(P.l[i]<=0)continue;P.l[i]-=dt;if(P.l[i]<=0){aC.setW(i,0);continue;}const k=1-P.l[i]/P.m[i],dr=Math.exp(-P.d[i]*dt);P.vx[i]*=dr;P.vz[i]*=dr;P.vy[i]=P.vy[i]*dr+P.g[i]*dt;P.x[i]+=P.vx[i]*dt;P.y[i]+=P.vy[i]*dt;P.z[i]+=P.vz[i]*dt;aP.setXYZW(i,P.x[i],P.y[i],P.z[i],lerp(P.s0[i],P.s1[i],Math.sqrt(k)));aC.setW(i,P.a[i]*(1-k*k));}
  aP.needsUpdate=aC.needsUpdate=aT.needsUpdate=true;const t=U.uTime.value;for(const m of marks){m.a.position.y=2.3+Math.sin(t*3)*0.16;m.a.rotation.y=t*2;}
}
bus.on('explode',(e:any)=>fx.boom(e.x,e.y,e.z,(e.r||6)/6));
