/** Surface detail baked once at start-up: tileable normal + albedo + roughness layers, and leaf sprites. One fetch replaces dozens of noise calls per pixel. */
import * as THREE from 'three';
import { rng } from '../core/util';
export const L={ASPHALT:0,CONCRETE:1,BRICK:2,STUCCO:3,GRASS:4,SAND:5,METAL:6,WOOD:7,TILE:8,DIRT:9,NOISE:10,PANEL:11};
const N=512,LAYERS=12;
const FS=`precision highp float;varying vec2 vUv;uniform int uL;
float h21(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
float pn(vec2 p,float P){vec2 i=floor(p),f=fract(p);f=f*f*f*(f*(f*6.-15.)+10.);vec2 a=mod(i,P),b=mod(i+1.,P);return mix(mix(h21(a),h21(vec2(b.x,a.y)),f.x),mix(h21(vec2(a.x,b.y)),h21(b),f.x),f.y);}
float pf(vec2 u,float P){float s=0.,a=.5;for(int i=0;i<5;i++){s+=a*pn(u*P+float(i)*0.,P);P*=2.;a*=.5;}return s;}
vec3 vor(vec2 u,float P){vec2 p=u*P,i=floor(p),f=fract(p);float a=9.,b=9.,id=0.;for(int y=-1;y<2;y++)for(int x=-1;x<2;x++){vec2 g=vec2(float(x),float(y)),c=mod(i+g,P);vec2 o=vec2(h21(c),h21(c+37.));float d=length(g+o-f);if(d<a){b=a;a=d;id=h21(c+11.);}else if(d<b)b=d;}return vec3(a,b,id);}
// x height, y albedo (.5 = neutral), z roughness
vec3 S(vec2 u){
 if(uL==0){vec3 v=vor(u,86.);vec3 w=vor(u+.37,40.);float st=smoothstep(.62,.15,v.x),b=smoothstep(.5,.1,w.x)*step(.55,w.z);float n=pf(u,6.);float ck=smoothstep(.035,.0,abs(pn(u*5.+pn(u*10.,10.)*.9,5.)-.5))*smoothstep(.45,.7,pn(u*3.+4.,3.));
   return vec3(st*.55+b*.5+n*.3-ck*1.4,.36+.2*n+st*(.02+.22*v.z)+b*.1*w.z-ck*.26,.95-st*.12-b*.08);}
 if(uL==1){float n=pf(u,5.),m=pf(u+.31,24.);vec3 v=vor(u,46.);float pit=smoothstep(.2,.05,v.x)*step(.72,v.z);return vec3(m*.5+n*.25-pit*.9,.4+.16*n+.09*m-pit*.16,.86+.1*m);}
 if(uL==2){vec2 g=u*vec2(8.,26.);float r=floor(g.y);g.x+=mod(r,2.)*.5;vec2 id=vec2(mod(floor(g.x),8.),r),f=fract(g);float n=pf(u,30.);vec2 e=vec2(.03,.085)+.02*(n-.5);float m=smoothstep(0.,.035,min(f.x,1.-f.x)-e.x*.7)*smoothstep(0.,.1,min(f.y,1.-f.y)-e.y*.7);float h=h21(id+3.);float d=h21(id+9.);
   return vec3(m*(1.1+.35*h)+n*.45,mix(.62,.36+.2*h-.13*step(.86,d)+.1*n,m)+.03*n,mix(.97,.8+.12*n,m));}
 if(uL==3){float a=pf(u,9.),b=pf(u+.5,34.);vec3 v=vor(u,60.);return vec3(a*.55+b*.5+.25*smoothstep(.6,.1,v.x),.42+.12*a+.06*b,.9+.06*b);}
 if(uL==4){float a=pf(u,8.),b=pn(vec2(u.x*130.,u.y*46.)+0.,1e4),c=pn(vec2(u.x*52.,u.y*140.),1e4);vec3 v=vor(u,64.);float bl=max(smoothstep(.45,0.,v.x),.0);return vec3(bl*1.2+a*.8,.3+.24*a+.3*bl*(.4+.6*v.z)*(.6+.4*b*c*2.),.93);}
 if(uL==5){float w=pf(u,4.);float r=sin((u.y*22.+w*2.2+sin(u.x*6.2831)*.25)*6.2831)*.5+.5;float g=h21(floor(u*512.));return vec3(r*.55+w*.8+g*.08,.45+.06*r+.08*(g-.5)+.06*w,.95);}
 if(uL==6){float s=pn(vec2(u.x*4.,u.y*300.),1e4),w=pf(u,6.);float ru=smoothstep(.56,.78,pf(u+.2,5.));vec2 f=fract(u*vec2(2.,2.));float sm=smoothstep(.0,.008,min(min(f.x,1.-f.x),min(f.y,1.-f.y)));return vec3(sm*.8+ru*pf(u,60.)*.8,.46+.05*s-.2*ru+.03*w-(1.-sm)*.2,.42+.4*ru+.1*s);}
 if(uL==7){float b=u.x*8.,i=floor(b),f=fract(b);float j=h21(vec2(i,3.));float g=pn(vec2(u.x*150.,u.y*7.+j*7.),1e4)*.6+pn(vec2(u.x*420.,u.y*16.),1e4)*.4;float e=smoothstep(.0,.05,min(f,1.-f));float cut=fract(u.y*2.+j);float c2=smoothstep(.0,.012,min(cut,1.-cut));return vec3(min(e,c2)*1.2+g*.35,(.34+.14*h21(vec2(i,floor(u.y*2.+j)))+.16*g)*mix(.45,1.,min(e,c2)),.72+.15*g);}
 if(uL==8){vec2 g=u*vec2(9.,7.);float r=floor(g.y);float f=fract(g.x);float b=sqrt(max(0.,1.-pow(f*2.-1.,2.)));float l=fract(g.y);float h=h21(vec2(floor(g.x),r));return vec3(b*2.2+(1.-l)*1.1,.32+.16*h+.12*b-.14*smoothstep(.86,1.,l)+.06*pf(u,20.),.85);}
 if(uL==9){float n=pf(u,6.);vec3 v=vor(u,18.);float p=smoothstep(.42,.12,v.x)*step(.6,v.z);return vec3(n*1.6+p*1.1+pf(u,40.)*.4,.34+.26*n+.12*p,.95-.1*p);}
 if(uL==11){vec2 f=fract(u*vec2(2.,4.));vec2 id=floor(u*vec2(2.,4.));float sm=smoothstep(.0,.012,min(min(f.x,1.-f.x),min(f.y,1.-f.y)));float n=pf(u,7.);return vec3(sm*1.1+pf(u,50.)*.12,mix(.3,.45+.05*h21(id)+.07*n,sm),.68+.15*n);}
 return vec3(0.);}
void main(){vec2 u=vUv;if(uL==10){gl_FragColor=vec4(pf(u,4.),pf(u+.5,8.),pf(u+.25,16.),pn(u*32.,32.));return;}
 float e=1./512.;vec3 s=S(u);float dx=S(u+vec2(e,0.)).x-s.x,dy=S(u+vec2(0.,e)).x-s.x;float k=uL==2?.62:uL==8?.34:uL==0?.5:uL==5?1.3:uL==4?.5:uL==3?.8:uL==7?.55:uL==11?.6:.55;
 vec2 n=clamp(-vec2(dx,dy)*k,-1.,1.);gl_FragColor=vec4(n*.5+.5,clamp(s.y,0.,1.),clamp(s.z,0.,1.));}`;
