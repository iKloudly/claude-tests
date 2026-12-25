/** Gameplay glue: contacts between cars, props and bodies; interactions; carjacking; ambient critters; death and arrest. */
import * as THREE from 'three';
import { caster } from '../world/light';
import { W, shake } from './ctx';
import { S, stat, skill, lvl, cash, OPT, writeSave, perk } from '../core/state';
import { bus, clamp, clamp01, dist2, R, damp, wrapA, money, lerp } from '../core/util';
import { pressed, down, consume, label } from '../core/input';
import { Vehicle, vehicles, vehicleContacts, nearestVehicle, wheels } from '../entities/vehicle';
import { Npc, witnesses, populate, makeGang } from '../entities/npc';
import { updateTraffic, seat, unseat, newAI, updateSignals } from './traffic';
import { updatePolice, clearWanted, isSearching, addHeat } from './police';
import { Combat } from './combat';
import { fx, skid, emit } from './fx';
import { snd } from './audio';
import { propsNear, TYPES, propGeo, lift } from '../world/props';
import { knock, spawn, dyn, stepPhysics } from './physics';
import { pois, POI, interiors, landmarks, props, sardines, Prop, FERRIS } from '../world/city';
import { terrain, surface, isWater, WATER, districtAt, D, DNAME, base } from '../world/terrain';
import { floorAt, los, raycast } from '../world/collide';
import { scene, env, camera } from '../world/env';
import { propMat } from '../world/materials';
import { Kit } from '../world/props';
import { WEAPONS } from '../data/weapons';

