/** Five-paw wanted system: crimes need a witness, then patrols escalate to SWAT and a helicopter. */
import * as THREE from 'three';
import { caster } from '../world/light';
import { W, shake } from './ctx';
import { perk, S, stat, skill, lvl, OPT } from '../core/state';
import { bus, clamp, clamp01, damp, dist2, R, wrapA } from '../core/util';
import { Npc, makeGang, witnesses } from '../entities/npc';
import { Vehicle, vehicles } from '../entities/vehicle';
import { newAI, seat, unseat, nodeOf, edge, DIRS } from './traffic';
import { X, Z, NG, terrain, districtAt, D } from '../world/terrain';
import { los, floorAt } from '../world/collide';
import { scene, env, camera } from '../world/env';
import { noReflect } from '../world/geo';
import { Kit } from '../world/props';
import { propMat } from '../world/materials';
import { snd } from './audio';
import { fx } from './fx';
import { Combat } from './combat';
const T=[8,28,60,105,160,220];
const w=W.wanted;let pend=0,pt=0,spawnT=0,sir=0;
export const setStars=(n:number)=>{w.heat=n?T[n-1]+4:0;recalc();if(n){see();w.seen=14;}};
function recalc(){const o=w.stars;let s=0;while(s<5&&w.heat>=T[s])s++;w.stars=s;if(s>o){snd.star();bus.emit('stars',s);stat('maxstars',Math.max(0,s-(S.d.stats.maxstars||0)));w.seen=Math.max(w.seen,8);}else if(s<o&&s===0)bus.emit('stars',0);}
const see=()=>{const p=W.p.pos;w.lkx=p.x;w.lkz=p.z;w.seen=2.5;w.search=16+w.stars*8;w.radius=42+w.stars*22;};
export function addHeat(n:number){if(W.noCrime)return;w.heat=Math.min(T[4]+40,w.heat+n*[0.7,1,1.25][OPT.diff]*(perk('ghost')?.75:1));recalc();see();}
export function clearWanted(msg=true){if(w.stars&&msg){bus.emit('toast',{t:'You got away',s:'The heat is off. For now.',i:'paw'});stat('escapes');skill('stealth',4*w.stars);bus.emit('escaped',w.stars);}w.heat=0;w.stars=0;w.seen=0;pend=0;for(const n of W.npcs)if(n.team==='cop'&&n.role==='cop'&&!n.keep){n.mark='';if(n.state==='fight'){n.set('walk');n.startWalk();}}for(const v of vehicles)if(v.siren&&v.ai){v.siren=false;v.ai=newAI({mode:'cruise'});const [i,j]=nodeOf(v.x,v.z);v.ai.i=i;v.ai.j=j;v.ai.d=[0,1,2,3].find(d=>edge(i,j,d))??0;}bus.emit('stars',0);}
bus.on('crime',(c:any)=>{if(W.noCrime||W.p.koT>0)return;stat('crimes');const near=witnesses(c.x,c.z,32);let cop=false,wit=0;
  for(const n of near){if(n===c.v&&n.dead)continue;if(n.team==='cop'){if(dist2(n.x,n.z,c.x,c.z)<30&&(n.canSee(34)||n===c.v)){cop=true;n.target=W.p;n.alert=9;n.set('fight');if(R()<0.6)n.bark('cop',true);}continue;}
    if(n.team!=='civ'||n.role!=='ped'||n.state==='flee'||n.state==='call'||n.state==='calm'||n.st>0||n.state==='fight')continue;const vis=n===c.v||los(n.x,n.y+0.7,n.z,c.x,W.p.y+0.5,c.z);if(!vis||(W.p.def.abil==='vanish'&&W.p.abilT>0))continue;wit++;
    if(n.phone>0.52&&!c.quiet){n.set('call');n.call=0;n.bark('call',true);pend=Math.max(pend,c.s)+c.s*0.25;}else if(n.phone>0.3&&c.s<20){n.set('film',R.r(5,9));}else{n.panic=R.r(6,11);n.set('flee');if(R()<0.5)n.bark('danger',true);}}
  if(cop)addHeat(c.s);else if(w.stars>0&&wit)addHeat(c.s*0.4);else if(c.s>=30&&wit>2)pend=Math.max(pend,c.s);});
