import * as THREE from 'three';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { ShaderPass } from 'three/addons/postprocessing/ShaderPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { scene, camera } from './env';
export const grade={uniforms:{tDiffuse:{value:null},uVig:{value:0.32},uHurt:{value:0},uSat:{value:1.12},uT:{value:0},uBoost:{value:0},uMode:{value:0},uGray:{value:0}},
  vertexShader:'varying vec2 vUv;void main(){vUv=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
  fragmentShader:`varying vec2 vUv;uniform sampler2D tDiffuse;uniform float uVig,uHurt,uSat,uT,uBoost,uMode,uGray;
  void main(){vec2 c=vUv-.5;float r=dot(c,c);vec2 o=c*r*(.004+uBoost*.05);vec3 k=vec3(texture2D(tDiffuse,vUv-o).r,texture2D(tDiffuse,vUv).g,texture2D(tDiffuse,vUv+o).b);if(any(isnan(k)))k=vec3(.05);
   if(uBoost>.01){vec3 b=vec3(0.);for(int i=1;i<6;i++)b+=texture2D(tDiffuse,vUv-c*float(i)*.012*uBoost*smoothstep(.02,.3,r)).rgb;k=mix(k,b/5.,.6*uBoost);}
   float l=dot(k,vec3(.2126,.7152,.0722));k=mix(vec3(l),k,uSat*(1.-uGray));
   k=mix(k,k*vec3(.96,.97,1.1),smoothstep(.35,.0,l)*.6);k=mix(k,k*vec3(1.05,1.01,.94),smoothstep(.4,1.,l)*.6);
   k*=1.-uVig*smoothstep(.12,.62,r*1.5);k=mix(k,vec3(.75,.05,.1)*(l+.25),uHurt*smoothstep(.05,.5,r));
   if(uMode>.5&&uMode<1.5){k=vec3(k.r*.625+k.g*.375,k.r*.4+k.g*.6,k.b*.85+k.g*.15)+vec3(0.,0.,(k.r-k.g)*.55);}
   else if(uMode>1.5&&uMode<2.5){k=vec3(k.r*.82+k.b*.18*.5,k.g*.9+.1*k.b,k.b+(k.r-k.g)*.6);}
   else if(uMode>2.5){k=vec3(k.r+(k.b-k.g)*.35,k.g*.85+k.b*.15,k.b*.55+k.g*.45);}
   gl_FragColor=vec4(max(k,0.),1.);}`};
export let composer:EffectComposer,bloom:UnrealBloomPass,gradeU:any;
export function initPost(r:THREE.WebGLRenderer,w:number,h:number,msaa:number,useBloom:boolean){
  composer?.dispose();
  const rt=new THREE.WebGLRenderTarget(w,h,{type:THREE.HalfFloatType,samples:msaa});
  composer=new EffectComposer(r,rt);composer.addPass(new RenderPass(scene,camera));
  bloom=new UnrealBloomPass(new THREE.Vector2(w/2,h/2),0.42,0.55,1.15);const hp=(bloom as any).materialHighPassFilter;hp.fragmentShader=hp.fragmentShader.replace(/vec4 texel = texture2D\( tDiffuse, vUv \);/,'vec4 texel = texture2D( tDiffuse, vUv );if(any(isnan(texel))||any(isinf(texel)))texel=vec4(0.);texel=min(texel,vec4(60.));');hp.needsUpdate=true;bloom.enabled=useBloom;composer.addPass(bloom);
  const g=new ShaderPass(grade as any);gradeU=g.uniforms;composer.addPass(g);composer.addPass(new OutputPass());
}