export interface Prompt{ t:string; act:()=>void; pri:number; hold?:number }
export const prompt={cur:null as Prompt|null,extra:[] as (()=>Prompt|null)[]};
export const own:Vehicle[]=[];
/* ---------- vehicles against the world ---------- */
const lastPos=new WeakMap<Vehicle,number[]>();
function vehicleWorld(dt:number){
  const p=W.p,q=p.pos;const near:Vehicle[]=[];wheels.count=0;
  for(const v of [...vehicles]){const d=dist2(v.x,v.z,q.x,q.z);if(d<200||v.mission){v.update(dt);near.push(v);}v.g.visible=d<230;if(d<230){v.sync(dt);v.pushWheels();}
    const sp=v.speed;if(v.parked&&sp<0.1&&!v.fire)continue;
    // Props
    if(d<70&&sp>1.5){for(const o of v.circles()){const cx=v.x+v.fx*o,cz=v.z+v.fz*o,r=v.d.W/2+0.25;for(const pr of propsNear(cx,cz,r+0.3)){const T=TYPES[pr.t];if(!T||Math.abs(pr.y-v.y)>1.6||dist2(pr.x,pr.z,cx,cz)>r+0.35*pr.s)continue;
          if(T.dyn){knock(pr,v.vx*0.75+R.r(-1,1),1.5+sp*0.14,v.vz*0.75+R.r(-1,1));v.vx*=1-Math.min(0.12,T.dyn.m/v.d.mass*3);v.vz*=1-Math.min(0.12,T.dyn.m/v.d.mass*3);if(T.dyn.m>8){snd.crash(pr,0.18+sp*0.008);v.damage(sp*0.05);}else snd.thud(pr,0.5);if(pr.t==='hydrant'&&v.driver===p)geysers.push({x:pr.x,y:pr.y,z:pr.z,t:14});}
          else if((pr.t==='lamp'||pr.t==='signal'||pr.t==='umbrella'||pr.t==='stall'||pr.t==='laundry')&&sp>7&&pr.box&&!pr.box.off){pr.on=false;pr.box.off=true;const g=new THREE.Group(),m=new THREE.Mesh(propGeo(pr.t),propMat);caster(m);const h=pr.t==='lamp'||pr.t==='signal'?3:1.1;m.position.y=-h;m.rotation.y=pr.ry;m.scale.setScalar(pr.s);g.add(m);scene.add(g);const e=spawn('pole',pr.x,pr.y+h+0.1,pr.z,{mesh:g,h:[pr.t==='stall'?1:0.12,h*0.95,pr.t==='stall'?0.9:0.12],m:60,vx:v.vx*0.35,vy:2,vz:v.vz*0.35,life:40});e.own=false;gone.push({e,g});v.vx*=0.82;v.vz*=0.82;v.damage(4);snd.crash(pr,0.5);fx.sparks(pr.x,pr.y+1,pr.z,14);bus.emit('knock',{p:pr,v:pr.t==='stall'?450:320,x:pr.x,y:pr.y,z:pr.z});}}}}
    // Bodies
    if(sp>2.5&&d<90){for(const n of W.npcs){if(n.dead||n.state==='ride'||n.car||Math.abs(n.y-v.y)>1.3)continue;const dx=n.x-v.x,dz=n.z-v.z;if(Math.abs(dx)>5||Math.abs(dz)>5)continue;if(Math.abs(dx*v.fz-dz*v.fx)<v.d.W/2+0.2&&Math.abs(dx*v.fx+dz*v.fz)<v.d.L/2+0.25){const pl=v.driver===p;if(n.team==='ally'||!pl&&n.team==='cop'&&v.siren){n.x+=v.fz*0.3;n.z-=v.fx*0.3;continue;}if(sp<4.5){const s=dx*v.fz-dz*v.fx>0?1:-1;n.vx+=v.fz*s*5;n.vz-=v.fx*s*5;if(pl&&R()<0.1)n.bark('car');continue;}n.hurt(sp*6.5,pl?p:v.driver,v.vx/sp,v.vz/sp,{fling:Math.min(13,sp*0.75),quiet:true});snd.thud(n,1);if(pl){shake(0.2);bus.emit('crime',{t:'reckless driving',s:n.role==='cop'?34:24,x:n.x,z:n.z,v:n});stat('roadkill');}v.vx*=0.93;v.vz*=0.93;}}
      if(!p.car&&p.koT<=0&&p.inv<=0&&Math.abs(p.y-v.y)<v.d.H*0.8){const dx=p.x-v.x,dz=p.z-v.z;if(Math.abs(dx*v.fz-dz*v.fx)<v.d.W/2+0.15&&Math.abs(dx*v.fx+dz*v.fz)<v.d.L/2+0.2&&p.y<v.y+v.d.H*0.75){if(sp>4){p.hurt(sp*2.6,v.driver,0,0,'car');p.vx=v.vx*0.9;p.vz=v.vz*0.9;p.vy=4+sp*0.18;p.ground=false;p.inv=Math.max(p.inv,0.7);v.vx*=0.7;v.vz*=0.7;}}}}
    // Tyre smoke, skids, damage smoke
    if(d<80&&v.d.wr){const lp=lastPos.get(v),hw=v.d.W*0.38,c=[v.x-v.fx*v.d.wb/2+v.fz*hw,v.z-v.fz*v.d.wb/2-v.fx*hw,v.x-v.fx*v.d.wb/2-v.fz*hw,v.z-v.fz*v.d.wb/2+v.fx*hw];if(v.slip>0.22&&v.air<=0){if(lp){skid(lp[0],lp[1],c[0],c[1],0.11,0.25+v.slip*0.45,floorAt(c[0],c[1],v.y+0.3));skid(lp[2],lp[3],c[2],c[3],0.11,0.25+v.slip*0.45,floorAt(c[2],c[3],v.y+0.3));}if(R()<v.slip*0.6)fx.dust(c[R()<0.5?0:2],v.y,c[R()<0.5?1:3],1,1.5,env.wet>0.4?0xcfe0ea:0xe8e4e0);}lastPos.set(v,c);
      if(sp>9&&v.air<=0){const s=surface(v.x,v.z);if((s===2||s===3||s===4)&&R()<0.5)fx.dust(v.x-v.fx*1.6,v.y,v.z-v.fz*1.6,1,1.8,s===2?0x9ab070:0xd8c090);else if(env.wet>0.5&&R()<sp*0.02)fx.dust(v.x-v.fx*1.8,v.y+0.1,v.z-v.fz*1.8,1,1.6,0xd6e6f2);}}
    else if(v.boat&&sp>3&&R()<0.7)fx.splash(v.x-v.fx*v.d.L*0.5,WATER+0.1,v.z-v.fz*v.d.L*0.5,2,0.5+sp*0.04);
    const hp=v.hp/v.d.hp;if(d<100&&!v.dead){if(hp<0.45&&R()<dt*14*(1-hp))fx.smoke(v.x+v.fx*v.d.L*0.36,v.y+v.d.hood,v.z+v.fz*v.d.L*0.36,hp<0.2?0x2a2826:0x9a9896,0.8,0.45);if(v.fire>0){for(let k=0;k<2;k++)fx.fire(v.x+v.fx*v.d.L*0.34,v.y+v.d.hood,v.z+v.fz*v.d.L*0.34,0.9);if(v.driver&&!v.driver.isPlayer&&v.fire>1){const n=v.driver as Npc;if(n.set){unseat(n);n.panic=8;n.set('flee');v.ai=null;}}}}else if(v.dead&&d<70&&R()<dt*5)fx.smoke(v.x,v.y+0.8,v.z,0x33302e,1.1,0.4);
  }
  vehicleContacts(near);
  for(let i=gone.length-1;i>=0;i--)if(!dyn.includes(gone[i].e)){gone[i].g.removeFromParent();gone.splice(i,1);}
  for(let i=geysers.length-1;i>=0;i--){const g=geysers[i];g.t-=dt;if(g.t<=0){geysers.splice(i,1);continue;}for(let k=0;k<3;k++)emit(g.x,g.y+0.2,g.z,{vx:R.r(-.9,.9),vy:R.r(8,11),vz:R.r(-.9,.9),l:1.1,s0:0.14,s1:0.4,c:0xe0f4ff,a:0.55,g:-13,k:4});if(!p.car&&dist2(p.x,p.z,g.x,g.z)<0.9&&p.y<g.y+4){p.vy=12;p.ground=false;p.peak=p.y;bus.emit('tip','geyser');}}
}
const gone:{e:any,g:THREE.Object3D}[]=[],geysers:{x:number,y:number,z:number,t:number}[]=[];
bus.on('crash',(e:any)=>{const {v,s}=e;snd.crash(e,s/24);fx.sparks(e.x,e.y,e.z,Math.min(20,s|0));const p=W.p;if(v===p.car){shake(clamp01(s/22)*0.9);if(s>16&&v.d.kind==='bike'){p.exit(true);p.vx=v.vx*1.2+v.fx*4;p.vz=v.vz*1.2+v.fz*4;p.vy=6;p.hurt(s*1.4,null);}else if(s>15)p.hurt((s-15)*1.6,null,0,0,'crash');
    if(s>9){for(let k=0;k<Math.min(3,s/9|0);k++)spawn('debris',e.x,e.y,e.z,{vx:R.r(-4,4),vy:R.r(2,5),vz:R.r(-4,4),life:12});stat('damage',Math.round(s*22));bus.emit('damagecash',Math.round(s*22));}
    if(e.what instanceof Vehicle&&e.what.driver&&s>4){bus.emit('crime',{t:'hit and run',s:e.what.siren||e.what.d.id==='police'?22:8,x:v.x,z:v.z});}}
  else if(e.what instanceof Vehicle&&e.what===p.car&&v.driver?.role==='driver'&&s>5&&R()<0.35){v.driver.bark?.('car');}});
