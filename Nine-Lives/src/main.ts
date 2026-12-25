/** Boot, frame loop, quality settings, menu stage, respawns. */
import * as THREE from 'three';
import { S, OPT, PRESET, Save, writeSave, fresh, cash, stat, readSave, saveOpt, store } from './core/state';
import { bus, clamp, clamp01, damp, dist2, R, money } from './core/util';
import { initInput, pollInput, endInput, pressed, consume, inp, lock, fake, down } from './core/input';
import { W } from './systems/ctx';
import { generate, landmarks, interiors, props, roofs, sardines, pois } from './world/city';
import { buildWorld, world, stream } from './world/geo';
import { initProps, propGroup, updateProps } from './world/props';
import { scene, camera, sun, env, setWeather, updateEnv, setLightPool, renderMirror, mirror, headA } from './world/env';
import { initPost, composer, bloom, gradeU } from './world/post';
import { initPhysics, physStats, stepPhysics } from './systems/physics';
import { initFx, updateFx, fx } from './systems/fx';
import { initPlay, updatePlay, own, prompt } from './systems/play';
import { Combat } from './systems/combat';
import { Player } from './entities/player';
import { vehGroup, vehicles, Vehicle } from './entities/vehicle';
import { crowd, Npc, makeGang } from './entities/npc';
import { traffic, unseat, newAI } from './systems/traffic';
import { clearWanted, setStars, heliInfo } from './systems/police';
import { cam, updateCam } from './systems/cam';
import { initAudio, audioReady, updateLoops, updateMusic, music, radio, ears, setDuck, suspend, snd, probe } from './systems/audio';
import { paintMap, nav } from './ui/map';
import * as UI from './ui/ui';
import { M, startMission, updateMission, inScene, abort } from './systems/mission';
import { STORY, resetVault, openVault } from './data/story';
import * as A from './systems/activities';
import { terrain, districtAt, D, isWater, X, Z } from './world/terrain';
import { floorAt, boxes, ceilAt } from './world/collide';

const canvas=document.getElementById('c') as HTMLCanvasElement;let r:THREE.WebGLRenderer;let dyn=1,vw=0,vh=0,built=false;
function detect(){if(store.get('ninelives.opt'))return;const g=r.getContext(),e=g.getExtension('WEBGL_debug_renderer_info'),n=String(e?g.getParameter(e.UNMASKED_RENDERER_WEBGL):'').toLowerCase();const p=/swiftshader|llvmpipe|software/.test(n)?'low':/intel|mali|adreno|uhd|iris/.test(n)?'medium':/apple|rtx|rx \d{4}|radeon pro/.test(n)?'high':'high';OPT.preset=p;Object.assign(OPT,PRESET[p]);saveOpt();}
let lights=-1,sh=-1;
function apply(){const lo=OPT.preset==='low',dpr=Math.min(devicePixelRatio||1,lo?1:1.5);const w=Math.max(320,Math.round(innerWidth*dpr*OPT.scale*dyn)),h=Math.max(200,Math.round(innerHeight*dpr*OPT.scale*dyn));if(w!==vw||h!==vh||!built){r.setSize(w,h,false);if(!built)initPost(r,w,h,lo?0:4,OPT.bloom);else composer.setSize(w,h);vw=w;vh=h;built=true;}
  bloom.enabled=OPT.bloom;bloom.resolution.set(w/2,h/2);mirror.on=OPT.mirror;camera.aspect=innerWidth/innerHeight;camera.far=1500;camera.updateProjectionMatrix();
  if(sh!==OPT.shadows){sh=OPT.shadows;sun.castShadow=sh>0;const s=[512,1024,2048,4096][sh];sun.shadow.mapSize.set(s,s);sun.shadow.map?.dispose();sun.shadow.map=null;}
  const n=lo?2:OPT.shadows>=3?10:OPT.shadows>=2?7:4;if(n!==lights){lights=n;setLightPool(n);}crowd.max=lo?18:OPT.shadows>=2?42:34;traffic.max=lo?11:OPT.shadows>=2?22:17;traffic.parked=lo?10:OPT.shadows>=2?22:16;gradeU.uMode.value=OPT.color;}
