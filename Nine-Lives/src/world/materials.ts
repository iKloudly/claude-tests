import * as THREE from 'three';
/** Uniforms shared by every world material, updated once per frame by the environment system. */
export const U={
  uNight:{value:0}, uTime:{value:0}, uWet:{value:0}, uRain:{value:0}, uRefl:{value:null as THREE.Texture}, uReflMat:{value:new THREE.Matrix4()}, uReflOn:{value:0},
  uWind:{value:0.3}, uSkyTop:{value:new THREE.Color(0x4a90d9)}, uSkyHor:{value:new THREE.Color(0xffd9b0)}, uSunDir:{value:new THREE.Vector3(0,1,0)}, uSunCol:{value:new THREE.Color(0xffffff)}, uBeat:{value:0},
};
const NOISE=`
float h21(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
float vn(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h21(i),h21(i+vec2(1,0)),f.x),mix(h21(i+vec2(0,1)),h21(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){return vn(p)*.5+vn(p*2.03+7.)*.25+vn(p*4.1+3.)*.125+vn(p*8.2)*.0625;}
`;
export const GLSL_NOISE=NOISE;
const link=(s:any)=>{for(const k in U)s.uniforms[k]=(U as any)[k];};
const WPOS_V=`#include <worldpos_vertex>
vec4 wP4=vec4(transformed,1.);
#ifdef USE_INSTANCING
wP4=instanceMatrix*wP4;
#endif
wP4=modelMatrix*wP4; vWP=wP4.xyz;`;