bus.on('sink',(v:Vehicle)=>{fx.splash(v.x,WATER,v.z,30,2);snd.splash(v);if(W.p.car===v){W.p.exit(true);W.p.y=WATER;bus.emit('toast',{t:'Glub',s:'Cars are not boats. Noted.',i:'car'});}else if(v.driver){const n=v.driver as Npc;n.remove?.();}});
/* Knocking things over is a career */
let combo=0,ct=0;
bus.on('knock',(e:any)=>{if(dist2(e.x,e.z,W.p.pos.x,W.p.pos.z)>25)return;const v=e.v||0;combo++;ct=2.6;if(v){stat('damage',v);bus.emit('damagecash',v);}stat('knocked');skill('agility',0.05);const t=e.p.t;if(t==='vase'||t==='bottle'||t==='mug'||t==='plate'||t==='laptop')setTimeout(()=>snd.glass(e,t==='vase'?0.9:0.6),R.r(260,420));else snd.thud(e,0.6);
  if(t==='trash')for(let k=0;k<3;k++)spawn('can',e.x,e.y+0.8,e.z,{vx:R.r(-2,2),vy:3,vz:R.r(-2,2),life:12});
  const it=W.interior;if(it){const k=W.npcs.find(n=>n.role==='keeper'&&n.state==='keeper'&&dist2(n.x,n.z,e.x,e.z)<14);if(k&&k.bub<=0){k.bark('keepmad',true);(k as any).mad=((k as any).mad||0)+1;if((k as any).mad>4&&!W.mission){bus.emit('crime',{t:'vandalism',s:9,x:e.x,z:e.z,v:k});addHeatOnce(k);}}}
  else if(v>=60)bus.emit('crime',{t:'vandalism',s:v>200?7:3,x:e.x,z:e.z});
  if(combo>=8&&combo%8===0){const b=combo*5;cash(b,'Chaos combo');bus.emit('toast',{t:'Chaos x'+combo,s:'+'+money(b),q:1});}});
