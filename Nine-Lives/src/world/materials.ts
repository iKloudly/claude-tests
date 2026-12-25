import * as THREE from 'three';
import { linkG, G, FOG_GLSL } from './light';
/** Uniforms shared by every world material, updated once per frame by the environment system. */
export const U={
  uNight:{value:0}, uTime:{value:0}, uWet:{value:0}, uRain:{value:0}, uRefl:{value:null as THREE.Texture}, uReflMat:{value:new THREE.Matrix4()}, uReflOn:{value:0},
  uWind:{value:0.3}, uSkyTop:{value:new THREE.Color(0x4a90d9)}, uSkyHor:{value:new THREE.Color(0xffd9b0)}, uSunDir:{value:new THREE.Vector3(0,1,0)}, uSunCol:{value:new THREE.Color(0xffffff)}, uBeat:{value:0}, uSurf:{value:null as THREE.Texture}, uDay:{value:1}, uLeaf:{value:null as THREE.Texture},
};
const NOISE=`
float h21(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
float vn(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h21(i),h21(i+vec2(1,0)),f.x),mix(h21(i+vec2(0,1)),h21(i+vec2(1,1)),f.x),f.y);}
float fbm(vec2 p){return vn(p)*.5+vn(p*2.03+7.)*.25+vn(p*4.1+3.)*.125+vn(p*8.2)*.0625;}
`;
export const GLSL_NOISE=NOISE;
export const link=(s:any)=>{linkG(s);for(const k in U)s.uniforms[k]=(U as any)[k];};
const SURF='uniform highp sampler2DArray uSurf;uniform float uDay;vec3 gBump;float gAO;\n#define G_AO\nvec4 sf_(float l,vec2 u){return texture(uSurf,vec3(u,l));}\n';
const BUMP='#include <normal_fragment_maps>\nnormal=normalize(normal+(viewMatrix*vec4(gBump,0.)).xyz);';

const WPOS_V=`#include <worldpos_vertex>
vec4 wP4=vec4(transformed,1.);
#ifdef USE_INSTANCING
wP4=instanceMatrix*wP4;
#endif
wP4=modelMatrix*wP4; vWP=wP4.xyz;`;