bus.on('reported',()=>{if(pend>0){addHeat(Math.max(pend,T[0]+1));bus.emit('toast',{t:'Reported',s:'A witness called the police.',i:'paw'});pend=0;stat('reported');}});
/* ---------- units ---------- */
export function spawnCopCar(type='police',mode='chase'){const p=W.p.pos,pv=W.p,run=Math.hypot(pv.vx,pv.vz)>10;for(let k=0;k<20;k++){const a=run&&R()<0.75?Math.atan2(pv.vz,pv.vx)+R.r(-1.1,1.1):R()*6.28,r=R.r(75,140),[i,j]=nodeOf(p.x+Math.cos(a)*r,p.z+Math.sin(a)*r),x=X[i],z=Z[j],d=dist2(x,z,p.x,p.z);if(d<62||d>190||vehicles.some(v=>dist2(v.x,v.z,x,z)<9))continue;const v=new Vehicle(type,x,z,Math.atan2(p.x-x,p.z-z));const c=makeGang(type==='swat'?'swat':'cop',x,z,{wpn:w.stars>=2?'dart':''});c.role='cop';seat(c,v);v.siren=true;v.ai=newAI({mode:mode as any,tgt:W.p,skill:1});return v;}return null;}
function roadblock(){const p=W.p,q=p.pos,sp=Math.hypot(p.vx,p.vz);if(sp<9)return;const dx=p.vx/sp,dz=p.vz/sp,[i,j]=nodeOf(q.x+dx*130,q.z+dz*130),x=X[i],z=Z[j];if(dist2(x,z,q.x,q.z)<70||vehicles.some(v=>dist2(v.x,v.z,x,z)<14))return;const hz=Math.abs(dx)>Math.abs(dz);for(const o of [-3.4,3.2]){const v=new Vehicle('police',hz?x:x+o,hz?z+o:z,hz?0.25:Math.PI/2+0.25);v.siren=true;v.parked=true;v.lights=true;const c=makeGang('cop',v.x+(hz?-dx*2.4:0),v.z+(hz?0:-dz*2.4),{wpn:'dart'});c.role='cop';c.target=p;c.alert=20;c.set('fight');}bus.emit('toast',{t:'Roadblock ahead',s:'',q:1});}
/* Helicopter */
const heli:any={g:null,x:0,y:60,z:0,vx:0,vz:0,hp:220,on:false,rot:null,cone:null,spot:null,fire:0,down:0};
function buildHeli(){const k=new Kit(),B=0x24365e;k.ball(B,0,0,0.6,1.1,0.95,14,0.9,1.5).box(B,0,0.25,-2.6,0.4,0.5,3.6).box(B,0,0.9,-4.2,0.1,1.2,0.7).ball(0x9fd8e0,0,0.15,1.5,0.85,0.8,12).box(0xf4f4f0,0,-0.1,-0.4,1.9,0.5,1.4).cyl(0x333842,0,1.2,0,0.1,0.12,0.5,8);for(const s of [1,-1])k.cyl(0x333842,s*0.9,-1.25,0.2,0.05,0.05,3.4,6,Math.PI/2).cyl(0x333842,s*0.8,-0.9,0.9,0.04,0.04,0.8,5,0,s*0.3).cyl(0x333842,s*0.8,-0.9,-0.5,0.04,0.04,0.8,5,0,s*0.3);
  heli.g=new THREE.Group();const m=new THREE.Mesh(k.build(),propMat);caster(m);heli.g.add(m);heli.rot=new THREE.Mesh(new THREE.BoxGeometry(9,0.05,0.3),new THREE.MeshStandardMaterial({color:0x22252c}));heli.rot.position.y=1.5;const r2=heli.rot.clone();r2.rotation.y=Math.PI/2;heli.rot.add(r2);r2.position.y=0;heli.g.add(heli.rot);
  const cg=new THREE.ConeGeometry(1,1,24,1,true);cg.translate(0,-0.5,0);heli.cone=new THREE.Mesh(cg,new THREE.ShaderMaterial({transparent:true,depthWrite:false,side:THREE.DoubleSide,blending:THREE.AdditiveBlending,vertexShader:'varying float h;void main(){h=uv.y;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',fragmentShader:'varying float h;void main(){gl_FragColor=vec4(vec3(.85,.92,1.)*.10*(.25+h*h),1.);}'}));heli.cone.frustumCulled=false;scene.add(heli.cone);noReflect.push(heli.cone);
  heli.spot=new THREE.SpotLight(0xe6f0ff,0,140,0.13,0.4,0.6);scene.add(heli.g);heli.g.visible=heli.cone.visible=false;}