const mads=new Set<any>();function addHeatOnce(k:any){if(mads.has(k)||W.noCrime)return;mads.add(k);addHeat(10);setTimeout(()=>mads.delete(k),60000);}
/* ---------- interactions ---------- */
function gather():Prompt|null{
  const p=W.p;if(p.koT>0||W.cut)return null;let best:Prompt=null;const add=(q:Prompt|null)=>{if(q&&(!best||q.pri>best.pri))best=q;};
  for(const f of prompt.extra)add(f());
  if(p.car){for(const q of pois)if(q.type==='garage'&&dist2(p.x,p.z,q.x,q.z)<q.r&&p.car.speed<3)add({t:q.name,pri:5,act:()=>bus.emit('open',{type:'garage',poi:q,car:p.car})});return best;}
  for(const q of pois){const d=dist2(p.x,p.z,q.x,q.z);if(d>q.r+0.2||Math.abs(q.y-p.y)>1.6)continue;if(q.type==='business'&&S.d.biz.includes(q.id)||q.type==='property'&&S.d.props.includes(q.data)){if(q.type==='property')add({t:'Nap here (save)',pri:3,act:()=>bus.emit('open',{type:'bed',poi:q})});continue;}if(q.type==='garage')continue;if((q.type==='rob'||q.type==='safe')&&(S.d.rec['cd_'+q.id]||0)>S.d.time)continue;
    add({t:q.type==='business'?`Buy ${q.name} (${money(q.data.cost)})`:q.type==='property'?'Buy '+q.name:q.type==='scratch'?'Scratch':q.name,pri:4-d*0.3,act:()=>bus.emit('open',{type:q.type,poi:q})});}
  const box=propsNear(p.x,p.z,1.1,q=>q.t==='box'&&Math.abs(q.y-p.y)<0.8)[0];if(p.hide)add({t:'Leave the box',pri:9,act:()=>{p.hide=null;p.a.root.visible=true;}});else if(box)add({t:'Hide in box',pri:2.5,act:()=>{p.hide=box;p.x=box.x;p.z=box.z;p.vx=p.vz=0;p.y=box.y;snd.thud(p,0.4);stat('boxes');for(const n of W.npcs)if(n.target===p&&!n.canSee(12)&&dist2(n.x,n.z,p.x,p.z)>7){n.alert=1.5;}}});
  for(const n of W.npcs){if(n.dead||n.state==='ride'||Math.abs(n.y-p.y)>1.2)continue;const d=dist2(n.x,n.z,p.x,p.z);if(d>1.7)continue;if(n.role==='keeper'&&!W.mission&&d<1.7&&!n.robbed&&W.interior&&W.interior.id!=='bank'&&W.interior.id!=='police')add({t:'Rob '+n.name,pri:1.5,act:()=>robKeeper(n)});
    if(n.team==='civ'&&n.role==='ped'){const behind=Math.abs(wrapA(Math.atan2(n.x-p.x,n.z-p.z)-n.yaw))<1.3;if(p.crouch&&!n.robbed)add({t:'Pickpocket '+n.name,pri:2.6,act:()=>{n.robbed=true;const ch=0.45+(behind?0.3:-0.2)+p.def.stats.stealth*0.2+lvl('stealth')*0.25+(perk('fingers')?.35:0);p.atkT=0;if(R()<ch){const c=Math.round((perk('fingers')?2:1)*R.r(20,95)*(1+S.d.act*0.2));cash(c,'Pickpocket');snd.cash();skill('stealth',2.5);stat('pockets');}else{n.bark('hit',true);bus.emit('crime',{t:'pickpocketing',s:10,x:n.x,z:n.z,v:n});n.panic=6;n.set('flee');}}});
      else if(!p.crouch&&['dog','shep','bull'].includes(n.a.shape.id)&&n.friend<5)add({t:'Pet '+n.name,pri:2.2,act:()=>{n.friend=9;p.atkT=0;stat('pets');if(R()<0.78+lvl('charm')*0.2){n.set('calm',5);n.bark('pet',true);fx.hearts(n.x,n.y+0.8,n.z,6);skill('charm',2);if(R()<0.35)cash(R.i(5,20),'Good boy tax');}else{n.bark('hit',true);snd.bark(n,n.voice);p.hurt(6,n);n.panic=5;n.target=p;n.set(n.bold>0.5?'fight':'flee');}}});}
    if(n.team==='cop'&&n.state==='walk'&&!W.wanted.stars&&d<1.6)add({t:'Pet the officer (risky)',pri:2,act:()=>{if(R()<0.5+lvl('charm')*0.3){n.set('calm',6);n.bark('pet',true);fx.hearts(n.x,n.y+0.8,n.z,6);stat('pets');}else{addHeat(9);n.bark('cop',true);}}});}
  return best;
}
export function robKeeper(n:Npc){n.robbed=true;n.set('cower',5);n.bark('hiss',true);snd.hiss(W.p);W.p.s.angry=1;const c=R.i(120,380)*(1+S.d.act*0.3);setTimeout(()=>{cash(c,'Robbery');snd.cash();fx.money(n.x,n.y+0.8,n.z,8);},900);stat('robberies');addHeat(30);setTimeout(()=>{n.robbed=false;},240000);}
export function enterExit(){const p=W.p;if(p.car){if(p.car.speed<16)p.exit();return;}if(p.koT>0||p.climb)return;const v=nearestVehicle(p.x,p.z,p.y,3,q=>!q.dead);if(!v)return;p.hide=null;
  if(v.driver&&!v.driver.isPlayer){const n=v.driver as Npc;const side=((p.x-v.x)*v.fz-(p.z-v.z)*v.fx)>0?1:-1;unseat(n,side);n.role=n.role==='driver'?'ped':n.role;n.st=0.8;n.vx=v.fz*side*4;n.vz=-v.fx*side*4;n.bark('jack',true);if(n.team==='civ'){n.panic=9;setTimeout(()=>{if(n.state!=='gone'&&!n.dead)n.set(n.bold>0.7?'fight':'flee');if(n.bold>0.7)n.target=p;},700);}else{n.target=p;n.set('fight');}v.ai=null;stat('jacked');bus.emit('crime',{t:n.team==='cop'?'stealing a police car':'carjacking',s:n.team==='cop'?40:16,x:v.x,z:v.z,v:n});v.stolen=true;}
  else if(!v.own&&!v.stolen&&!v.mission){v.stolen=true;stat('jacked');bus.emit('crime',{t:'car theft',s:v.d.id==='police'?30:9,x:v.x,z:v.z});if(R()<0.25){for(let k=0;k<6;k++)setTimeout(()=>snd.horn(v,1.3),k*420);}}
  p.enter(v);}