bus.on('options',apply);addEventListener('resize',()=>built&&apply());
/* ---------- menu stage ---------- */
const stage={x:0,y:0,z:0,yaw:0,t:0,preview:false};
function menuStage(){const c=roofs.filter(q=>q.y>17&&q.y<30&&q.x>20&&q.x<260&&q.z>20&&q.z<190&&q.w>6&&q.l>6).sort((a,b)=>(a.z-a.l/2-a.y*3)-(b.z-b.l/2-b.y*3))[0]||roofs[0];const p=W.p,bz=c.z-c.l/2+0.75;const y=floorAt(c.x,bz,c.y+2,0.12);p.place(c.x,y,bz);stage.x=c.x;stage.z=bz;stage.y=y;}
function menuCam(dt:number){stage.t+=dt;const p=W.p;p.x=stage.x;p.z=stage.z;p.y=stage.y;p.vx=p.vy=p.vz=0;p.car=null;p.frozen=true;
  if(stage.preview){p.yaw=Math.PI+stage.t*0.55;p.sitting=false;const k=1.12+p.a.shape.s*0.22;cam.cut={p:[p.x+0.3,p.y+0.95*k,p.z+3.1*k],t:[p.x+0.2,p.y+0.4,p.z],d:1,e:1,fov:34};}
  else{p.yaw=Math.PI-0.5;p.sitting=true;const a=stage.t*0.05;cam.cut={p:[p.x+0.6+Math.sin(a)*0.3,p.y+0.75+Math.sin(a*1.7)*0.08,p.z+2.5],t:[p.x-0.75,p.y+0.95,p.z-0.75],d:1,e:1,fov:50};}}
UI.hooks.preview=(c,coat,hat,gl,out)=>{stage.preview=true;S.d.cat=c;S.d.coat=coat;S.d.hat=hat;S.d.glasses=gl;S.d.outfit=out;W.p.build();};
UI.hooks.previewEnd=()=>{stage.preview=false;};
function clearCity(){for(const v of [...vehicles]){if(v.driver&&!v.driver.isPlayer)(v.driver as Npc).remove?.();v.remove();}for(const n of [...W.npcs])n.remove();own.length=0;Combat.clear();}
UI.hooks.start=async(slot,s,isNew)=>{await UI.fade(1,350);UI.popAll();clearCity();stage.preview=false;S.slot=slot;S.d=JSON.parse(JSON.stringify(s));cam.cut=null;W.cut=false;clearWanted(false);W.act=null;W.time=S.d.time;env.hour=S.d.hour;env.day=S.d.day;setWeather(isNew||R()<0.6?'clear':'rain',true);
  const p=W.p;if(p.koT>0)p.revive(p.x,p.y,p.z);p.frozen=false;p.sitting=false;p.hide=null;p.build();Object.assign(p.s,{sit:0,sleep:0,ko:0,talk:0});Combat.select(S.d.weapons.includes(S.d.wpn)?S.d.wpn:'claws');
  const y=floorAt(S.d.x,S.d.z,S.d.y+0.7,0.15);p.place(S.d.x,Math.max(y,isFinite(S.d.y)?Math.min(S.d.y,y+1):y),S.d.z,isNew?-Math.PI/2:0);p.hp=clamp(S.d.hp||p.maxHp,20,p.maxHp);if(isNew)p.hp=p.maxHp;p.stam=p.maxStam;p.abilCd=0;cam.yaw=isNew?Math.PI:0;cam.pitch=0.2;cam.init=false;stream(p.x,p.z,330,99);
  S.mode='play';inp.gate=true;lock();initAudio();music.mood='explore';if(isNew){writeSave();W.cut=true;UI.letterbox(true);intro={i:0,t:0};introShot();}if((s as any).recovered)UI.toast('Save recovered','The main file was damaged, so the backup was used.');UI.fade(0,700);};
