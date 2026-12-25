/** Frame pipeline: scene at a dynamic resolution, half-res ambient occlusion, temporal anti-aliasing and upscaling, dual-filter bloom, film grade.
 *  Every target is allocated once at full size; the dynamic resolution only moves a viewport, so changing it costs nothing. */
import * as THREE from 'three';
import { scene, camera } from './env';
import { G } from './light';
const VS='varying vec2 vUv;void main(){vUv=uv;gl_Position=vec4(position.xy,0.,1.);}';
const tri=new THREE.BufferGeometry();tri.setAttribute('position',new THREE.Float32BufferAttribute([-1,-1,0,3,-1,0,-1,3,0],3));tri.setAttribute('uv',new THREE.Float32BufferAttribute([0,0,2,0,0,2],2));
const fsq=new THREE.Mesh(tri,undefined as any);fsq.frustumCulled=false;const fs=new THREE.Scene();fs.matrixWorldAutoUpdate=false;fs.add(fsq);const fc=new THREE.Camera();
const mat=(u:Record<string,any>,f:string,o:any={})=>new THREE.ShaderMaterial({uniforms:Object.fromEntries(Object.entries(u).map(([k,v])=>[k,{value:v}])),vertexShader:VS,fragmentShader:f,depthTest:false,depthWrite:false,toneMapped:false,...o});
const V2=()=>new THREE.Vector2(),M4=()=>new THREE.Matrix4();
const LUM='float lum(vec3 c){return dot(c,vec3(.2126,.7152,.0722));}';
const aoM=mat({tD:null,uS:V2(),uP:V2(),uK:new THREE.Vector4(),uJ:0,uR:0.55},`varying vec2 vUv;uniform sampler2D tD;uniform vec2 uS,uP;uniform vec4 uK;uniform float uJ,uR;
 // uK: near, far, tan(fov/2)*aspect, tan(fov/2)
 float lz(vec2 u){float d=texture2D(tD,u*uS).x;return uK.x*uK.y/(uK.y-d*(uK.y-uK.x));}
 vec3 vp(vec2 u,float z){return vec3((u*2.-1.)*uK.zw*z,-z);}
 void main(){float z=lz(vUv);if(z>90.){gl_FragColor=vec4(1.);return;}vec3 p=vp(vUv,z);vec2 e=uP*1.5;
  vec3 r=vp(vUv+vec2(e.x,0.),lz(vUv+vec2(e.x,0.)))-p,l=p-vp(vUv-vec2(e.x,0.),lz(vUv-vec2(e.x,0.))),t=vp(vUv+vec2(0.,e.y),lz(vUv+vec2(0.,e.y)))-p,b=p-vp(vUv-vec2(0.,e.y),lz(vUv-vec2(0.,e.y)));
  vec3 n=normalize(cross(abs(r.z)<abs(l.z)?r:l,abs(t.z)<abs(b.z)?t:b));
  float a=6.2832*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715)))+uJ),o=0.;float R=uR*(1.+z*.035),pr=min(.11,R/(z*uK.w*2.));
  for(int i=0;i<5;i++){float f=(float(i)+.5+fract(uJ*7.+a))/5.5;float q=a+float(i)*2.39996;vec2 u=vUv+vec2(cos(q)*uK.w/uK.z,sin(q))*pr*f;vec3 s=vp(u,lz(u))-p;float d=length(s);o+=max(0.,dot(n,s)/d-.12)*smoothstep(R*1.6,R*.35,d);}
  o=clamp(1.-o/5.*2.3,0.,1.);gl_FragColor=vec4(mix(o,1.,smoothstep(45.,90.,z)));}`);