/* ---------- critters ---------- */
interface Bird{x:number,y:number,z:number,vx:number,vy:number,vz:number,yaw:number,st:number,t:number,ph:number,k:number}
const BN=46,birds:Bird[]=[];const bodyG=new Kit().ball(0xffffff,0,0.13,0,0.085,0.85,9,0.9,1.5).ball(0xffffff,0,0.23,0.1,0.052,1,8).add(new THREE.ConeGeometry(0.016,0.05,5),0xffa040,0,0.225,0.165,Math.PI/2).box(0xffffff,0,0.13,-0.15,0.08,0.02,0.12).box(0xe08040,0.03,0.03,0,0.012,0.07,0.012).box(0xe08040,-0.03,0.03,0,0.012,0.07,0.012).build(),wingG=new THREE.BufferGeometry();wingG.setAttribute('position',new THREE.Float32BufferAttribute([0,0,.07,.26,0,.02,0,0,-.08,.26,0,.02,.2,0,-.07,0,0,-.08],3));wingG.computeVertexNormals();
const bm=new THREE.InstancedMesh(bodyG,new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.9}),BN),wm=new THREE.InstancedMesh(wingG,new THREE.MeshStandardMaterial({side:THREE.DoubleSide,roughness:0.9}),BN*2);for(const m of [bm,wm]){m.frustumCulled=false;caster(m);m.instanceColor=new THREE.InstancedBufferAttribute(new Float32Array(m.count*3).fill(1),3);}
const bo=new THREE.Object3D(),wo=new THREE.Object3D(),bc=new THREE.Color();let flockT=0;
export let caught=0;
function critters(dt:number){const p=W.p,q=p.pos;flockT-=dt;
  if(birds.length<BN&&flockT<=0){flockT=1.6;const a=R()*6.28,r=R.r(24,62),x=q.x+Math.cos(a)*r,z=q.z+Math.sin(a)*r,y=floorAt(x,z,q.y+12,0.3);const gull=districtAt(x,z)===D.NEON||districtAt(x,z)===D.DOCKS;if(!isWater(x,z)&&env.rain<0.5&&env.hour>5.5&&env.hour<21)for(let k=0;k<R.i(4,8)&&birds.length<BN;k++){const bx=x+R.r(-2,2),bz=z+R.r(-2,2);birds.push({x:bx,z:bz,y:floorAt(bx,bz,y+0.6),vx:0,vy:0,vz:0,yaw:R()*6,st:0,t:R()*3,ph:R()*6,k:gull?1:0});}}
  for(let i=birds.length-1;i>=0;i--){const b=birds[i],d=Math.hypot(b.x-q.x,(b.y-p.y)*0.7,b.z-q.z);b.t-=dt;
    if(b.st===0){if(b.t<0){b.t=R.r(0.4,2.4);b.yaw+=R.r(-1.4,1.4);if(R()<0.5){b.vx=Math.sin(b.yaw)*0.6;b.vz=Math.cos(b.yaw)*0.6;}else b.vx=b.vz=0;}b.x+=b.vx*dt;b.z+=b.vz*dt;const scare=(p.car?9:p.crouch?1.25:p.sprint?6:3.6)*(1-lvl('stealth')*0.3);
      if(d<0.75&&!p.car&&(p.pounceT>0||p.atkT<0.3||p.vy<-1)){birds.splice(i,1);fx.fur(b.x,b.y+0.2,b.z,0xffffff,14);snd.meow(p,p.def.voice,'chirp');stat('birds');cash(15,'Bird');p.hp=Math.min(p.maxHp,p.hp+12);skill('agility',1.5);bus.emit('bird');continue;}
      if(d<scare||p.noise>1.2&&d<14){for(const o of birds)if(o.st===0&&dist2(o.x,o.z,b.x,b.z)<6){o.st=1;o.t=R.r(5,9);const a=Math.atan2(o.x-q.x,o.z-q.z)+R.r(-0.7,0.7);o.yaw=a;o.vx=Math.sin(a)*R.r(4,6.5);o.vz=Math.cos(a)*R.r(4,6.5);o.vy=R.r(3.4,5.2);}if(d<20)snd.swipe(b);}}
    else{b.vy=damp(b.vy,b.y>22?0:2.2,0.5,dt);b.x+=b.vx*dt;b.y+=b.vy*dt;b.z+=b.vz*dt;b.ph+=dt*26;}
    if(d>85)birds.splice(i,1);}
  let n=0;for(const b of birds){bo.position.set(b.x,b.y+(b.st?0.05:0),b.z);bo.rotation.set(b.st?-0.25:Math.max(0,Math.sin(W.time*3+b.ph*5))*0.5*(b.vx?0:1),b.yaw,0,'YXZ');bo.scale.setScalar(b.k?1.25:1);bo.updateMatrix();bm.setMatrixAt(n,bo.matrix);bc.set(b.k?0xf4f6f8:[0x8a92a0,0x9aa0ac,0x767c8a][(b.ph*3|0)%3]);bm.setColorAt(n,bc);for(const s of [0,1]){wo.position.set((s?-1:1)*0.05,0.17,0);const f=b.st?Math.sin(b.ph)*0.95:-1.35;wo.rotation.set(0,0,(s?-1:1)*f);wo.scale.set(s?-1:1,1,1);wo.updateMatrix();wo.matrix.premultiply(bo.matrix);wm.setMatrixAt(n*2+s,wo.matrix);wm.setColorAt(n*2+s,bc);}n++;}
  bm.count=n;wm.count=n*2;bm.instanceMatrix.needsUpdate=wm.instanceMatrix.needsUpdate=true;bm.instanceColor.needsUpdate=wm.instanceColor.needsUpdate=true;}
