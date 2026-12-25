/** Real grass blades around the camera. The vertex shader wraps a fixed set of clumps and reads height and coverage from the ground map, so it costs no CPU. */
import * as THREE from 'three';
import { link, U } from './materials';
import { ground } from './light';
import { noReflect } from './geo';
const u={uG:{value:null as THREE.Texture},uC:{value:new THREE.Vector3()},uSpan:{value:44},uPl:{value:new THREE.Vector3()}};
let mesh:THREE.Mesh;
export const grassMat=new THREE.MeshStandardMaterial({roughness:.8,side:THREE.DoubleSide,envMapIntensity:.4});
grassMat.onBeforeCompile=s=>{link(s);Object.assign(s.uniforms,u);
  s.vertexShader='attribute vec4 aR;varying vec3 vCol;uniform sampler2D uG;uniform vec3 uC,uPl;uniform float uSpan,uTime,uWind;\n'+s.vertexShader.replace('#include <begin_vertex>',`
   vec2 g=mod(aR.xy*uSpan-uC.xz,uSpan)-.5*uSpan+uC.xz;vec2 gm=texture2D(uG,g/1536.+.5).xy;float d=length(g-uC.xz)/uSpan*2.;float keep=smoothstep(.93,.99,gm.y)*smoothstep(1.,.72,d);
   float a=aR.z*6.2832;vec3 b=position;float h=b.y*(.6+.75*aR.w)*keep;vec2 r=vec2(b.x*cos(a)-b.z*sin(a),b.x*sin(a)+b.z*cos(a))*(.55+.45*keep);
   float w=(sin(uTime*1.8+g.x*.45+g.y*.3)+.5*sin(uTime*4.1+g.x*1.7))*(.05+.16*uWind)*h*h*6.;vec2 pd=g-uPl.xz;float pl=length(pd);vec2 ps=pd/max(pl,.01)*smoothstep(.55,.1,pl)*.28*step(abs(uPl.y-gm.x),1.2)*b.y*5.;
   vec3 transformed=vec3(g.x+r.x+w+ps.x,gm.x+.15+h*(1.-.5*length(ps)*3.)-(1.-keep)*.6,g.y+r.y+w*.6+ps.y);
   vCol=mix(vec3(.05,.105,.022),mix(vec3(.17,.32,.075),vec3(.33,.36,.12),aR.w*.55),smoothstep(.0,.2,b.y));`).replace('#include <beginnormal_vertex>','vec3 objectNormal=normalize(vec3(normal.x*.35,1.,normal.z*.35));');
  s.fragmentShader='varying vec3 vCol;\n'+s.fragmentShader.replace('#include <color_fragment>','diffuseColor.rgb=vCol;').replace('#include <normal_fragment_begin>','#include <normal_fragment_begin>\nnormal=normalize(vNormal);nonPerturbedNormal=normal;');};
export function setGrass(n:number,scene:THREE.Scene){if(mesh){scene.remove(mesh);noReflect.splice(noReflect.indexOf(mesh),1);mesh.geometry.dispose();mesh=null;}if(!n)return;
  const P:number[]=[],N:number[]=[];for(let k=0;k<6;k++){const a=k*1.05+.3,o=.02+.05*k,x=Math.cos(a*2.3)*o,z=Math.sin(a*2.3)*o,h=.13+.035*((k*7)%4),w=.0105,cx=Math.cos(a)*w,cz=Math.sin(a)*w,lx=-Math.sin(a)*.05,lz=Math.cos(a)*.05;const v=[[x-cx,0,z-cz],[x+cx,0,z+cz],[x+cx*.7+lx*.35,h*.6,z+cz*.7+lz*.35],[x-cx*.7+lx*.35,h*.6,z-cz*.7+lz*.35],[x+lx,h,z+lz]];for(const i of [0,1,2,0,2,3,3,2,4]){P.push(...v[i]);N.push(-Math.sin(a),.3,Math.cos(a));}}
  const g=new THREE.InstancedBufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(P,3));g.setAttribute('normal',new THREE.Float32BufferAttribute(N,3));const r=new Float32Array(n*4);for(let i=0;i<n*4;i++)r[i]=Math.random();g.setAttribute('aR',new THREE.InstancedBufferAttribute(r,4));g.instanceCount=n;
  mesh=new THREE.Mesh(g,grassMat);mesh.frustumCulled=false;mesh.matrixAutoUpdate=false;scene.add(mesh);noReflect.push(mesh);u.uSpan.value=n>8000?52:n>4000?40:30;u.uG.value=ground.tex;}
export function updateGrass(c:THREE.Vector3,fx:number,fz:number,p:{x:number,y:number,z:number},show:boolean){if(!mesh)return;mesh.visible=show;const k=u.uSpan.value*.36;u.uC.value.set(c.x+fx*k,0,c.z+fz*k);u.uPl.value.set(p.x,p.y,p.z);}
void U;