/** Buildings and every static solid. aFac = (u, v, kind, seed), aEm = emissive strength. */
export const cityMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.82,metalness:0,envMapIntensity:1});
cityMat.onBeforeCompile=s=>{link(s);
  s.vertexShader='attribute vec4 aFac;attribute float aEm;varying vec4 vF;varying float vEm;varying vec3 vWP;varying vec3 vWN;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvF=aFac;vEm=aEm;vWN=normal;').replace('#include <worldpos_vertex>',WPOS_V);
  s.fragmentShader='varying vec4 vF;varying float vEm;varying vec3 vWP;varying vec3 vWN;uniform float uNight,uTime,uWet,uBeat;uniform vec3 uSkyTop,uSkyHor;float gRough;float gMetal;vec3 gEmit;\n'+SURF+NOISE+`
  // Look into a furnished room behind the pane. p = position in the window cell, rd = view direction in cell units.
  vec3 room(vec2 p,vec3 rd,float h,float h2,float lit,vec3 lc){vec3 ro=vec3(p,0.),inv=1./(rd+vec3(1e-4)),t3=(step(0.,rd)-ro)*inv;float t=min(t3.x,min(t3.y,t3.z));vec3 q=ro+rd*t;
    vec3 wall=mix(vec3(.62,.56,.48),h2<.33?vec3(.42,.52,.56):h2<.66?vec3(.66,.45,.38):vec3(.55,.57,.44),.65);vec3 c;
    if(t==t3.z){c=wall*(.8+.2*q.y);vec2 a=abs(q.xy-vec2(.25+.5*h,.6))-vec2(.13,.11);float pic=1.-smoothstep(0.,.012,max(a.x,a.y));c=mix(c,vec3(.2+.5*h2,.3,.55-.4*h),pic*.8);}
    else if(t==t3.y)c=q.y>.5?vec3(.85):mix(vec3(.3,.19,.11),vec3(.33,.32,.33),step(.5,h));else c=wall*.82;
    float tf=(.52+.2*h)*inv.z;vec3 f=ro+rd*tf;if(tf<t){float sh=h<.4?step(f.y,.3+.1*step(abs(f.x-.5),.28)):h<.75?step(f.y,.62)*step(abs(f.x-h),.16):step(f.y,.22)+step(length((f.xy-vec2(h2,.42))*vec2(1.,.8)),.13);if(sh>.5){c=mix(vec3(.24,.13,.09),vec3(.13,.2,.23),h2)*(.7+.5*f.y);q=f;}}
    float day=(1.-.72*q.z)*(.45+.55*q.y);vec3 lamp=lc*(.35+.95*smoothstep(1.1,.1,length(q-vec3(.5,.98,.45))));return c*(day*uDay*.5+lamp*lit*1.55);}
  `+s.fragmentShader
  .replace('#include <color_fragment>',`#include <color_fragment>
  gRough=.85;gMetal=0.;gEmit=diffuseColor.rgb*vEm;gBump=vec3(0.);gAO=1.;
  int kd=int(vF.z+.5);vec2 uv=vF.xy;vec3 N=vWN;float up=step(.6,N.y),dwn=step(.6,-N.y);vec3 T=up+dwn>.5?vec3(1.,0.,0.):normalize(cross(vec3(0.,1.,0.),N)),Bt=up+dwn>.5?vec3(0.,0.,1.):vec3(0.,1.,0.);
  vec2 wuv=vec2(dot(vWP,abs(T)),up+dwn>.5?vWP.z:vWP.y);vec3 Ta=abs(T);
  vec4 big=sf_(10.,wuv*.021+vF.w);
  // wall material picked from the paint: strong reds and browns are brick, greys are panels, the rest is stucco
  float layer=-1.,sc=.4,bs=1.;vec3 bc=diffuseColor.rgb;bool win=kd==1||kd==2||kd==3||kd==5;
  if(win||kd==0){float red=bc.r/max(bc.g,.004);float sat=bc.r-min(bc.g,bc.b);if(red>1.75&&bc.g<.36&&bc.r>.09&&(win||vF.w>0.)){layer=2.;sc=.5;}else if(kd==2||sat<.05&&bc.r<.42){layer=11.;sc=.25;bs=.8;}else{layer=3.;sc=.42;bs=.75;}if(up>.5){layer=1.;sc=.3;}}
  if(kd==4){layer=up>.5||N.y>.2?8.:6.;sc=N.y>.2?.45:.5;bs=1.;}if(kd==8){layer=7.;sc=.5;}if(kd==10){layer=4.;sc=.6;bs=1.6;}
  if(vEm>.02)layer=-1.;
  if(kd==4&&N.y>.2&&N.y<.95){wuv=vF.xy*3.;}
  float grime=1.;if(layer>=0.){vec4 d=sf_(layer,wuv*sc);gBump=(Ta*(d.x-.5)+Bt*(d.y-.5))*2.*bs;diffuseColor.rgb*=d.z*2.1;gRough=d.w;
    if(kd!=10){float st=sf_(10.,vec2(wuv.x*.35,wuv.y*.03)+vF.w).y;grime=mix(1.,.72+.5*st,.55*(1.-up))*(.8+.42*big.x);if(up<.5)grime*=mix(.7,1.,smoothstep(0.,1.6,vWP.y+big.y*1.2));diffuseColor.rgb*=grime;}}
  if(win&&up+dwn<.5){
    vec2 id=floor(uv),f=fract(uv),fw=fwidth(uv)+1e-4;
    vec4 r=kd==1?vec4(.25,.75,.26,.82):kd==2?vec4(.035,.965,.07,.95):kd==3?vec4(.0,1.,.32,.8):vec4(.05,.95,.09,.78);
    vec3 cs=kd==1?vec3(2.7,3.3,4.):kd==2?vec3(1.9,3.4,5.):kd==3?vec3(3.,3.3,4.):vec3(3.4,4.,6.);
    vec2 a=smoothstep(r.xz-fw,r.xz+fw,f),b=1.-smoothstep(r.yw-fw,r.yw+fw,f);if(kd==3){a.x=1.;b.x=1.;}
    float w=a.x*a.y*b.x*b.y;
    vec2 m=vec2(.075,.075)*(kd==1?1.:.5);vec4 r2=r+vec4(-m.x,m.x,-m.y*1.3,m.y);vec2 a2=smoothstep(r2.xz-fw,r2.xz+fw,f),b2=1.-smoothstep(r2.yw-fw,r2.yw+fw,f);float fr=kd==3?a2.y*b2.y:a2.x*a2.y*b2.x*b2.y;
    float far=smoothstep(.22,.7,max(fw.x,fw.y));float area=(r.y-r.x)*(r.w-r.z);
    vec3 V=vWP-cameraPosition;float vl=length(V);V/=vl;
    vec3 trim=kd==2?bc*.55+.03:mix(bc*1.25,vec3(.86,.84,.8),.55);
    float fa=fr*(1.-w)*(1.-far);diffuseColor.rgb=mix(diffuseColor.rgb,trim*(.75+.35*big.z),fa);gRough=mix(gRough,.55,fa);gBump*=1.-fr;
    // sill lip and lintel shadow give the frame depth
    float lip=smoothstep(.05,.0,abs(f.y-r2.z))*step(r2.x,f.x)*step(f.x,r2.y)*(1.-far);diffuseColor.rgb*=1.+.25*lip;float under=smoothstep(r2.z,r2.z-.16,f.y)*smoothstep(r2.z-.4,r2.z-.02,f.y)*step(r2.x,f.x)*step(f.x,r2.y);diffuseColor.rgb*=1.-.28*under*(1.-far);
    float h=h21(id+vF.w*91.7),h2=h21(id*1.7+vF.w*37.1);
    float lit=step(kd==2?.74:kd==5?.22:.62,h)*smoothstep(.15,.6,uNight+(h2-.5)*.3);vec3 lc=h2<.55?vec3(1.,.68,.36):h2<.85?vec3(1.,.84,.62):h2<.94?vec3(.62,.82,1.):vec3(1.,.5,.75);
    vec2 q=(f-r.xz)/(r.yw-r.xz);if(kd==3)q.x=f.x;
    vec3 inside;float bl=0.;
    if(far<.98){vec3 rd=vec3(dot(V,T)/cs.x,V.y/cs.y,-dot(V,N)/cs.z);rd=mix(rd,vec3(.004),lessThan(abs(rd),vec3(.004)));inside=room(f,rd,h,h2,lit,lc);
      if(kd!=2&&kd!=5){float cv=step(1.-h2*.62,q.y);float fold=.8+.2*sin(q.x*46.);float side=step(.72,h)*(step(q.x,.17)+step(.83,q.x));bl=max(cv*step(.3,h2),side);vec3 cl=mix(vec3(.8,.75,.66),vec3(.5+.4*h,.5,.55),step(.8,h2))*fold;inside=mix(inside,cl*(uDay*.42+lit*lc*.5),bl);}
      if(kd==5){vec3 rd5=rd,iv=1./(rd5+vec3(1e-4));float tz=.62*iv.z;vec2 sp=f.xy+rd5.xy*tz;if(sp.x>0.&&sp.x<1.&&sp.y>.05&&sp.y<.82){vec2 g=vec2(sp.x*14.,sp.y*5.5);vec2 gi=floor(g),gf=fract(g);float it=h21(gi+vF.w*13.+id);float ht=.35+.5*it;float gd=step(gf.y,ht)*step(.1,gf.x)*step(gf.x,.9)*step(.2,h21(gi*1.7+id));vec3 gc=.5+.4*cos(6.28*(it*3.+vec3(0.,.33,.6)));gc=mix(vec3(dot(gc,vec3(.33))),gc,.6);vec3 sh=mix(vec3(.13,.1,.08),gc*.6,gd);sh=mix(sh,vec3(.34,.25,.17),step(.93,gf.y));float lod=smoothstep(.25,.8,fwidth(g.x));sh=mix(sh,vec3(.24,.21,.19),lod);inside=mix(inside,sh*(uDay*.34+lit*lc*(.55+.5*sp.y)),.92);}
      float dsp=step(q.y,.2+.13*h)*step(.12,q.x);inside=mix(inside,mix(vec3(.5,.42,.32),vec3(.2+.5*h,.25+.4*h2,.4),step(.12,q.y))*(uDay*.35+lit*lc*.8),dsp*.85);}
    }else inside=vec3(0.);
    vec3 fl=vec3(.05,.065,.08)*uDay*(.7+.6*h)+lc*lit*(.42+.3*h2);inside=mix(inside,fl,far);
    float mull=kd==2?0.:max(1.-smoothstep(.012,.02+fw.x*.8,abs(q.x-.5)),kd==1?1.-smoothstep(.012,.02+fw.y,abs(q.y-.52)):0.)*(1.-far);if(kd==5)mull=max(mull*0.,1.-smoothstep(.012,.02+fw.y,abs(q.y-.8)));
    // recess: the pane sits behind the wall
    float rec=smoothstep(.0,.09,1.-q.y)*smoothstep(.0,.05,q.x)*smoothstep(.0,.05,1.-q.x);inside*=mix(.4,1.,mix(rec,1.,far));gAO=mix(1.,mix(.45,1.,rec),w*(1.-far));
    float fre=.045+.95*pow(1.-clamp(dot(-V,N),0.,1.),5.);
    // reflected street: rows of buildings across the way under the open sky
    vec3 rv=reflect(V,N);float az=atan(rv.x,rv.z)*7.+dot(id,vec2(.013,.007)),sky=.16+.34*h21(vec2(floor(az*2.),vF.w*7.));float bld=smoothstep(sky+.02,sky-.02,rv.y+(h-.5)*.02);
    vec3 rc=mix(mix(uSkyHor,uSkyTop,clamp(rv.y*1.3,0.,1.)),mix(uSkyHor*.22,vec3(.03,.03,.05),uNight*.8)+uNight*vec3(.5,.36,.2)*step(.72,h21(floor(vec2(az*9.,rv.y*46.))))*smoothstep(18.,60.,vl),bld);
    float win_=w*(1.-mull);diffuseColor.rgb=mix(diffuseColor.rgb,trim*.75,w*mull);
    diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.012),win_);gEmit=mix(gEmit,inside*(1.-fre)*vec3(.86,.93,.92)+rc*(fre+.05)*(1.-far*.35),win_*mix(1.,1.,far));
    gRough=mix(gRough,.09,win_);gBump*=1.-w;
    if(far>0.){float aw=mix(w,area,far*.0);aw=aw;}
  }else if(kd==6){vec2 p=vWP.xz;float c=pow(.5+.5*sin(vn(p*1.6+uTime*.5)*9.+uTime),6.);diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.8,1.,1.),c*.45);gEmit*=.4+uNight;gRough=.05;}
  else if(kd==7){vec2 g=abs(fract(uv*vec2(3.2,3.2))-.5);float fw7=fwidth(uv.x)*3.2;float ln=step(.44,max(g.x,g.y));if(up<.5&&ln<.5&&(fw7<.6||h21(gl_FragCoord.xy)>.3))discard;gRough=.45;gMetal=.7;}
  else if(kd==9){vec2 t=floor(vWP.xz*.8);float h=h21(t+floor(uTime*2.));vec3 c=h<.25?vec3(1.,.2,.55):h<.5?vec3(.1,.85,.95):h<.75?vec3(.55,.25,1.):vec3(1.,.75,.2);vec2 g=abs(fract(vWP.xz*.8)-.5);float e=vEm>.1?smoothstep(.5,.42,max(g.x,g.y)):.0;gEmit=c*e*(.25+.8*uBeat*step(.4,h21(t*3.1+floor(uTime*2.))));gRough=.25;}
  else if(kd==10){diffuseColor.rgb*=.75+.5*big.w;}
  if(vEm>.0&&kd==0)gEmit*=mix(.5,1.5,uNight);
  float top=up*uWet;gRough=mix(gRough,.18,top*.75);diffuseColor.rgb*=1.-.35*top;gBump*=1.-.6*top;
  `).replace('#include <roughnessmap_fragment>','float roughnessFactor=gRough;').replace('#include <metalnessmap_fragment>','float metalnessFactor=gMetal;')
  .replace('#include <normal_fragment_maps>',BUMP).replace('#include <emissivemap_fragment>','totalEmissiveRadiance+=gEmit;');};