/** Buildings and every static solid. aFac = (u, v, kind, seed), aEm = emissive strength. */
export const cityMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.82,metalness:0,envMapIntensity:0.7});
cityMat.onBeforeCompile=s=>{link(s);
  s.vertexShader='attribute vec4 aFac;attribute float aEm;varying vec4 vF;varying float vEm;varying vec3 vWP;varying vec3 vWN;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvF=aFac;vEm=aEm;vWN=normal;').replace('#include <worldpos_vertex>',WPOS_V);
  s.fragmentShader='varying vec4 vF;varying float vEm;varying vec3 vWP;varying vec3 vWN;uniform float uNight,uTime,uWet,uBeat;uniform vec3 uSkyTop,uSkyHor;float gRough;float gMetal;vec3 gEmit;\n'+NOISE+s.fragmentShader
  .replace('#include <color_fragment>',`#include <color_fragment>
  gRough=.85;gMetal=0.;gEmit=diffuseColor.rgb*vEm;
  int kd=int(vF.z+.5);vec2 uv=vF.xy;
  float up=step(.6,vWN.y);
  if(kd==0||kd==1||kd==3||kd==5){float g=fbm(vec2(dot(vWP.xz,vec2(1.,1.)),vWP.y)*.6);diffuseColor.rgb*=.9+.2*g;}
  if(kd==1||kd==2||kd==3||kd==5){
    vec2 id=floor(uv),f=fract(uv),fw=fwidth(uv)+1e-4;
    vec4 r=kd==1?vec4(.26,.74,.28,.8):kd==2?vec4(.05,.95,.1,.94):kd==3?vec4(.0,1.,.34,.8):vec4(.08,.92,.1,.74);
    vec2 a=smoothstep(r.xz-fw,r.xz+fw,f),b=1.-smoothstep(r.yw-fw,r.yw+fw,f);
    if(kd==3){a.x=1.;b.x=1.;}
    float w=a.x*a.y*b.x*b.y;
    vec2 m=.045/vec2(1.,1.);vec4 r2=r+vec4(-m.x,m.x,-m.y,m.y)*1.4;
    vec2 a2=smoothstep(r2.xz-fw,r2.xz+fw,f),b2=1.-smoothstep(r2.yw-fw,r2.yw+fw,f);float fr=kd==3?a2.y*b2.y:a2.x*a2.y*b2.x*b2.y;
    float far=smoothstep(.35,.9,max(fw.x,fw.y));float area=(r.y-r.x)*(r.w-r.z);w=mix(w,area,far);
    vec3 trim=kd==2?diffuseColor.rgb*.75:mix(diffuseColor.rgb*1.18,vec3(1.,.97,.92),.35);
    diffuseColor.rgb=mix(diffuseColor.rgb,trim,(fr)*(1.-far)*.9);
    float h=h21(id+vF.w*91.7),h2=h21(id*1.7+vF.w*37.1);
    // Interior: fake room shading with a mullion and a blind drawn to a random height
    vec2 q=(f-r.xz)/(r.yw-r.xz);
    float mull=kd==2?0.:(1.-smoothstep(.0,.03+fw.x,abs(q.x-.5)))*.9;
    vec3 glass=mix(vec3(.05,.1,.14),vec3(.16,.27,.32),q.y*.7+h*.3);
    if(kd!=2&&q.y>1.-h2*.55)glass=mix(glass,vec3(.75,.68,.58)*(.5+.3*h),.75);
    float lit=step(kd==2?.62:kd==5?.25:.5,h)*smoothstep(.15,.6,uNight+(h2-.5)*.3);
    glass*=1.;float fur=smoothstep(.0,.35,abs(q.x-.3-h*.4))*.5+.5;fur*=q.y<.35*h2+.1?.45:1.;vec3 lc=h2<.55?vec3(1.,.72,.38):h2<.8?vec3(1.,.86,.62):h2<.93?vec3(.55,.8,1.):vec3(1.,.45,.75);
    diffuseColor.rgb=mix(diffuseColor.rgb,mix(glass,trim*.8,mull*(1.-far)),w);
    gEmit+=lc*lit*w*(1.-mull*.8)*(.35+.65*q.y)*fur*(kd==5?1.15:.95);
    gRough=mix(gRough,.12,w*(1.-mull));gMetal=w*.35;
  }else if(kd==4){float s=sin(uv.x*14.);diffuseColor.rgb*=.86+.14*s;diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.42,.24,.16),smoothstep(.55,.8,fbm(uv*vec2(.7,.35)+vF.w*20.))*.5);gRough=.55;gMetal=.25;}
  else if(kd==6){vec2 p=vWP.xz;float c=pow(.5+.5*sin(vn(p*1.6+uTime*.5)*9.+uTime),6.);diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.8,1.,1.),c*.45);gEmit*=.4+uNight;gRough=.05;}
  else if(kd==7){vec2 g=abs(fract(uv*vec2(3.2,3.2))-.5);float fw7=fwidth(uv.x)*3.2;float ln=step(.4,max(g.x,g.y));if(fw7<.6&&ln<.5&&up<.5)discard;}
  else if(kd==8){vec2 p=vWP.xz;float pf=1.-smoothstep(.012,.05,length(fwidth(p)));float pl=floor(p.x*2.8);diffuseColor.rgb*=.82+.26*h21(vec2(pl,floor(p.y*.25+h21(vec2(pl,3.))*4.)));diffuseColor.rgb*=1.-.45*smoothstep(.44,.5,abs(fract(p.x*2.8)-.5))*pf;diffuseColor.rgb*=1.+.16*(vn(p*vec2(30.,2.))-.5)*pf;gRough=.6;}
  else if(kd==9){vec2 t=floor(vWP.xz*.8);float h=h21(t+floor(uTime*2.));vec3 c=h<.25?vec3(1.,.2,.55):h<.5?vec3(.1,.85,.95):h<.75?vec3(.55,.25,1.):vec3(1.,.75,.2);vec2 g=abs(fract(vWP.xz*.8)-.5);float e=vEm>.1?smoothstep(.5,.42,max(g.x,g.y)):.0;gEmit=c*e*(.25+.8*uBeat*step(.4,h21(t*3.1+floor(uTime*2.))));gRough=.25;}
  else if(kd==10){float n=fbm(vWP.xz*1.4+vWP.y*2.);diffuseColor.rgb*=.7+.65*n;diffuseColor.rgb*=.88+.24*vn(vWP.xz*9.+vWP.y*7.);gRough=.95;}
  // Neon and lamps brighten at night
  if(vEm>.0&&kd==0)gEmit*=mix(.55,1.35,uNight);
  float top=up*uWet;gRough=mix(gRough,.25,top*.8);diffuseColor.rgb*=1.-.3*top;
  `).replace('#include <roughnessmap_fragment>','float roughnessFactor=gRough;').replace('#include <metalnessmap_fragment>','float metalnessFactor=gMetal;')
  .replace('#include <emissivemap_fragment>','totalEmissiveRadiance+=gEmit;');};