const taaM=mat({tC:null,tD:null,tH:null,tA:null,uS:V2(),uP:V2(),uR:V2(),uO:V2(),uJ:V2(),uIVP:M4(),uPVP:M4(),uPD:new THREE.Vector3(),uReset:1,uAO:1,uSh:2.2},LUM+`varying vec2 vUv;uniform sampler2D tC,tD,tH,tA;uniform vec2 uS,uP,uR,uO,uJ;uniform mat4 uIVP,uPVP;uniform vec3 uPD;uniform float uReset,uAO,uSh;
 vec3 tm(vec3 c){return c/(1.+max(c.r,max(c.g,c.b)));}vec3 itm(vec3 c){return c/max(1.-max(c.r,max(c.g,c.b)),.002);}
 vec3 yc(vec3 c){return vec3(.25*c.r+.5*c.g+.25*c.b,.5*c.r-.5*c.b,-.25*c.r+.5*c.g-.25*c.b);}vec3 cy(vec3 c){return vec3(c.x+c.y-c.z,c.x+c.z,c.x-c.y-c.z);}
 vec3 hist(vec2 u){vec2 p=u/uO-.5,f=fract(p);p=floor(p)+.5;vec2 w0=f*(-.5+f*(1.-.5*f)),w1=1.+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2.-1.5*f)),w3=f*f*(-.5+.5*f);vec2 w12=w1+w2,t0=(p-1.)*uO,t3=(p+2.)*uO,t12=(p+w2/w12)*uO;
  vec4 r=vec4(texture2D(tH,vec2(t12.x,t0.y)).rgb,1.)*(w12.x*w0.y)+vec4(texture2D(tH,vec2(t0.x,t12.y)).rgb,1.)*(w0.x*w12.y)+vec4(texture2D(tH,t12).rgb,1.)*(w12.x*w12.y)+vec4(texture2D(tH,vec2(t3.x,t12.y)).rgb,1.)*(w3.x*w12.y)+vec4(texture2D(tH,vec2(t12.x,t3.y)).rgb,1.)*(w12.x*w3.y);return max(r.rgb/r.a,0.);}
 void main(){vec2 sp=vUv*uR+uJ,c0=floor(sp)+.5;vec3 m=vec3(0.),m2=vec3(0.),cur=vec3(0.),soft=vec3(0.),mn=vec3(9.),mx=vec3(-9.);float ws=0.,wm=0.,wq=0.,cls=1.,cd=2.;vec2 lim=uR-.5,cu=c0;
  for(int y=-1;y<2;y++)for(int x=-1;x<2;x++){vec2 q=clamp(c0+vec2(float(x),float(y)),vec2(.5),lim);vec4 s=texture2D(tC,q*uP);if(any(isnan(s))||any(isinf(s)))s=vec4(0.,0.,0.,1.);vec3 k=yc(tm(max(s.rgb,0.)));vec2 d=q-sp;float w=exp(-dot(d,d)*uSh);cur+=k*w;ws+=w;wm=max(wm,w);float w2=exp(-dot(d,d)*.95);soft+=k*w2;wq+=w2;m+=k;m2+=k*k;mn=min(mn,k);mx=max(mx,k);
   if(x==0||y==0){float z=texture2D(tD,q*uP).x;if(z<cd){cd=z;cu=q;}}if(x==0&&y==0)cls=s.a;}
  cur/=ws;soft/=wq;m/=9.;vec3 sd=sqrt(max(m2/9.-m*m,0.));
  float ao=1.;if(uAO>.5){vec2 h=uP*uR/uR;ao=texture2D(tA,vUv*uS).r;ao=.333*(ao+texture2D(tA,(sp+vec2(2.,1.))*uP).r+texture2D(tA,(sp+vec2(-1.5,-2.))*uP).r);float l=cur.x;ao=mix(ao,1.,smoothstep(.45,.85,l));}
  cur=mix(cur,soft,(cls<.4?1.:0.)*clamp((uSh-2.2)*.8,0.,1.));cur*=ao;soft*=ao;m*=ao;
  vec4 w=uIVP*vec4(vUv*2.-1.,cd*2.-1.,1.);vec3 wp=w.xyz/w.w;float mv=0.;if(cls<.6&&cls>.4)wp-=uPD;else if(cls<.4)mv=1.;vec4 pc=uPVP*vec4(wp,1.);vec2 pu=pc.xy/pc.w*.5+.5;
  float a=uReset;if(any(lessThan(pu,vec2(0.)))||any(greaterThan(pu,vec2(1.)))||pc.w<=0.)a=1.;
  vec3 h=yc(tm(hist(pu)));vec3 lo=max(m-sd*1.15,mn*ao),hi=min(m+sd*1.15,mx*ao);
  vec3 ct=.5*(lo+hi),ex=.5*(hi-lo)+1e-4,df=(h-ct)/ex;float dm=max(abs(df.x),max(abs(df.y),abs(df.z)));if(dm>1.){h=ct+(h-ct)/dm;cur=mix(cur,soft,clamp((dm-1.)*.5,0.,1.)*clamp((uSh-2.2)*.8,0.,1.));}
  float sp2=length((vUv-pu)*uR);float k=mix(.07,.16,clamp(sp2*.12,0.,1.));k*=mix(1.,wm*1.5,clamp((uSh-2.2)*.8,0.,1.));k=max(k,mv*.17);k=max(k,a);
  float wa=k/(1.+cur.x*2.),wb=(1.-k)/(1.+h.x*2.);vec3 o=(cur*wa+h*wb)/(wa+wb);if(any(isnan(o)))o=cur;gl_FragColor=vec4(itm(clamp(cy(o),0.,.998)),1.);}`);