/** Terrain, roads and pavements. aS = surface id. */
export const groundMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.95,envMapIntensity:1});
groundMat.onBeforeCompile=s=>{link(s);
  s.vertexShader='attribute float aS;varying float vS;varying vec3 vWP;varying vec4 vRefl;uniform mat4 uReflMat;varying vec3 vWN;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvS=aS;vWN=normal;').replace('#include <worldpos_vertex>',WPOS_V+'\nvRefl=uReflMat*wP4;');
  s.fragmentShader='varying float vS;varying vec3 vWP;varying vec4 vRefl;varying vec3 vWN;uniform float uWet,uTime,uRain,uReflOn,uNight;uniform sampler2D uRefl;float gRough;float gWet;vec2 gRip;\n'+SURF+NOISE+s.fragmentShader
  .replace('#include <color_fragment>',`#include <color_fragment>
  int sf=int(vS+.5);vec2 p=vWP.xz;gRough=.93;gAO=1.;float up=step(.5,vWN.y);float dist=length(cameraPosition-vWP);float fd=1.-smoothstep(25.,90.,dist);
  vec4 big=sf_(10.,p*.0123),mid=sf_(10.,p*.071+.3);vec2 q=up>.5?p:vec2(p.x+p.y,vWP.y);float bs=1.;vec4 d;
  if(sf==0){d=sf_(0.,q*.34);vec4 d2=sf_(0.,q.yx*.093+.4);diffuseColor.rgb=vec3(.115,.115,.121)*(d.z*2.2)*(.72+.56*d2.z)*(.68+.62*big.x);
    float pt=smoothstep(.60,.63,mid.x+.12*big.y)*step(.42,big.z);diffuseColor.rgb*=1.-.3*pt;float oil=smoothstep(.62,.8,mid.y)*smoothstep(.5,.62,big.w);diffuseColor.rgb*=1.-.45*oil;gRough=mix(d.w*.97,.5,oil*.7);bs=1.-.5*pt;}
  else if(sf==1||sf==5){float sz=sf==1?1.5:3.;d=sf_(1.,q*.4);vec2 g=abs(fract(p/sz)-.5);float pw=length(fwidth(p/sz));float ln=(1.-smoothstep(.0,.0065+pw,.5-max(g.x,g.y)))*up;float ed=smoothstep(.45,.5,max(g.x,g.y));vec2 id=floor(p/sz);
    diffuseColor.rgb*=.78*(d.z*2.05)*(.84+.2*h21(id+.5))*(.7+.6*mid.x);diffuseColor.rgb*=1.-.55*ln*min(1.,.012/max(pw,.004));float gum=smoothstep(.1,.06,length(fract(p*1.3)-vec2(h21(floor(p*1.3)),h21(floor(p*1.3)+9.))*.8-.1))*step(.86,h21(floor(p*1.3)+3.))*fd;diffuseColor.rgb*=1.-.4*gum;
    gRough=d.w;vec2 e2=sign(fract(p/sz)-.5)*step(.488,abs(fract(p/sz)-.5))*fd;gBump=vec3(e2.x,0.,e2.y)*.35*up;if(up<.5)diffuseColor.rgb*=.8;}
  else if(sf==2){d=sf_(4.,q*.42);vec4 d2=sf_(4.,q.yx*.11+.2);float dry=smoothstep(.45,.75,big.y+.25*(mid.x-.5));diffuseColor.rgb=mix(vec3(.082,.165,.036),vec3(.21,.22,.075),dry*.65)*(d.z*1.5+.25)*(.6+.8*d2.z)*(.75+.5*mid.y);diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.16,.11,.065)*(d.z+.5),smoothstep(.68,.78,mid.x*.7+big.z*.42));gRough=.92;bs=1.3;}
  else if(sf==3){d=sf_(5.,q*.27);vec4 d2=sf_(5.,q*.061+.3);float w=smoothstep(-.35,-1.05,vWP.y);diffuseColor.rgb=mix(vec3(.62,.5,.33),vec3(.7,.6,.43),big.x)*(d.z*1.75+.1)*(.75+.5*d2.z);diffuseColor.rgb*=mix(vec3(1.),vec3(.55,.49,.44),w);gRough=mix(.95,.22,w);bs=mix(1.15,.2,w);}
  else{d=sf_(9.,q*.27);vec4 g=sf_(4.,q*.4);float gr=smoothstep(.4,.6,mid.x*.55+big.y*.5)*step(-.95,vWP.y)*up;float w=smoothstep(-.6,-1.05,vWP.y);vec3 dirt=vec3(.17,.125,.078)*(d.z*1.9+.15)*(.7+.6*mid.y);diffuseColor.rgb=mix(dirt,vec3(.1,.16,.045)*(g.z*1.9+.15),gr);d=mix(d,g,gr);diffuseColor.rgb*=1.-.5*w;gRough=mix(.95,.28,w);bs=1.4*(1.-w*.6);}
  if(sf!=6){gBump+=(up>.5?vec3(d.x-.5,0.,d.y-.5):vec3(0.,d.y-.5,0.))*2.*bs;}
  float pud=smoothstep(.44,.6,sf_(10.,p*.052+.17).x*1.12);
  gWet=sf==6?0.:uWet*up*(sf==0?mix(.38,1.,pud):sf==1||sf==5?mix(.22,.85,pud):.12);
  diffuseColor.rgb*=1.-.5*gWet;gRough=mix(gRough,sf==0?.1:.16,gWet);gBump*=1.-.85*gWet;
  gRip=vec2(0.);if(uWet>.05){vec2 rp=fract(p*1.7)-.5;vec2 ri=floor(p*1.7);float rt=fract(uTime*1.3+h21(ri));float rd=length(rp-(h21(ri+3.)-.5)*.4);float ring=smoothstep(.05,.0,abs(rd-rt*.45))*(1.-rt)*uRain*fd;
  gRip=((d.xy-.5)*(1.-pud)*.05+rp*ring*.12);}
  `).replace('#include <roughnessmap_fragment>','float roughnessFactor=gRough;').replace('#include <normal_fragment_maps>',BUMP)
  .replace('#include <opaque_fragment>',`
  if(uReflOn>.5&&gWet>.02){float flat0=1.-smoothstep(.4,1.4,abs(vWP.y));vec2 ruv=vRefl.xy/vRefl.w+gRip;vec3 vd=normalize(cameraPosition-vWP);float fre=.05+.95*pow(1.-clamp(vd.y,0.,1.),3.2);
    float bl=mix(.02,.004,gWet);vec3 rc=texture2D(uRefl,ruv).rgb*.34+texture2D(uRefl,ruv+vec2(0.,bl)).rgb*.22+texture2D(uRefl,ruv-vec2(0.,bl)).rgb*.22+texture2D(uRefl,ruv+vec2(.004,bl*2.3)).rgb*.11+texture2D(uRefl,ruv-vec2(.004,bl*2.3)).rgb*.11;
    outgoingLight=mix(outgoingLight,min(rc,vec3(6.)),clamp(gWet*gWet*fre*flat0*.95,0.,.85));}
  #include <opaque_fragment>`);};

