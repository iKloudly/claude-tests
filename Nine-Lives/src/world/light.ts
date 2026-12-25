/** Shared lighting for every lit material: two shadow cascades with hardware filtering, baked sky visibility, height fog and a cheap point-light loop. */
import * as THREE from 'three';
import { chunks } from './city';
import { base, surface, S as SF } from './terrain';
/** Uniforms used inside the patched Three.js chunks. */
export const G={ gShS:{value:null as THREE.Texture}, gShD:{value:null as THREE.Texture}, gMatS:{value:new THREE.Matrix4()}, gMatD:{value:new THREE.Matrix4()}, gSh:{value:new THREE.Vector4(0,0,1/2048,1/1024)}, gVisT:{value:null as THREE.Texture}, gSunDir:{value:new THREE.Vector3(0,1,0)}, gSunFog:{value:new THREE.Color(0,0,0)}, gNL:{value:0}, gJit:{value:0}, gAmb:{value:1} };
const C=THREE.ShaderChunk as any;
C.fog_pars_vertex='#ifdef USE_FOG\nvarying vec3 vFogP;\n#endif';
C.fog_vertex='#ifdef USE_FOG\nvFogP=mvPosition.xyz;\n#endif';
C.fog_pars_fragment='#ifdef USE_FOG\nuniform vec3 fogColor;uniform float fogDensity;varying vec3 vFogP;uniform vec3 gFSun,gFCol;\n#endif';
export const FOG_GLSL=`vec4 fogAt(vec3 fw,float den,vec3 col,vec3 sd,vec3 sc){float fd=length(fw);fw/=max(fd,.001);float k=.018;float t=k*fw.y*fd,tq=abs(t)<.06?.06:t;float od=den*fd*exp(-max(cameraPosition.y,0.)*k)*(abs(t)>.06?(1.-exp(-tq))/tq:1.-t*.5+t*t*.1667);float s=max(dot(fw,sd),0.);return vec4(col+sc*(s*s*s*s*.35+pow(s,24.)*.5),1.-exp(-min(od,30.)));}`;
C.fog_pars_fragment+='\n#ifdef USE_FOG\n'+FOG_GLSL+'\n#endif';
C.fog_fragment='#ifdef USE_FOG\n{vec4 fg=fogAt((vec4(vFogP,0.)*viewMatrix).xyz,fogDensity,fogColor,gFSun,gFCol);gl_FragColor.rgb=mix(gl_FragColor.rgb,fg.rgb,fg.a);}\n#endif';
(G as any).gFSun=G.gSunDir;(G as any).gFCol=G.gSunFog;
C.opaque_fragment+='\n#ifdef G_CLS\ngl_FragColor.a=G_CLS;\n#endif\n';
C.lights_pars_begin+=`
#ifdef STANDARD
uniform highp sampler2DShadow gShS,gShD;uniform mat4 gMatS,gMatD;uniform vec4 gSh;uniform sampler2D gVisT;uniform float gJit,gAmb;uniform int gNL;
float gSunVis=1.;
float gShadow(vec3 wp,vec3 wn,float ndl){
  float s=1.;if(ndl<=0.)return 1.;
  float a=6.2832*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715)))+gJit);vec2 r=vec2(cos(a),sin(a));
  if(gSh.x>.5){vec3 p=(gMatS*vec4(wp+wn*(.1+.22*(1.-ndl)),1.)).xyz;vec2 e=abs(p.xy-.5);float ed=max(e.x,e.y);
    if(ed<.5&&p.z<1.){vec2 o=r*gSh.z*1.15,q=vec2(-o.y,o.x);float v=texture(gShS,vec3(p.xy+o,p.z))+texture(gShS,vec3(p.xy-o,p.z))+texture(gShS,vec3(p.xy+q*1.6,p.z))+texture(gShS,vec3(p.xy-q*1.6,p.z));s=mix(v*.25,1.,smoothstep(.42,.5,ed));}}
  if(gSh.y>.5&&s>.01){vec3 p=(gMatD*vec4(wp+wn*.025,1.)).xyz;vec2 e=abs(p.xy-.5);float ed=max(e.x,e.y);
    if(ed<.5&&p.z<1.){vec2 o=r*gSh.w*1.3,q=vec2(-o.y,o.x);float v=texture(gShD,vec3(p.xy+o,p.z))+texture(gShD,vec3(p.xy-o,p.z))+texture(gShD,vec3(p.xy+q*1.7,p.z))+texture(gShD,vec3(p.xy-q*1.7,p.z));s*=mix(v*.25,1.,smoothstep(.4,.5,ed));}}
  return s;}
float gVis(vec3 wp,vec3 wn){vec4 v=texture2D(gVisT,(wp.xz+wn.xz*1.7)/1536.+.5);float h=max(0.,wp.y-v.a*48.);float q=h<7.?mix(v.r,v.g,h/7.):mix(v.g,v.b,min(1.,(h-7.)/23.));q=mix(q,1.,smoothstep(30.,70.,h));return mix(.3,1.,q);}
#endif
`;
let lf=C.lights_fragment_begin as string;
{const a=lf.indexOf('#pragma unroll_loop_start'),b=lf.indexOf('#pragma unroll_loop_end')+'#pragma unroll_loop_end'.length;
 lf=lf.slice(0,a)+`for(int i=0;i<NUM_POINT_LIGHTS;i++){if(i>=gNL)break;pointLight=pointLights[i];vec3 gd=pointLight.position-geometryPosition;if(dot(gd,gd)>pointLight.distance*pointLight.distance)continue;getPointLightInfo(pointLight,geometryPosition,directLight);RE_Direct(directLight,geometryPosition,geometryNormal,geometryViewDir,geometryClearcoatNormal,material,reflectedLight);}`+lf.slice(b);
 lf=lf.replace('IncidentLight directLight;','IncidentLight directLight;\nvec3 gWP=cameraPosition+(vec4(-vViewPosition,0.)*viewMatrix).xyz;vec3 gWN=normalize((vec4(nonPerturbedNormal,0.)*viewMatrix).xyz);');
 lf=lf.replace(/getDirectionalLightInfo\( directionalLight, directLight \);/,m=>m+'\ngSunVis=gShadow(gWP,gWN,dot(nonPerturbedNormal,directLight.direction));directLight.color*=gSunVis;');
 C.lights_fragment_begin=lf;}