const dnM=mat({t:null,p:V2(),k:1},LUM+`varying vec2 vUv;uniform sampler2D t;uniform vec2 p;uniform float k;vec3 g(vec2 o){vec3 c=min(texture2D(t,vUv+o*p).rgb,vec3(40.));if(any(isnan(c)))c=vec3(0.);return c;}
 void main(){vec3 a=g(vec2(-1.,-1.)),b=g(vec2(1.,-1.)),c=g(vec2(-1.,1.)),d=g(vec2(1.,1.)),e=g(vec2(0.));vec3 o;if(k>.5){float wa=1./(1.+lum(a)),wb=1./(1.+lum(b)),wc=1./(1.+lum(c)),wd=1./(1.+lum(d)),we=1./(1.+lum(e));o=(a*wa+b*wb+c*wc+d*wd+e*we)/(wa+wb+wc+wd+we);float l=lum(o);o*=smoothstep(.75,2.2,l)*.9+.035;}else o=(a+b+c+d)*.2+e*.2;gl_FragColor=vec4(o,1.);}`);
const upM=mat({t:null,b:null,p:V2(),k:1},`varying vec2 vUv;uniform sampler2D t,b;uniform vec2 p;uniform float k;void main(){vec3 o=texture2D(t,vUv).rgb*4.;o+=(texture2D(t,vUv+p*vec2(1.,0.)).rgb+texture2D(t,vUv-p*vec2(1.,0.)).rgb+texture2D(t,vUv+p*vec2(0.,1.)).rgb+texture2D(t,vUv-p*vec2(0.,1.)).rgb)*2.;o+=texture2D(t,vUv+p).rgb+texture2D(t,vUv-p).rgb+texture2D(t,vUv+vec2(p.x,-p.y)).rgb+texture2D(t,vUv-vec2(p.x,-p.y)).rgb;gl_FragColor=vec4(o/16.*k+texture2D(b,vUv).rgb,1.);}`);
const finM=mat({t:null,tB:null,p:V2(),uBl:1,uVig:0.3,uHurt:0,uSat:1.0,uT:0,uBoost:0,uMode:0,uGray:0,uExp:1,uSharp:0.35,uSun:new THREE.Vector3(),uRay:new THREE.Color(),uFade:0},LUM+`varying vec2 vUv;uniform sampler2D t,tB;uniform vec2 p;uniform float uBl,uVig,uHurt,uSat,uT,uBoost,uMode,uGray,uExp,uSharp;uniform vec3 uSun,uRay;
 vec3 aces(vec3 v){v=mat3(.59719,.076,.0284,.35458,.90834,.13383,.04823,.01566,.83777)*v;vec3 a=v*(v+.0245786)-.000090537,b=v*(.983729*v+.4329510)+.238081;return clamp(mat3(1.60475,-.10208,-.00327,-.53108,1.10813,-.07276,-.07367,-.00605,1.07602)*(a/b),0.,1.);}
 vec3 tm(vec3 c){return c/(1.+max(c.r,max(c.g,c.b)));}vec3 itm(vec3 c){return c/max(1.-max(c.r,max(c.g,c.b)),.002);}
 void main(){vec2 c=vUv-.5;float r=dot(c,c);vec3 k=tm(texture2D(t,vUv).rgb);
  if(uSharp>.01){vec3 a=tm(texture2D(t,vUv+vec2(p.x,0.)).rgb),b=tm(texture2D(t,vUv-vec2(p.x,0.)).rgb),d=tm(texture2D(t,vUv+vec2(0.,p.y)).rgb),e=tm(texture2D(t,vUv-vec2(0.,p.y)).rgb);vec3 lo=min(k,min(min(a,b),min(d,e))),hi=max(k,max(max(a,b),max(d,e)));k=clamp(k+(k*4.-a-b-d-e)*uSharp,lo,hi);}
  k=itm(k);
  if(uBoost>.01){vec3 b=k;for(int i=1;i<6;i++)b+=texture2D(t,vUv-c*float(i)*.014*uBoost*smoothstep(.02,.3,r)).rgb;k=mix(k,b/6.,min(1.,uBoost));}
  k+=texture2D(tB,vUv).rgb*uBl;
  if(uSun.z>.01){vec2 d=(uSun.xy-vUv);vec3 s=vec3(0.);for(int i=1;i<9;i++)s+=min(texture2D(tB,vUv+d*float(i)*.105).rgb,vec3(3.));k+=s*uRay*uSun.z*.1*smoothstep(1.1,.1,length(d));}
  k*=uExp;k=aces(k*1.35);
  float l=lum(k);k=mix(vec3(l),k,uSat*(1.-uGray));k=mix(k*vec3(.975,.995,1.03),k*vec3(1.02,1.003,.975),smoothstep(.1,.75,l));k=mix(k,k*k*(3.-2.*k),.22);
  k*=1.-uVig*smoothstep(.1,.62,r*1.4);k=mix(k,vec3(.7,.03,.06)*(l+.2),uHurt*smoothstep(.05,.5,r));
  if(uMode>.5&&uMode<1.5){k=vec3(k.r*.625+k.g*.375,k.r*.4+k.g*.6,k.b*.85+k.g*.15)+vec3(0.,0.,(k.r-k.g)*.55);}else if(uMode>1.5&&uMode<2.5){k=vec3(k.r*.82+k.b*.09,k.g*.9+.1*k.b,k.b+(k.r-k.g)*.6);}else if(uMode>2.5){k=vec3(k.r+(k.b-k.g)*.35,k.g*.85+k.b*.15,k.b*.55+k.g*.45);}
  k=max(k,0.);k=mix(k*12.92,1.055*pow(k,vec3(1./2.4))-.055,step(.0031308,k));k+=(fract(sin(dot(gl_FragCoord.xy+uT,vec2(12.9898,78.233)))*43758.5453)-.5)*.012;gl_FragColor=vec4(k,1.);}`);