/* ---------- collectibles and landmarks ---------- */
const sg=new Kit().glow(0.6).cyl(0xffc62e,0,0,0,0.2,0.2,0.09,18).cyl(0xfff0b0,0,0.05,0,0.17,0.17,0.02,18).ball(0xffe07a,0,0.07,0,0.1,0.4,10,0.5,1.2).build();const sm=new THREE.InstancedMesh(sg,propMat,50);sm.frustumCulled=false;const wheelG=new THREE.Group();let wheelRot:THREE.Group;const cabins:THREE.Mesh[]=[];
export function initPlay(){scene.add(bm,wm,sm);
  const k=new Kit();k.glow(2.2);const r=FERRIS.r;for(const z of [-0.9,0.9]){k.add(new THREE.TorusGeometry(r,0.13,6,48),0xff5c9e,0,0,z).add(new THREE.TorusGeometry(r*0.55,0.09,6,36),0x2ee6d6,0,0,z);for(let i=0;i<12;i++){const a=i/12*Math.PI*2;k.box(i%2?0xffc145:0xffffff,Math.cos(a)*r/2,Math.sin(a)*r/2,z,r,0.09,0.09,0,0,a);}}
  wheelRot=new THREE.Group();const m=new THREE.Mesh(k.build(),propMat);caster(m);wheelRot.add(m);wheelG.position.set(FERRIS.x,FERRIS.y+r+2.4,FERRIS.z);wheelG.add(wheelRot);const st=new Kit();for(const z of [-1.6,1.6])for(const s of [1,-1])st.box(0xf6efe2,s*3.2,-r/2-0.9,z,0.4,r+3.6,0.35,0,0,s*0.39);st.cyl(0xf6efe2,0,0,0,0.5,0.5,3.6,14,Math.PI/2);wheelG.add(new THREE.Mesh(st.build(),propMat));
  for(let i=0;i<12;i++){const c=new Kit().box([0xff7a66,0x2fb8ac,0xffc45a][i%3],0,-0.9,0,1.5,0.9,1.4).box(0xffffff,0,0.35,0,1.6,0.1,1.5).build();const q=new THREE.Mesh(c,propMat);cabins.push(q);wheelG.add(q);}scene.add(wheelG);}