C.aomap_fragment=`#ifdef STANDARD
{float ao=gVis(gWP,gWN);
#ifdef G_AO
ao*=gAO;
#endif
reflectedLight.indirectDiffuse*=ao*gAmb;reflectedLight.indirectSpecular*=mix(.12,1.,ao*ao);}
#endif`;
export const linkG=(s:any)=>{for(const k in G)s.uniforms[k]=(G as any)[k];};
// Materials without their own patch still get shadows, visibility and fog.
(THREE.MeshStandardMaterial.prototype as any).onBeforeCompile=function(s:any){linkG(s);};
(THREE.MeshBasicMaterial.prototype as any).onBeforeCompile=function(s:any){linkG(s);};

/* ---------- shadow cascades ---------- */
export const DYN=2;
/** Mark a mesh as a moving shadow caster. */
export const caster=(m:THREE.Object3D)=>{m.castShadow=true;m.layers.enable(DYN);};
export const solidDepth=new THREE.MeshBasicMaterial({colorWrite:false,side:THREE.DoubleSide,fog:false});
const depthMat=new THREE.MeshBasicMaterial({colorWrite:false,side:THREE.DoubleSide,fog:false});
export const casters=new THREE.Scene();casters.matrixWorldAutoUpdate=false;casters.matrixAutoUpdate=false;
const mkRT=(n:number)=>{const d=new THREE.DepthTexture(n,n,THREE.UnsignedIntType);d.compareFunction=THREE.LessEqualCompare;d.minFilter=d.magFilter=THREE.LinearFilter;return new THREE.WebGLRenderTarget(n,n,{depthTexture:d,format:THREE.RedFormat,type:THREE.UnsignedByteType});};
let rtS:THREE.WebGLRenderTarget,rtD:THREE.WebGLRenderTarget;const cS=new THREE.OrthographicCamera(),cD=new THREE.OrthographicCamera();cD.layers.set(DYN);
let quality=-1;export const shadowInfo={radius:150,dyn:20,age:99,cx:1e9,cz:1e9,renders:0,L:new THREE.Vector3()};
/** 0: static only, small. 1-3: static and moving casters. */
export function setShadows(q:number){if(q===quality)return;quality=q;rtS?.dispose();rtS?.depthTexture.dispose();rtD?.dispose();rtD?.depthTexture.dispose();const s=[1024,2048,2048,4096][q],d=[512,768,1024,2048][q];rtS=mkRT(s);rtD=mkRT(d);G.gShS.value=rtS.depthTexture;G.gShD.value=rtD.depthTexture;shadowInfo.radius=[110,140,140,190][q];shadowInfo.dyn=[13,17,20,26][q];G.gSh.value.set(1,1,1/s,1/d);shadowInfo.age=99;}
const right=new THREE.Vector3(),up=new THREE.Vector3(),Y=new THREE.Vector3(0,1,0),bias=new THREE.Matrix4().set(.5,0,0,.5,0,.5,0,.5,0,0,.5,.5,0,0,0,1),ctr=new THREE.Vector3();
function aim(c:THREE.OrthographicCamera,L:THREE.Vector3,p:THREE.Vector3,R:number,n:number,near:number,far:number,M:THREE.Matrix4){right.crossVectors(Y,L).normalize();up.crossVectors(L,right);const t=2*R/n,a=Math.round(p.dot(right)/t)*t,b=Math.round(p.dot(up)/t)*t;ctr.copy(right).multiplyScalar(a).addScaledVector(up,b).addScaledVector(L,p.dot(L));
  if(c.right!==R||c.far!==far){c.left=c.bottom=-R;c.right=c.top=R;c.near=near;c.far=far;c.updateProjectionMatrix();}c.position.copy(ctr).addScaledVector(L,far*.5);c.up.copy(Math.abs(L.y)>.999?right:Y);c.lookAt(ctr);c.updateMatrixWorld();M.multiplyMatrices(bias,c.projectionMatrix).multiply(c.matrixWorldInverse);}