UI.hooks.quit=async()=>{await UI.fade(1,300);if(M.cur)abort();if(W.act)bus.emit('abort');else{UI.snap();writeSave();}toMenu();UI.fade(0,600);};
function toMenu(){if(W.p.car)W.p.exit(true);clearCity();clearWanted(false);S.d=JSON.parse(JSON.stringify(S.d));env.hour=19.55;setWeather('clear',true);menuStage();stream(stage.x,stage.z,330,99);music.mood='menu';radio.on=false;S.mode='menu';UI.mainMenu();}
/* ---------- opening ---------- */
let intro:{i:number,t:number}|null=null,van:Vehicle=null;
const SHOTS=[{d:6.2,s:'Port Clawdia. Population: everyone. All of them animals, most of them parked badly.',c:()=>({p:[330,95,430],t:[90,30,-160],p2:[230,80,380],t2:[60,34,-180]})},{d:5.6,s:'Three gangs run the city. Nobody runs it well.',c:()=>({p:[X[6]+3,3.2,Z[7]+30],t:[X[6]-1,9,Z[5]],p2:[X[6]+3,2.2,Z[7]-14],t2:[X[6]-1,8,Z[5]-30]})},{d:5.4,s:'You arrived this morning. The fish truck did not stop.',c:()=>{const p=W.p;return{p:[p.x-1.9,1.0,p.z-4.4],t:[p.x-0.3,1.3,p.z+1.5],p2:[p.x-1.3,0.75,p.z-2.7],t2:[p.x,0.5,p.z]};}}];
function introShot(){const s=SHOTS[intro.i],c=s.c();cam.cut={...c,d:s.d,e:0,fov:44};intro.t=s.d;UI.sub('!',s.s,s.d);if(intro.i===2){const p=W.p;p.y+=4.2;p.ground=false;p.vy=2;p.vz=-3.2;p.peak=p.y;p.yaw=Math.PI;van=new Vehicle('van',X[6]-2.6,p.z+1,Math.PI,0x2fb8ac);van.vz=-15;van.lights=true;snd.horn(p,0.8);setTimeout(()=>snd.meow(W.p,W.p.def.voice,'angry'),350);}}
function introTick(dt:number){intro.t-=dt;if(van){van.ai=null;van.thr=0.55;van.parked=false;}const skip=pressed('use')||pressed('pause'),nx=pressed('jump')||pressed('fire');for(const a of ['use','jump','fire','pause'])if(pressed(a))consume(a);if(skip||nx||intro.t<=0){intro.i=skip?3:intro.i+1;if(intro.i<3)introShot();else{intro=null;cam.cut=null;W.cut=false;UI.letterbox(false);UI.sub('','',0);cam.yaw=Math.PI;cam.init=false;if(van){van.thr=0;van.parked=true;if(vehicles.includes(van))van.remove();van=null;}const p=W.p;p.y=floorAt(p.x,p.z,p.y,0.15);UI.toast('Welcome to Port Clawdia','The gold marker on your map is Olive. She has a room.',7);}}}
/* ---------- knocked out ---------- */
let down_=0;bus.on('wasted',()=>{if(M.cur)return;S.d.lives--;const last=S.d.lives<=0;UI.big(last?'Nine down':'Knocked out',last?'That was the last one. The vet has a machine for this. It is expensive.':S.d.lives+' of 9 lives left.','#ff4f5a',4);snd.fail();down_=3.6;});
bus.on('respawn',respawn);async function respawn(){down_=0;await UI.fade(1,500);const last=S.d.lives<=0,fee=last?Math.round(S.d.money*0.3)+500:Math.min(Math.round(S.d.money*0.08)+50,1500);if(last)S.d.lives=9;clearWanted(false);Combat.clear();const v=interiors.find(i=>i.id==='vet'),q=v.at(0,3);W.p.revive(q.x,v.y+0.05,q.z);cam.init=false;cash(-Math.min(fee,S.d.money),'Vet bill');stat('vet');UI.snap();writeSave();UI.fade(0,700);UI.toast('Patched up',`The vet charged ${money(fee)}${last?' and gave you nine fresh lives':''}. No cone this time.`);}
bus.on('unlock',()=>{if(S.mode==='play'&&!UI.anyScreen()&&!(window as any).__auto)UI.pause();});document.addEventListener('visibilitychange',()=>{suspend(document.hidden);if(document.hidden&&S.mode==='play'&&!UI.anyScreen())UI.pause();});
canvas.addEventListener('click',()=>{initAudio();if(S.mode==='play'&&!UI.anyScreen())lock();});addEventListener('pointerdown',()=>initAudio());addEventListener('keydown',()=>initAudio());
/* ---------- frame ---------- */
let last=0,acc=0,fpsN=0,fpsT=0,fps=60,slow=0,fast=0,strT=0;export const perf={fps:60,cpu:0,calls:0,tris:0,frames:0};
const focus=new THREE.Vector3();
function step(dt:number){
  pollInput(dt);if(cam.photo)UI.photoTick();const wheel=S.mode==='play'&&UI.updateWheel();const mode=S.mode;let g=dt;
  if(W.hitstop>0){W.hitstop-=dt;g=dt*0.06;}else if(wheel)g=dt*0.2;W.dt=g;
  UI.menuNav(dt);
  if(mode==='play'&&!UI.anyScreen()&&!inScene()&&!intro){if(pressed('pause')){consume('pause');UI.pause();}else if(pressed('map')&&!W.cut){consume('map');UI.openMap();}else if(pressed('phone')&&!cam.photo&&!W.cut&&W.p.koT<=0){consume('phone');UI.openPhone();}}
  const p=W.p;
  if(mode==='menu'){W.time+=dt;menuCam(dt);updatePlay(dt);p.x=stage.x;p.y=stage.y;p.z=stage.z;env.lock=true;}
  else if(S.mode==='play'){env.lock=false;if(intro)introTick(dt);updateMission(g);updatePlay(g);A.updateActivities(g);A.achievements(dt);if(down_>0){down_-=dt;if(down_<=0)respawn();}}
  if(S.mode==='play'||mode==='menu')updateCam(dt);
}
function frame(t:number){requestAnimationFrame(frame);if(!last)last=t;let dt=(t-last)/1000;if(OPT.fps&&dt<1/OPT.fps-0.002)return;last=t;const raw=dt;dt=Math.min(dt,0.05);const c0=performance.now();
  try{step(dt);render(dt);}catch(e){console.error(e);}
  endInput();perf.cpu=damp(perf.cpu,performance.now()-c0,4,dt);perf.frames++;fpsN++;fpsT+=raw;if(fpsT>0.5){fps=fpsN/fpsT;perf.fps=fps;fpsN=0;fpsT=0;UI.fpsText(Math.round(fps)+' fps');
    if(OPT.preset!=='custom'&&S.mode==='play'&&!document.hidden){if(fps<27)slow++;else slow=0;if(fps>(OPT.fps||60)*0.93)fast++;else fast=0;if(slow>5&&dyn>0.62){dyn=Math.max(0.62,dyn-0.1);slow=0;apply();}else if(fast>24&&dyn<1){dyn=Math.min(1,dyn+0.06);fast=0;apply();}}}}