export const markMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.75,polygonOffset:true,polygonOffsetFactor:0,polygonOffsetUnits:-4,transparent:true,opacity:0.85,depthWrite:false});
markMat.onBeforeCompile=s=>{link(s);s.vertexShader='varying vec3 vWP;\n'+s.vertexShader.replace('#include <worldpos_vertex>',WPOS_V);s.fragmentShader='varying vec3 vWP;uniform float uWet;\n'+SURF+s.fragmentShader.replace('#include <color_fragment>','#include <color_fragment>\ngBump=vec3(0.);gAO=1.;vec4 d=sf_(0.,vWP.xz*.34);float wr=sf_(10.,vWP.xz*.21).x*.6+sf_(10.,vWP.xz*1.7).x*.5;diffuseColor.a*=smoothstep(.78,.46,wr)*.9+.06;diffuseColor.rgb*=.5+d.z*.9;').replace('#include <roughnessmap_fragment>','float roughnessFactor=mix(.75,.2,uWet);');};
export const glassMat=new THREE.MeshStandardMaterial({color:0xbfe9f0,roughness:0.05,metalness:0.1,transparent:true,opacity:0.22,depthWrite:false,side:THREE.DoubleSide,envMapIntensity:1.4});
/** Additive pools of light painted on the ground under lamps and signs. */
export const glowMat=new THREE.ShaderMaterial({transparent:true,depthWrite:false,blending:THREE.AdditiveBlending,polygonOffset:true,polygonOffsetFactor:0,polygonOffsetUnits:-6,uniforms:{uNight:U.uNight,uWet:U.uWet},
  vertexShader:'attribute vec3 color;attribute vec2 uv2x;varying vec3 vC;varying vec2 vU;varying float vD;void main(){vC=color;vU=uv2x;vec4 m=viewMatrix*vec4(position,1.);vD=-m.z;gl_Position=projectionMatrix*m;}',
  fragmentShader:'varying vec3 vC;varying vec2 vU;varying float vD;uniform float uNight;void main(){float d=clamp(1.-length(vU),0.,1.);float a=d*d*uNight*.32*(1.-smoothstep(150.,420.,vD));if(a<.003)discard;gl_FragColor=vec4(vC*a,1.);}'});