export let onStaticShadow:(x:number,z:number,r:number)=>void=()=>{};export const setStaticFill=(f:typeof onStaticShadow)=>{onStaticShadow=f;};
export function renderShadows(r:THREE.WebGLRenderer,scene:THREE.Scene,L:THREE.Vector3,focus:THREE.Vector3,player:THREE.Vector3,dt:number){
  const I=shadowInfo;I.age+=dt;const moved=Math.hypot(focus.x-I.cx,focus.z-I.cz);
  if(I.age>2.2||moved>I.radius*.2||I.L.dot(L)<.99985&&I.age>.5){I.age=0;I.cx=focus.x;I.cz=focus.z;I.L.copy(L);I.renders++;onStaticShadow(focus.x,focus.z,I.radius);aim(cS,L,focus,I.radius,rtS.width,1,700,G.gMatS.value);r.setRenderTarget(rtS);r.clear();r.render(casters,cS);}
  aim(cD,L,player,I.dyn,rtD.width,1,160,G.gMatD.value);const o=scene.overrideMaterial,bg=scene.background;scene.overrideMaterial=depthMat;scene.background=null;r.setRenderTarget(rtD);r.clear();r.render(scene,cD);scene.overrideMaterial=o;scene.background=bg;r.setRenderTarget(null);}