function render(dt:number){const p=W.p,q=p.pos,ind=!!W.interior&&!p.car;const paused=S.mode==='pause'||S.mode==='ui';
  focus.set(q.x+Math.sin(cam.yaw)*18,q.y||0,q.z+Math.cos(cam.yaw)*18);if(S.mode==='menu')focus.set(stage.x,stage.y,stage.z-14);strT-=dt;if(strT<=0){strT=0.1;stream(q.x,q.z,330*OPT.draw,1);}
  camera.updateMatrixWorld();updateProps(camera.position.x,camera.position.z,camera,OPT.draw);if(!paused)updateFx(dt*(W.hitstop>0?0.1:1));
  const v=p.car;if(v&&env.night>0.25&&!v.dead){headA.position.set(v.x+v.fx*v.d.L*0.45,v.y+0.75,v.z+v.fz*v.d.L*0.45);headA.target.position.set(v.x+v.fx*16,v.y-0.6,v.z+v.fz*16);headA.intensity=75*env.night;}else headA.intensity=0;
  updateEnv(paused?0:dt,focus,r,OPT.shadows>=2?58:44,ind,1200*OPT.draw);
  if(gradeU){gradeU.uHurt.value=damp(gradeU.uHurt.value,S.mode==='menu'?0:clamp01(p.hurtT*1.4+(p.hp<p.maxHp*0.28?0.35+0.15*Math.sin(W.time*5):0)),8,dt);gradeU.uBoost.value=damp(gradeU.uBoost.value,(v&&v.boost>0?0.8:0)+(p.def.abil==='zoomies'&&p.abilT>0?0.6:0)+(v?clamp01((v.speed-26)/26)*0.35:0),6,dt);gradeU.uGray.value=damp(gradeU.uGray.value,p.koT>0?0.85:0,3,dt);}
  r.info.reset();renderMirror(r,vw,vh,q.x>470||q.z>430||q.x<-250&&q.z>120);composer.render();perf.calls=r.info.render.calls;perf.tris=r.info.render.triangles;
  UI.updateHud(dt);
  if(audioReady()){const f=cam.yaw;ears.x=camera.position.x;ears.y=camera.position.y;ears.z=camera.position.z;ears.rx=-Math.cos(f);ears.rz=Math.sin(f);const sea=clamp01(1-Math.min(Math.abs(700-q.x),Math.abs(620-q.z),Math.max(0,q.x+250))/170);const act=S.mode==='play';
    updateLoops(dt,{rain:env.rain,sea,wind:0.2+clamp01((q.y-8)/60)*0.8+env.rain*0.2,city:(1-sea*0.5)*0.8,night:env.night*(env.rain<0.2?1:0),inside:env.inside,eng:act&&v&&!v.dead?v:null,skid:act&&v?v.slip:0,purr:act&&p.purrT>0.35?1:0,speed:act?(v?v.speed:Math.hypot(p.vx,p.vz)):0,fire:0});
    if(S.mode==='play'&&!M.cur&&!W.act)music.mood=W.wanted.stars>0?'chase':W.combat>0.5?'combat':'explore';updateMusic(dt);setDuck(inScene()?0.45:paused?0.35:1);}
  void acc;}