/** Instanced props and all the small modelled things. */
const propPatch=(s:any)=>{link(s);
  s.vertexShader='attribute float aEm;varying float vEm;varying vec3 vLP;varying vec3 vLN;\n'+s.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvEm=aEm;vLP=position;vLN=normal;');
  s.fragmentShader='varying float vEm;varying vec3 vLP;varying vec3 vLN;uniform float uNight,uWet;\n'+SURF+s.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
   gBump=vec3(0.);gAO=1.;vec3 an=abs(vLN);vec2 pu=an.y>.6?vLP.xz:an.x>an.z?vLP.zy:vLP.xy;vec4 d=sf_(1.,pu*1.1);float red=diffuseColor.r/max(diffuseColor.b,.01);bool wood=red>2.1&&diffuseColor.r<.62&&diffuseColor.g>diffuseColor.r*.3&&diffuseColor.g<diffuseColor.r*.78;if(wood)d=sf_(7.,pu.yx*.7);diffuseColor.rgb*=mix(1.,d.z*2.,wood?.85:.45);float wear=smoothstep(.5,.72,sf_(10.,pu*.45).x);diffuseColor.rgb*=1.-.16*wear;`)
   .replace('#include <roughnessmap_fragment>','float roughnessFactor=mix(roughness*(.72+.45*d.w),.2,uWet*.5*step(.5,vLN.y));').replace('#include <emissivemap_fragment>','totalEmissiveRadiance+=vColor*vEm*uNight;');};
export const propMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.62,envMapIntensity:1});propMat.onBeforeCompile=propPatch;
/** Same look, flagged for the temporal filter as attached to the player or moving on its own. */
export const gearMat=propMat.clone();gearMat.defines={...gearMat.defines,G_CLS:'.5'};gearMat.onBeforeCompile=propPatch;
export const moveMat=propMat.clone();moveMat.defines={...moveMat.defines,G_CLS:'.25'};moveMat.onBeforeCompile=propPatch;
export const leafMat=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.6,side:THREE.DoubleSide,envMapIntensity:0.55});
const sway=`#include <begin_vertex>
#ifdef USE_INSTANCING
vec2 ip=vec2(instanceMatrix[3][0],instanceMatrix[3][2]);
#else
vec2 ip=vec2(0.);
#endif
float sw=max(0.,transformed.y-.6);sw=sw*sw*.0032*(.4+uWind*2.2);transformed.x+=sin(uTime*1.4+ip.x*.3+transformed.y*.3)*sw+uWind*sw*1.2;transformed.z+=cos(uTime*1.1+ip.y*.3+transformed.x*.8)*sw;
if(aLf.z>.5){float fl=sin(uTime*(3.+uWind*4.)+position.x*3.1+position.z*2.3+ip.x)*.03*(.3+uWind);transformed+=vec3(fl,fl*.6,-fl);}`;
// aLf = (u, v, sprite). Sprite 0 is solid wood; 1-4 index the leaf atlas.
const LV='attribute vec3 aLf;varying vec3 vLf;uniform float uTime,uWind;\n';
const LF=`if(vLf.z>.5){float k=vLf.z-1.;vec4 lt=texture2D(uLeaf,(clamp(vLf.xy,.004,.996)+vec2(mod(k,2.),floor(k*.5+.01)))*.5);float lod=length(fwidth(vLf.xy))*512.;if(lt.a*(1.+.16*log2(max(lod,1.)))<.42)discard;`;
leafMat.onBeforeCompile=s=>{link(s);s.vertexShader=LV+'varying vec3 vLP;varying vec3 vLNw;\n'+s.vertexShader.replace('#include <begin_vertex>',sway+'\nvLf=aLf;vLP=position;vLNw=normal;');
  s.fragmentShader='varying vec3 vLf;varying vec3 vLP;varying vec3 vLNw;uniform sampler2D uLeaf;\n'+SURF+s.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>\ngBump=vec3(0.);gAO=1.;float isL=0.;${LF}isL=1.;diffuseColor.rgb*=lt.rgb*lt.rgb*1.9;}else{vec4 d=sf_(9.,vec2(atan(vLP.x,vLP.z)*.9,vLP.y*.5));diffuseColor.rgb*=.35+d.z*1.5;}`)
  .replace('#include <normal_fragment_begin>','#include <normal_fragment_begin>\nif(isL>.5){normal=normalize(vNormal);nonPerturbedNormal=normal;}')
  .replace('#include <lights_fragment_end>','#include <lights_fragment_end>\n#if NUM_DIR_LIGHTS>0\nif(isL>.5){float bk=pow(clamp(dot(-geometryViewDir,directionalLights[0].direction)*.5+.5,0.,1.),3.)+.35*clamp(dot(-normal,directionalLights[0].direction),0.,1.);reflectedLight.directDiffuse+=directionalLights[0].color*gSunVis*diffuseColor.rgb*vec3(1.05,1.15,.45)*bk*.26;}\n#endif');};