let tx=0,tz=0;
function updateHeli(dt:number){if(!heli.g)buildHeli();const p=W.p.pos,act=w.stars>=5;if(act&&!heli.on&&heli.down<=0){heli.on=true;heli.hp=220;heli.x=p.x+150;heli.z=p.z+90;heli.y=75;bus.emit('toast',{t:'Helicopter inbound',s:'Get indoors, or get a tuna bazooka.',i:'paw'});}heli.down-=dt;
  if(!heli.on){heli.g.visible=heli.cone.visible=false;return;}heli.g.visible=true;
  if(heli.hp<=0){heli.vy=(heli.vy||0)-14*dt;heli.y+=heli.vy*dt;heli.g.rotation.y+=dt*6;heli.x+=heli.vx*dt;heli.z+=heli.vz*dt;fx.smoke(heli.x,heli.y,heli.z,0x222222,1.5);fx.fire(heli.x,heli.y,heli.z,1.5);if(heli.y<floorAt(heli.x,heli.z,heli.y+1,1)){bus.emit('explode',{x:heli.x,y:heli.y+1,z:heli.z,r:9,by:W.p});heli.on=false;heli.vy=0;heli.down=60;stat('helis');}heli.g.position.set(heli.x,heli.y,heli.z);heli.cone.visible=false;heli.rot.rotation.y+=dt*30;return;}
  if(!act&&Math.hypot(heli.x-p.x,heli.z-p.z)>220){heli.on=false;return;}
  const a=W.time*0.22,gx=act?p.x+Math.cos(a)*24:p.x+600,gz=act?p.z+Math.sin(a)*24:p.z+400,gy=(act?Math.max(34,floorAt(heli.x,heli.z,300,3)+14):90);heli.vx=damp(heli.vx,clamp((gx-heli.x)*0.6,-34,34),1.4,dt);heli.vz=damp(heli.vz,clamp((gz-heli.z)*0.6,-34,34),1.4,dt);heli.x+=heli.vx*dt;heli.z+=heli.vz*dt;heli.y=damp(heli.y,gy,0.9,dt);
  const g=heli.g;g.position.set(heli.x,heli.y,heli.z);const y=Math.atan2(p.x-heli.x,p.z-heli.z);g.rotation.order='YXZ';g.rotation.y+=wrapA(y-g.rotation.y)*Math.min(1,dt*2);const c=Math.cos(g.rotation.y),s=Math.sin(g.rotation.y);g.rotation.x=(heli.vx*s+heli.vz*c)*0.014;g.rotation.z=-(heli.vx*c-heli.vz*s)*0.014;heli.rot.rotation.y+=dt*30;
  const vis=act&&!(W.p.def.abil==='vanish'&&W.p.abilT>0)&&!W.p.hide&&los(heli.x,heli.y-1.5,heli.z,p.x,W.p.y+0.6,p.z);if(vis){tx=damp(tx,p.x,2.4,dt);tz=damp(tz,p.z,2.4,dt);see();}else{tx=damp(tx,w.lkx+Math.sin(W.time*0.8)*22,1,dt);tz=damp(tz,w.lkz+Math.cos(W.time*0.57)*22,1,dt);}
  const ty=terrain(tx,tz),L=Math.hypot(tx-heli.x,ty-heli.y,tz-heli.z);heli.cone.visible=act;heli.cone.position.set(heli.x,heli.y-1,heli.z);heli.cone.scale.set(L*0.085,L,L*0.085);heli.cone.quaternion.setFromUnitVectors(new THREE.Vector3(0,-1,0),new THREE.Vector3(tx-heli.x,ty-heli.y,tz-heli.z).normalize());
  heli.fire-=dt;if(vis&&heli.fire<=0&&W.p.koT<=0){heli.fire=0.34+R()*0.2;if(R()<0.15)heli.fire=2.4;Combat.fire({pos:{x:heli.x,y:heli.y-1.4,z:heli.z},y:heli.y-2.1,x:heli.x,z:heli.z,team:'cop'},'dart',p.x+R.r(-1.6,1.6),W.p.y+0.4,p.z+R.r(-1.6,1.6),0.012);}}