/** Terrain, roads and pavements. aS = surface id. */
export const groundMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.95,envMapIntensity:0.8});
groundMat.onBeforeCompile=s=>{link(s);
  s.vertexShader='attribute float aS;varying float vS;varying vec3 vWP;varying vec4 vRefl;uniform mat4 uReflMat;varying vec3 vWN;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvS=aS;vWN=normal;').replace('#include <worldpos_vertex>',WPOS_V+'\nvRefl=uReflMat*wP4;');
  s.fragmentShader='varying float vS;varying vec3 vWP;varying vec4 vRefl;varying vec3 vWN;uniform float uWet,uTime,uRain,uReflOn,uNight;uniform sampler2D uRefl;float gRough;float gWet;vec2 gRip;\n'+NOISE+s.fragmentShader
  .replace('#include <color_fragment>',`#include <color_fragment>
  int sf=int(vS+.5);vec2 p=vWP.xz;gRough=.93;float up=step(.5,vWN.y);float fd=1.-smoothstep(25.,90.,length(cameraPosition-vWP));float px=length(fwidth(p));float fine=1.-smoothstep(.008,.03,px);
  if(sf==0){float g=h21(floor(p*26.));diffuseColor.rgb*=1.+.14*(g-.5)*fine;diffuseColor.rgb*=.82+.36*fbm(p*.22);
    float cr=abs(vn(p*.55+vn(p*2.)*.6)-.5);diffuseColor.rgb*=1.-.35*(1.-smoothstep(.0,.012+px*.3,cr))*fd*(1.-smoothstep(.03,.12,px))*step(.5,vn(p*.07));
    diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*.72,smoothstep(.62,.7,vn(p*.12+40.)));gRough=.88;}
  else if(sf==1||sf==5){float sz=sf==1?1.5:3.;vec2 g=abs(fract(p/sz)-.5);float ln=smoothstep(.485,.497,max(g.x,g.y))*fd;diffuseColor.rgb*=1.-.28*ln*up;diffuseColor.rgb*=.93+.12*h21(floor(p/sz)+.5);diffuseColor.rgb*=.86+.28*fbm(p*.5);if(up<.5)diffuseColor.rgb*=.8;}
  else if(sf==2){float n=fbm(p*.18);diffuseColor.rgb=mix(diffuseColor.rgb*.72,diffuseColor.rgb*1.25,n*1.1);diffuseColor.rgb*=.84+.32*vn(p*6.)*mix(.6,1.,fd);diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.62,.6,.3),smoothstep(.55,.75,vn(p*.06+9.))*.35);}
  else if(sf==3){float r=sin(p.x*2.2+vn(p*.7)*5.);diffuseColor.rgb*=.95+.05*r*fd;diffuseColor.rgb*=.99+.1*(h21(floor(p*18.))-.5)*fine;float w=smoothstep(-.35,-1.05,vWP.y);diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*vec3(.58,.52,.48),w);gRough=mix(.95,.3,w);}
  else if(sf==4){float n=fbm(p*.35);diffuseColor.rgb*=.65+.75*n;float gr=smoothstep(.35,.6,vn(p*.11+3.))*step(-.95,vWP.y);diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.24,.36,.16)*(.7+.6*vn(p*3.)),gr);float w=smoothstep(-.6,-1.05,vWP.y);diffuseColor.rgb*=1.-.5*w;gRough=mix(.95,.35,w);}
  float pud=smoothstep(.46,.62,fbm(p*.16+11.)*1.15);
  gWet=sf==6?0.:uWet*up*(sf==0?mix(.42,1.,pud):sf==1||sf==5?mix(.25,.8,pud):.15);
  diffuseColor.rgb*=1.-.45*gWet;gRough=mix(gRough,sf==0?.14:.22,gWet);
  vec2 rp=fract(p*1.7)-.5;vec2 ri=floor(p*1.7);float rt=fract(uTime*1.3+h21(ri));float rd=length(rp-(h21(ri+3.)-.5)*.4);float ring=smoothstep(.05,.0,abs(rd-rt*.45))*(1.-rt)*uRain*fd;
  gRip=vec2(vn(p*3.+uTime*.6)-.5,vn(p*3.+9.-uTime*.5)-.5)*.022+rp*ring*.12;
  `).replace('#include <roughnessmap_fragment>','float roughnessFactor=gRough;')
  .replace('#include <opaque_fragment>',`
  if(uReflOn>.5&&gWet>.02){float flat0=1.-smoothstep(.4,1.4,abs(vWP.y));vec2 ruv=vRefl.xy/vRefl.w+gRip;vec3 vd=normalize(cameraPosition-vWP);float fre=.1+.9*pow(1.-clamp(vd.y,0.,1.),2.6);
    vec3 rc=texture2D(uRefl,ruv).rgb*.36+texture2D(uRefl,ruv+vec2(0.,.012)).rgb*.22+texture2D(uRefl,ruv-vec2(0.,.012)).rgb*.22+texture2D(uRefl,ruv+vec2(.004,.028)).rgb*.1+texture2D(uRefl,ruv-vec2(.004,.028)).rgb*.1;
    outgoingLight=mix(outgoingLight,min(rc,vec3(6.)),clamp(gWet*gWet*fre*flat0*.9,0.,.85));}
  #include <opaque_fragment>`);};