export let surfTex:THREE.DataArrayTexture;
export function bakeSurfaces(r:THREE.WebGLRenderer,aniso:number){
  const rt=new THREE.WebGLRenderTarget(N,N,{depthBuffer:false}),m=new THREE.ShaderMaterial({uniforms:{uL:{value:0}},vertexShader:'varying vec2 vUv;void main(){vUv=uv;gl_Position=vec4(position.xy,0.,1.);}',fragmentShader:FS,depthTest:false}),q=new THREE.Mesh(new THREE.PlaneGeometry(2,2),m),sc=new THREE.Scene(),cam=new THREE.Camera();q.frustumCulled=false;sc.add(q);
  const data=new Uint8Array(N*N*4*LAYERS);for(let i=0;i<LAYERS;i++){m.uniforms.uL.value=i;r.setRenderTarget(rt);r.render(sc,cam);r.readRenderTargetPixels(rt,0,0,N,N,data.subarray(i*N*N*4,(i+1)*N*N*4));}r.setRenderTarget(null);rt.dispose();m.dispose();q.geometry.dispose();
  const t=new THREE.DataArrayTexture(data,N,N,LAYERS);t.format=THREE.RGBAFormat;t.type=THREE.UnsignedByteType;t.wrapS=t.wrapT=THREE.RepeatWrapping;t.minFilter=THREE.LinearMipmapLinearFilter;t.magFilter=THREE.LinearFilter;t.generateMipmaps=true;t.anisotropy=aniso;t.needsUpdate=true;surfTex=t;return t;}