export const gradeU=finM.uniforms as any;
export const post={ao:true,bloom:true,w:0,h:0,mw:0,mh:0,rw:0,rh:0,scale:1,reset:true,playerD:new THREE.Vector3(),flip:0,frame:0,passes:0};
let sceneRT:THREE.WebGLRenderTarget,aoRT:THREE.WebGLRenderTarget,H:THREE.WebGLRenderTarget[]=[],B:THREE.WebGLRenderTarget[]=[],Up:THREE.WebGLRenderTarget[]=[];
const pvp=new THREE.Matrix4(),vp=new THREE.Matrix4(),halton=(i:number,b:number)=>{let f=1,r=0;while(i>0){f/=b;r+=f*(i%b);i=Math.floor(i/b);}return r;};
/** out = canvas pixels, max = the largest internal scale that will be asked for. */
export function sizePost(w:number,h:number,max:number){const mw=Math.max(2,Math.ceil(w*max)),mh=Math.max(2,Math.ceil(h*max));if(w===post.w&&h===post.h&&mw===post.mw)return;Object.assign(post,{w,h,mw,mh,reset:true});
  sceneRT?.depthTexture?.dispose();sceneRT?.dispose();aoRT?.dispose();H.forEach(t=>t.dispose());[...B,...Up].forEach(t=>t.dispose());
  const hf={type:THREE.HalfFloatType,depthBuffer:false};const d=new THREE.DepthTexture(mw,mh,THREE.UnsignedInt248Type);d.format=THREE.DepthStencilFormat;
  sceneRT=new THREE.WebGLRenderTarget(mw,mh,{type:THREE.HalfFloatType,depthTexture:d});sceneRT.scissorTest=true;aoRT=new THREE.WebGLRenderTarget(mw>>1,mh>>1,{depthBuffer:false,format:THREE.RedFormat});aoRT.scissorTest=true;
  H=[0,1].map(()=>new THREE.WebGLRenderTarget(w,h,hf));B=[];Up=[];let bw=w>>2,bh=h>>2;for(let i=0;i<5&&bw>4&&bh>4;i++){B.push(new THREE.WebGLRenderTarget(bw,bh,hf));Up.push(new THREE.WebGLRenderTarget(bw,bh,hf));bw>>=1;bh>>=1;}}