export const markMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.7,polygonOffset:true,polygonOffsetFactor:-2,polygonOffsetUnits:-4,transparent:true,opacity:0.85,depthWrite:false});
export const glassMat=new THREE.MeshStandardMaterial({color:0xbfe9f0,roughness:0.05,metalness:0.1,transparent:true,opacity:0.22,depthWrite:false,side:THREE.DoubleSide,envMapIntensity:1.4});
/** Additive pools of light painted on the ground under lamps and signs. */
export const glowMat=new THREE.ShaderMaterial({transparent:true,depthWrite:false,blending:THREE.AdditiveBlending,polygonOffset:true,polygonOffsetFactor:-3,polygonOffsetUnits:-6,uniforms:{uNight:U.uNight,uWet:U.uWet},
  vertexShader:'attribute vec3 color;attribute vec2 uv2x;varying vec3 vC;varying vec2 vU;varying float vD;void main(){vC=color;vU=uv2x;vec4 m=viewMatrix*vec4(position,1.);vD=-m.z;gl_Position=projectionMatrix*m;}',
  fragmentShader:'varying vec3 vC;varying vec2 vU;varying float vD;uniform float uNight;void main(){float d=clamp(1.-length(vU),0.,1.);float a=d*d*uNight*.42*(1.-smoothstep(150.,420.,vD));if(a<.003)discard;gl_FragColor=vec4(vC*a,1.);}'});
/** Instanced props. */
export const propMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.75,envMapIntensity:0.6});
propMat.onBeforeCompile=s=>{link(s);
  s.vertexShader='attribute float aEm;varying float vEm;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvEm=aEm;');
  s.fragmentShader='varying float vEm;uniform float uNight;\n'+s.fragmentShader.replace('#include <emissivemap_fragment>','totalEmissiveRadiance+=vColor*vEm*uNight;');};