/* ---------- sky visibility and ground map ---------- */
const HN=1024,SPAN=1536;
export const ground={tex:null as THREE.DataTexture};
export function bakeVisibility(r:THREE.WebGLRenderer){
  const top=new Float32Array(HN*HN),gr=new Float32Array(HN*HN*2),gh=new Float32Array(257*257);
  // terrain is smooth, so sample it coarsely and interpolate
  for(let j=0;j<=256;j++)for(let i=0;i<=256;i++)gh[j*257+i]=base(i*6-768,j*6-768);
  for(let j=0;j<HN;j++)for(let i=0;i<HN;i++){const x=(i+.5)*1.5-768,z=(j+.5)*1.5-768,u=(x+768)/6,v=(z+768)/6,a=u|0,b=v|0,s=u-a,t=v-b,k=b*257+a;const h=(gh[k]*(1-s)+gh[k+1]*s)*(1-t)+(gh[k+257]*(1-s)+gh[k+258]*s)*t;const n=j*HN+i;top[n]=h;gr[n*2]=h;gr[n*2+1]=Math.abs(x)<749&&Math.abs(z)<749&&surface(x,z)===SF.GRASS?1:0;}
  for(const ch of chunks)for(const s of ch.solids){const w=s.x1-s.x0,l=s.z1-s.z0;if(w<1.2||l<1.2||s.y1-s.y0<.4)continue;const i0=Math.max(0,Math.round((s.x0+768)/1.5)),i1=Math.min(HN,Math.round((s.x1+768)/1.5)),j0=Math.max(0,Math.round((s.z0+768)/1.5)),j1=Math.min(HN,Math.round((s.z1+768)/1.5));for(let j=j0;j<j1;j++)for(let i=i0;i<i1;i++){const n=j*HN+i;if(s.y1>top[n])top[n]=s.y1;if(s.y0<gr[n*2]+3)gr[n*2+1]=0;}}
  const hf=THREE.DataUtils.toHalfFloat,ha=new Uint16Array(HN*HN*2);for(let n=0;n<HN*HN;n++){ha[n*2]=hf(top[n]);ha[n*2+1]=hf(gr[n*2]);}
  const T=(d:any)=>{const t=new THREE.DataTexture(d,HN,HN,THREE.RGFormat,THREE.HalfFloatType);t.minFilter=t.magFilter=THREE.LinearFilter;t.needsUpdate=true;return t;};
  const ht=T(ha),hg=new Uint16Array(HN*HN*2);for(let n=0;n<HN*HN*2;n++)hg[n]=hf(gr[n]);ground.tex=T(hg);
  const rt=new THREE.WebGLRenderTarget(HN,HN,{depthBuffer:false,minFilter:THREE.LinearFilter,magFilter:THREE.LinearFilter});
  const m=new THREE.ShaderMaterial({uniforms:{t:{value:ht}},depthTest:false,vertexShader:'varying vec2 vUv;void main(){vUv=uv;gl_Position=vec4(position.xy,0.,1.);}',
    fragmentShader:`varying vec2 vUv;uniform sampler2D t;void main(){float g=texture2D(t,vUv).g;vec3 H=g+vec3(.4,7.,30.);vec3 v=vec3(0.);for(int a=0;a<12;a++){float an=(float(a)+.5)*.5236;vec2 d=vec2(cos(an),sin(an));vec3 mx=vec3(0.);float s=1.8;for(int i=0;i<8;i++){float h=texture2D(t,vUv+d*s/1536.).r;mx=max(mx,(h-H)/s);s*=1.62;}v+=1.-mx/sqrt(1.+mx*mx);}gl_FragColor=vec4(v/12.,clamp(g/48.,0.,1.));}`});
  const sc=new THREE.Scene(),q=new THREE.Mesh(new THREE.PlaneGeometry(2,2),m);q.frustumCulled=false;sc.add(q);r.setRenderTarget(rt);r.render(sc,new THREE.Camera());r.setRenderTarget(null);ht.dispose();m.dispose();G.gVisT.value=rt.texture;}