/** Depth-only versions for the static shadow map. */
export const leafDepth=new THREE.MeshBasicMaterial({colorWrite:false,side:THREE.DoubleSide,fog:false});
leafDepth.onBeforeCompile=s=>{link(s);s.vertexShader=LV+s.vertexShader.replace('#include <begin_vertex>',sway+'\nvLf=aLf;');s.fragmentShader='varying vec3 vLf;uniform sampler2D uLeaf;\n'+s.fragmentShader.replace('#include <color_fragment>','#include <color_fragment>\n'+LF+'}');};

export const waterMat=new THREE.ShaderMaterial({transparent:true,uniforms:{...U,gSunFog:G.gSunFog,uFogCol:{value:new THREE.Color()},uFogD:{value:0.001}},
  vertexShader:'attribute float aDepth;varying float vD;varying vec3 vW;varying vec4 vRefl;uniform mat4 uReflMat;uniform float uTime;void main(){vD=aDepth;vec3 p=position;float k=smoothstep(.3,3.,aDepth);p.y+=(sin(p.x*.12+uTime*.9)*.16+sin(p.z*.17+p.x*.05+uTime*1.2)*.12)*k;vW=p;vRefl=uReflMat*vec4(p.x,-p.y*0.+0.,p.z,1.);gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}',
  fragmentShader:NOISE+FOG_GLSL+`varying float vD;varying vec3 vW;varying vec4 vRefl;uniform vec3 gSunFog;uniform highp sampler2DArray uSurf;uniform float uTime,uNight,uReflOn,uRain,uFogD;uniform vec3 uSkyTop,uSkyHor,uSunDir,uSunCol,uFogCol;uniform sampler2D uRefl;
  void main(){vec2 p=vW.xz;float e=.35;
   #define HT(q) (texture(uSurf,vec3((q)*.034+vec2(uTime*.012,uTime*.007),10.)).x*1.7+texture(uSurf,vec3((q)*.14-vec2(uTime*.03,uTime*.006),10.)).x*.6)
   float h0=HT(p);vec3 n=normalize(vec3(h0-HT(p+vec2(e,0.)),.62,h0-HT(p+vec2(0.,e))));
   vec3 v=normalize(cameraPosition-vW);float dist=length(cameraPosition-vW);n=normalize(mix(n,vec3(0,1,0),smoothstep(60.,500.,dist)*.7));
   float f=.03+.97*pow(1.-max(dot(n,v),0.),5.);vec3 r=reflect(-v,n);r.y=abs(r.y);
   vec3 sky=mix(uSkyHor,uSkyTop,smoothstep(0.,.55,r.y));
   if(uReflOn>.5){vec2 ruv=vRefl.xy/vRefl.w+n.xz*.05;vec3 rc=min(texture2D(uRefl,ruv).rgb,vec3(5.));sky=mix(sky,rc,.75);}
   float day=1.-uNight;vec3 deep=mix(vec3(.004,.02,.05),vec3(.012,.13,.2),day),sh=mix(vec3(.02,.09,.13),vec3(.12,.46,.46),day);
   if(vW.x<-190.){deep=mix(vec3(.01,.02,.02),vec3(.1,.16,.09),day);sh=mix(vec3(.02,.03,.03),vec3(.24,.27,.15),day);}
   vec3 c=mix(sh,deep,smoothstep(.0,3.2,vD+h0*.4));c=mix(c,sky,clamp(f*1.1,0.,1.));
   float sp=pow(max(dot(r,uSunDir),0.),260.)*3.+pow(max(dot(r,uSunDir),0.),24.)*.18;c+=uSunCol*sp;
   float fo=smoothstep(.62,.0,vD+sin(uTime*.7+texture(uSurf,vec3(p*.012,10.)).x*8.)*.22)*smoothstep(.36,.6,texture(uSurf,vec3(p*.21+uTime*.02,10.)).x+.1);c=mix(c,vec3(.95,.98,1.)*(.25+.75*day),fo*.85*step(-190.,vW.x));
   float a=mix(.72,.97,smoothstep(0.,2.,vD));a=max(a,f);vec4 fz=fogAt(vW-cameraPosition,uFogD,uFogCol,uSunDir,gSunFog);float fg=fz.a;c=mix(c,fz.rgb,fg);
   gl_FragColor=vec4(c,clamp(a+fg,0.,1.));}`});