/** Leaf sprites: [0] broadleaf cluster, [1] palm frond, [2] hedge/bush cluster, [3] flowers. RGB = shade, A = coverage. */
export function leafAtlas(aniso:number){
  const S=512,c=document.createElement('canvas');c.width=S*2;c.height=S*2;const g=c.getContext('2d'),R=rng(77);
  g.fillStyle='rgba(120,120,120,0)';g.clearRect(0,0,c.width,c.height);
  const leaf=(x:number,y:number,a:number,l:number,w:number,sh:number,tint=0)=>{g.save();g.translate(x,y);g.rotate(a);const v=(k:number)=>Math.max(0,Math.min(255,k))|0;const gr=g.createLinearGradient(0,-w,0,w);gr.addColorStop(0,`rgb(${v(sh*1.12+tint)},${v(sh*1.12)},${v(sh*1.05)})`);gr.addColorStop(.48,`rgb(${v(sh+tint)},${v(sh)},${v(sh*.95)})`);gr.addColorStop(.52,`rgb(${v(sh*.8+tint)},${v(sh*.8)},${v(sh*.76)})`);gr.addColorStop(1,`rgb(${v(sh*.9+tint)},${v(sh*.9)},${v(sh*.86)})`);g.fillStyle=gr;g.beginPath();g.moveTo(0,0);g.quadraticCurveTo(l*.4,-w*1.25,l,0);g.quadraticCurveTo(l*.4,w*1.25,0,0);g.fill();g.restore();};
  // broadleaf: back to front, darker inside
  for(const [ox,oy,n,len,wd] of [[0,0,190,58,17],[0,S,260,40,15]] as number[][]){g.save();g.beginPath();g.rect(ox,oy,S,S);g.clip();
    g.strokeStyle='rgb(86,74,58)';g.lineWidth=5;for(let i=0;i<9;i++){const a=R()*6.28;g.beginPath();g.moveTo(ox+S/2,oy+S/2);g.quadraticCurveTo(ox+S/2+Math.cos(a+.3)*90,oy+S/2+Math.sin(a+.3)*90,ox+S/2+Math.cos(a)*180,oy+S/2+Math.sin(a)*180);g.stroke();}
    for(let i=0;i<n;i++){const k=i/n,a=R()*6.283,d=Math.sqrt(R())*S*(.41-.05*k);leaf(ox+S/2+Math.cos(a)*d,oy+S/2+Math.sin(a)*d,a+R.r(-1.3,1.3),len*R.r(.7,1.15),wd*R.r(.8,1.15),95+k*110+R.r(-22,22),R.r(-6,14));}g.restore();}
  // palm frond: tip at the top, stem at the bottom
  {const ox=S,cx=ox+S/2;g.strokeStyle='rgb(170,160,120)';g.lineWidth=9;g.beginPath();g.moveTo(cx,S);g.lineTo(cx,18);g.stroke();for(let i=0;i<62;i++)for(const s of [-1,1]){const t=i/61,y=S-14-t*(S-26),l=(S*.46)*Math.pow(Math.sin(Math.min(1,t*.86+.14)*Math.PI),.55)*R.r(.88,1.05);leaf(cx+s*2,y,s>0?-0.62-.4*t+R.r(-.07,.07):Math.PI+0.62+.4*t+R.r(-.07,.07),l,6.8,150+R.r(-34,40));}}
  // flowers
  {const ox=S,oy=S;for(let i=0;i<26;i++){const x=ox+R.r(50,S-50),y=oy+R.r(50,S-50),r=R.r(14,24);for(let k=0;k<5;k++)leaf(x,y,k*1.2566+i,r,r*.5,235);g.fillStyle='rgb(250,205,80)';g.beginPath();g.arc(x,y,r*.24,0,7);g.fill();}}
  // bleed colour under transparent pixels so mips do not darken the edges
  const im=g.getImageData(0,0,c.width,c.height),d=im.data;for(let q=0;q<4;q++){const x0=(q&1)*S,y0=(q>>1)*S;let a=0,b=0,e=0,n=0;for(let y=y0;y<y0+S;y+=3)for(let x=x0;x<x0+S;x+=3){const i=(y*S*2+x)*4;if(d[i+3]>200){a+=d[i];b+=d[i+1];e+=d[i+2];n++;}}for(let y=y0;y<y0+S;y++)for(let x=x0;x<x0+S;x++){const i=(y*S*2+x)*4;if(d[i+3]<24){d[i]=a/n*.8;d[i+1]=b/n*.8;d[i+2]=e/n*.8;}}}
  const t=new THREE.DataTexture(new Uint8Array(d.buffer.slice(0)),S*2,S*2,THREE.RGBAFormat);t.flipY=false;t.minFilter=THREE.LinearMipmapLinearFilter;t.magFilter=THREE.LinearFilter;t.generateMipmaps=true;t.anisotropy=aniso;t.needsUpdate=true;return t;}