export const heliInfo=()=>heli;
bus.on('explode',(e:any)=>{if(heli.on&&Math.hypot(e.x-heli.x,e.y-heli.y,e.z-heli.z)<e.r+3)heli.hp-=e.dmg||150;});
export function updatePolice(dt:number){
  const p=W.p,q=p.pos;let copsees=false;pt-=dt;let foot=0,cars=0,near=false;
  for(const n of W.npcs){if(n.team!=='cop'||n.role!=='cop'||n.dead)continue;const d=dist2(n.x,n.z,q.x,q.z);if(n.state==='ride'){const v=n.car;if(!v||!v.siren)continue;cars++;v.lights=true;const dd=dist2(v.x,v.z,q.x,q.z);n.x=v.x;n.z=v.z;n.y=v.y;if(dd<55&&w.stars>0&&los(v.x,v.y+1.2,v.z,q.x,p.y+0.6,q.z)&&!p.hide&&!(p.def.abil==='vanish'&&p.abilT>0)){copsees=true;}
      if(w.stars>0&&dd<17&&v.speed<7&&(!p.car||p.car.speed<4)&&p.koT<=0||v.dead){unseat(n,1);v.parked=true;v.ai=null;n.target=p;n.alert=12;n.set('fight');n.bark('cop',true);if(w.stars>1&&!v.dead){const b=makeGang(v.d.id==='swat'?'swat':'cop',v.x-v.fz*2,v.z+v.fx*2,{wpn:w.stars>=3?'dart':''});b.role='cop';b.target=p;b.alert=12;b.set('fight');if(v.d.id==='swat')for(let k=0;k<2;k++){const e=makeGang('swat',v.x-v.fx*(3.4+k),v.z-v.fz*(3.4+k),{wpn:k?'hairball':'dart'});e.role='cop';e.target=p;e.alert=12;e.set('fight');}}}continue;}
    foot++;if(d<30)near=true;if(w.stars>0&&n.state==='walk'&&d<40&&n.canSee(34)){n.target=p;n.alert=9;n.set('fight');}if(n.state==='fight'&&n.see&&w.stars>0)copsees=true;if(n.state==='fight'&&d>70){n.set('walk');}}
  if(w.stars>0){
    if(copsees)see();else w.seen-=dt;
    const out=dist2(q.x,q.z,w.lkx,w.lkz)>w.radius;if(w.seen<=0&&p.koT<=0){w.search-=dt*(out?2.2:p.hide?1.5:1);if(w.search<=0){clearWanted();return;}}
    w.heat=Math.max(w.heat,T[w.stars-1]);
    spawnT-=dt;if(spawnT<=0&&p.koT<=0&&S.mode==='play'){spawnT=Math.max(1.4,5.2-w.stars*0.7);const wc=[0,1,2,3,3,4][w.stars],wf=[0,2,3,5,7,9][w.stars];if(cars<wc&&foot<wf+3)spawnCopCar(w.stars>=4&&R()<0.5?'swat':'police');if(w.stars>=3&&p.car&&R()<0.3)roadblock();}
    sir-=dt;if(sir<=0){sir=1.0;let b:Vehicle=null,bd=140;for(const v of vehicles)if(v.siren&&!v.dead){const d=dist2(v.x,v.z,q.x,q.z);if(d<bd){bd=d;b=v;}}if(b)snd.siren(b);}
  }else if(R()<dt*0.02&&foot<2&&districtAt(q.x,q.z)!==D.MANGROVE&&S.mode==='play'){const [i,j]=nodeOf(q.x+R.r(-90,90),q.z+R.r(-90,90)),x=X[i]+9.5,z=Z[j]+9.5;if(dist2(x,z,q.x,q.z)>45){const n=makeGang('cop',x,z);n.role='cop';n.startWalk();n.set('walk');}}
  W.danger=damp(W.danger,w.stars?1:0,2,dt);updateHeli(dt);void near;void camera;void env;void clamp01;void shake;void lvl;
}
export const isSearching=()=>w.stars>0&&w.seen<=0;