export const leafMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.85,side:THREE.DoubleSide,envMapIntensity:0.5});
const sway=`#include <begin_vertex>
#ifdef USE_INSTANCING
vec2 ip=vec2(instanceMatrix[3][0],instanceMatrix[3][2]);
#else
vec2 ip=vec2(0.);
#endif
float sw=max(0.,transformed.y-.6);sw=sw*sw*.0035*(.4+uWind*2.2);transformed.x+=sin(uTime*1.4+ip.x*.3+transformed.y*.3)*sw+uWind*sw*1.2;transformed.z+=cos(uTime*1.1+ip.y*.3+transformed.x*.8)*sw;`;
leafMat.onBeforeCompile=s=>{link(s);s.vertexShader='uniform float uTime,uWind;\n'+s.vertexShader.replace('#include <begin_vertex>',sway);};
export const leafDepth=new THREE.MeshDepthMaterial({depthPacking:THREE.RGBADepthPacking,side:THREE.DoubleSide});
leafDepth.onBeforeCompile=s=>{link(s);s.vertexShader='uniform float uTime,uWind;\n'+s.vertexShader.replace('#include <begin_vertex>',sway);};

export const waterMat=new THREE.ShaderMaterial({transparent:true,uniforms:{...U,uFogCol:{value:new THREE.Color()},uFogD:{value:0.001}},
  vertexShader:'attribute float aDepth;varying float vD;varying vec3 vW;varying vec4 vRefl;uniform mat4 uReflMat;uniform float uTime;void main(){vD=aDepth;vec3 p=position;float k=smoothstep(.3,3.,aDepth);p.y+=(sin(p.x*.12+uTime*.9)*.16+sin(p.z*.17+p.x*.05+uTime*1.2)*.12)*k;vW=p;vRefl=uReflMat*vec4(p.x,-p.y*0.+0.,p.z,1.);gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}',
  fragmentShader:NOISE+`varying float vD;varying vec3 vW;varying vec4 vRefl;uniform float uTime,uNight,uReflOn,uRain,uFogD;uniform vec3 uSkyTop,uSkyHor,uSunDir,uSunCol,uFogCol;uniform sampler2D uRefl;
  void main(){vec2 p=vW.xz;float e=.35;
   #define HT(q) (fbm((q)*.16+vec2(uTime*.05,uTime*.03))*1.6+fbm((q)*.62-vec2(uTime*.12,uTime*.02))*.55)
   float h0=HT(p);vec3 n=normalize(vec3(h0-HT(p+vec2(e,0.)),.62,h0-HT(p+vec2(0.,e))));
   vec3 v=normalize(cameraPosition-vW);float dist=length(cameraPosition-vW);n=normalize(mix(n,vec3(0,1,0),smoothstep(60.,500.,dist)*.7));
   float f=.03+.97*pow(1.-max(dot(n,v),0.),5.);vec3 r=reflect(-v,n);r.y=abs(r.y);
   vec3 sky=mix(uSkyHor,uSkyTop,smoothstep(0.,.55,r.y));
   if(uReflOn>.5){vec2 ruv=vRefl.xy/vRefl.w+n.xz*.05;vec3 rc=min(texture2D(uRefl,ruv).rgb,vec3(5.));sky=mix(sky,rc,.75);}
   float day=1.-uNight;vec3 deep=mix(vec3(.004,.02,.05),vec3(.015,.24,.31),day),sh=mix(vec3(.02,.09,.13),vec3(.2,.72,.68),day);
   if(vW.x<-190.){deep=mix(vec3(.01,.02,.02),vec3(.1,.16,.09),day);sh=mix(vec3(.02,.03,.03),vec3(.24,.27,.15),day);}
   vec3 c=mix(sh,deep,smoothstep(.0,3.2,vD+h0*.4));c=mix(c,sky,clamp(f*1.1,0.,1.));
   float sp=pow(max(dot(r,uSunDir),0.),260.)*3.+pow(max(dot(r,uSunDir),0.),24.)*.18;c+=uSunCol*sp;
   float fo=smoothstep(.62,.0,vD+sin(uTime*.7+vn(p*.2)*6.)*.22)*smoothstep(.36,.6,fbm(p*.9+uTime*.12)+.18);c=mix(c,vec3(.95,.98,1.)*(.25+.75*day),fo*.85*step(-190.,vW.x));
   float a=mix(.72,.97,smoothstep(0.,2.,vD));a=max(a,f);float fg=1.-exp(-dist*dist*uFogD*uFogD);c=mix(c,uFogCol,fg);
   gl_FragColor=vec4(c,clamp(a+fg,0.,1.));}`});