const so=new THREE.Object3D();
function collect(dt:number){const p=W.p,q=p.pos;let n=0;sardines.forEach((s,i)=>{if(S.d.sard.includes(i))return;const d=Math.hypot(s.x-q.x,s.y-p.y-0.4,s.z-q.z);if(d<1.3){S.d.sard.push(i);snd.pick();fx.sparks(s.x,s.y,s.z,16);cash(100,'Golden sardine');stat('sardines');bus.emit('sardine',S.d.sard.length);return;}if(d<170){so.position.set(s.x,s.y+Math.sin(W.time*2+i)*0.08,s.z);so.rotation.set(1.1,W.time*1.8,0);so.scale.setScalar(1.25);so.updateMatrix();sm.setMatrixAt(n++,so.matrix);if(R()<dt*1.2&&d<60)fx.trail(s.x+R.r(-.3,.3),s.y+R.r(-.2,.3),s.z+R.r(-.3,.3),0xffd23a,0.06);}});sm.count=n;sm.instanceMatrix.needsUpdate=true;
  if(q.x>420){wheelRot.rotation.z=W.time*0.1;cabins.forEach((c,i)=>{const a=W.time*0.1+i/12*Math.PI*2;c.position.set(Math.cos(a)*FERRIS.r,Math.sin(a)*FERRIS.r-0.2,0);});}wheelG.visible=q.x>120;}