/* ---------- boot ---------- */
async function boot(){
  try{r=new THREE.WebGLRenderer({canvas,powerPreference:'high-performance',antialias:false});}catch{document.getElementById('ltx').textContent='This game needs WebGL 2. Try a current version of Chrome, Edge or Firefox.';return;}
  r.info.autoReset=false;r.shadowMap.enabled=true;r.shadowMap.type=THREE.PCFSoftShadowMap;r.toneMapping=THREE.ACESFilmicToneMapping;r.toneMappingExposure=1;detect();
  const t0=performance.now();await UI.loading(0.08,'Waking the city...');await initPhysics();await UI.loading(0.2,'Laying streets...');generate();await UI.loading(0.4,'Stacking buildings...');buildWorld();await UI.loading(0.58,'Hiding sardines...');initProps();paintMap();
  await UI.loading(0.72,'Brushing fur...');S.d=fresh('biscuit');const saved=[0,1,2].map(readSave).filter(Boolean).sort((a,b)=>b.when-a.when)[0];if(saved){S.d.cat=saved.cat;S.d.coat=saved.coat;S.d.hat=saved.hat;S.d.glasses=saved.glasses;S.d.outfit=saved.outfit;}
  scene.add(world,propGroup,vehGroup);initFx();initPlay();W.p=new Player();W.p.build();Combat.init();initInput(canvas);M.defs=STORY();A.initActivities();apply();env.hour=19.55;setWeather('clear',true);env.lock=true;menuStage();stream(stage.x,stage.z,330,99);
  await UI.loading(0.88,'Tuning the radio...');menuCam(0.1);updateCam(0.016);render(0.016);await UI.loading(1,'Landing on feet...');perfBoot=performance.now()-t0;UI.mainMenu();UI.loaded();requestAnimationFrame(frame);
  (window as any).__game={S,W,OPT,M,UI,A,env,cam,fake,perf,vehicles,landmarks,interiors,pois,props,nav,traffic,crowd,prompt,Combat,scene,camera,sardines,roofs,X,Z,boot:perfBoot,setWeather,setStars,clearWanted,startMission,Vehicle,makeGang,floorAt,terrain,physStats,own,r,bus,probe,snd,radio,boxes,ceilAt,state:{writeSave,readSave},endInput,inScene,abort,step,render,openVault,resetVault,heliInfo,apply,mem:()=>({geo:r.info.memory.geometries,tex:r.info.memory.textures,npc:W.npcs.length,veh:vehicles.length})};}
bus.on('achievement',(id:string)=>(window as any).desktop?.achievement(id));
let perfBoot=0;boot();
void dist2;void unseat;void newAI;void stepPhysics;void fx;void D;void districtAt;void isWater;void terrain;void down;void PRESET;