const pass=(r:THREE.WebGLRenderer,m:THREE.ShaderMaterial,t:THREE.WebGLRenderTarget|null)=>{fsq.material=m;r.setRenderTarget(t);r.render(fs,fc);};
export const target=()=>sceneRT;
/** Start building the full-screen shaders; resolves when they are ready. */
export async function compilePost(r:THREE.WebGLRenderer){const q=new THREE.Scene();for(const m of [aoM,taaM,dnM,upM])q.add(new THREE.Mesh(tri,m));const a=r.compileAsync(q,fc),z=new THREE.Scene();z.add(new THREE.Mesh(tri,finM));const t=r.getRenderTarget();r.setRenderTarget(null);const b=r.compileAsync(z,fc);r.setRenderTarget(t);await Promise.all([a,b]);}
export function renderFrame(r:THREE.WebGLRenderer,scale:number){
  const P=post,rw=Math.max(16,Math.min(P.mw,Math.round(P.w*scale))),rh=Math.max(16,Math.min(P.mh,Math.round(P.h*scale)));P.rw=rw;P.rh=rh;P.scale=scale;P.frame++;
  // unjittered view-projection for reprojection
  camera.clearViewOffset();vp.multiplyMatrices(camera.projectionMatrix,camera.matrixWorldInverse);const i=P.frame%16+1,jx=halton(i,2)-.5,jy=halton(i,3)-.5;const tu=taaM.uniforms;tu.uIVP.value.copy(vp).invert();tu.uPVP.value.copy(P.reset?vp:pvp);
  camera.setViewOffset(rw,rh,jx,jy,rw,rh);
  sceneRT.viewport.set(0,0,rw,rh);sceneRT.scissor.set(0,0,rw,rh);r.setRenderTarget(sceneRT);r.clear();G.gJit.value=(P.frame*.61803)%1;r.render(scene,camera);
  const sx=rw/P.mw,sy=rh/P.mh;if(P.ao){const aw=Math.max(8,rw>>1),ah=Math.max(8,rh>>1);aoRT.viewport.set(0,0,aw,ah);aoRT.scissor.set(0,0,aw,ah);const u=aoM.uniforms;u.tD.value=sceneRT.depthTexture;u.uS.value.set(sx,sy);u.uP.value.set(1/rw,1/rh);const t=Math.tan(camera.fov*Math.PI/360);u.uK.value.set(camera.near,camera.far,t*camera.aspect,t);u.uJ.value=(P.frame*.61803)%1;pass(r,aoM,aoRT);}
  const cur=H[P.flip],old=H[1-P.flip];P.flip=1-P.flip;tu.tC.value=sceneRT.texture;tu.tD.value=sceneRT.depthTexture;tu.tA.value=aoRT.texture;tu.tH.value=old.texture;tu.uS.value.set(sx,sy);tu.uP.value.set(1/P.mw,1/P.mh);tu.uR.value.set(rw,rh);tu.uO.value.set(1/P.w,1/P.h);tu.uJ.value.set(-jx,jy);tu.uPD.value.copy(P.playerD);tu.uReset.value=P.reset?1:0;tu.uAO.value=P.ao?1:0;tu.uSh.value=2.2/Math.max(.5,Math.min(1,scale));P.reset=false;pvp.copy(vp);pass(r,taaM,cur);
  if(P.bloom&&B.length){dnM.uniforms.k.value=1;dnM.uniforms.t.value=cur.texture;dnM.uniforms.p.value.set(1.2/P.w,1.2/P.h);pass(r,dnM,B[0]);dnM.uniforms.k.value=0;for(let k=1;k<B.length;k++){dnM.uniforms.t.value=B[k-1].texture;dnM.uniforms.p.value.set(1/B[k-1].width,1/B[k-1].height);pass(r,dnM,B[k]);}
    for(let k=B.length-1;k>0;k--){const u=upM.uniforms;u.t.value=(k===B.length-1?B:Up)[k].texture;u.b.value=B[k-1].texture;u.p.value.set(1/B[k].width,1/B[k].height);u.k.value=.85;pass(r,upM,Up[k-1]);}}
  finM.uniforms.t.value=cur.texture;finM.uniforms.tB.value=Up[0]?.texture;finM.uniforms.uBl.value=P.bloom?.32:0;finM.uniforms.p.value.set(1/P.w,1/P.h);finM.uniforms.uT.value=P.frame%97;finM.uniforms.uSharp.value=scale<.95?.3:.16;pass(r,finM,null);camera.clearViewOffset();}