/* ---------- frame ---------- */
export function updatePlay(dt:number){
  const p=W.p;W.time+=dt;S.d.time+=dt;ct-=dt;if(ct<=0)combo=0;
  if(p.hide){p.a.root.visible=false;p.vx=p.vz=0;}
  if(S.mode==='play'&&!W.cut&&!p.frozen&&p.koT<=0){if(pressed('veh')&&p.enterT<=0){enterExit();consume('veh');}
    prompt.cur=gather();if(prompt.cur&&pressed('use')){consume('use');prompt.cur.act();}}else prompt.cur=null;
  p.update(dt,{yaw:W.camYaw,pitch:W.camPitch});
  W.interior=null;for(const i of interiors)if(p.x>i.x0&&p.x<i.x1&&p.z>i.z0&&p.z<i.z1&&p.y>i.y-0.5&&p.y<i.y+i.h){W.interior=i;break;}
  Combat.update(dt);updateTraffic(dt);populate(dt);for(const n of [...W.npcs])n.update(dt);vehicleWorld(dt);updatePolice(dt);updateSignals();critters(dt);collect(dt);stepPhysics(dt,p.pos.x,p.pos.z);
  let c=0;for(const n of W.npcs)if((n.state==='fight')&&n.target===p&&n.team!=='civ'&&dist2(n.x,n.z,p.x,p.z)<32)c=1;W.combat=damp(W.combat,c,c?4:0.5,dt);
  void isSearching;void clearWanted;void landmarks;void props;void base;void raycast;void los;void terrain;void DNAME;void newAI;void seat;void makeGang;void camera;void down;void label;void OPT;void WEAPONS;void writeSave;void lerp;void clamp;void lift;void witnesses;
}
