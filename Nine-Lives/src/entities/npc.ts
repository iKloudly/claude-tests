import * as THREE from 'three';
import { Animal, SHAPES, newAS, AS, Coat, OUTFITS } from './animal';
import { W, shake } from '../systems/ctx';
import { S, stat, skill, lvl, cash, OPT, perk, bonus } from '../core/state';
import { clamp, clamp01, damp, dampA, wrapA, bus, R, dist2, lerp } from '../core/util';
import { floorAt, pushOut, hit, los, opt, ceilAt } from '../world/collide';
import { X, Z, NG, nodeExists, vE, hE, districtAt, D, terrain, isWater, WATER } from '../world/terrain';
import { props, interiors, guards, Prop } from '../world/city';
import { scene, env, camera } from '../world/env';
import { fx } from '../systems/fx';
import { snd } from '../systems/audio';
import { BARKS, NAMES } from '../data/text';
import { vehicles, Vehicle } from './vehicle';
import { spawn, kill, Dyn } from '../systems/physics';
import { WEAPONS } from '../data/weapons';
import { Combat } from '../systems/combat';

export type Team='civ'|'cop'|'kings'|'kennel'|'trash'|'ally'|'boss';
const LOOKS:[string,Partial<Coat>[]][]=[
 ['tabby',[{a:0x9a8f86,b:0xf4efe6,c:0x4a4440,pat:1,eye:0xb8d84a},{a:0x2a2a30,b:0xf4f0ea,c:0x15151a,pat:3,eye:0x8fd14a},{a:0xe88a3a,b:0xfff4e6,c:0x2a2422,pat:4,eye:0xe8c23a},{a:0xb0b4bc,b:0xe8ecf0,c:0x7a8088,pat:8,eye:0xe8b830},{a:0xf4efe8,b:0xffffff,c:0xe0d8d0,pat:0,eye:0x59b8ff}]],
 ['siamese',[{a:0xe6d6bc,b:0xf6ecd8,c:0x5a4034,pat:2,eye:0x59b8ff}]],
 ['dog',[{a:0xd0a060,b:0xfff0d8,c:0x7a5230,pat:0,eye:0x4a3020},{a:0xf6f2ea,b:0xffffff,c:0x26242a,pat:6,eye:0x4a3020},{a:0x5a4032,b:0xd8b890,c:0x2a1c16,pat:7,eye:0x6a4a2a},{a:0xf0e6d8,b:0xffffff,c:0xb87a44,pat:4,eye:0x3a2a1a}]],
 ['shep',[{a:0xc09258,b:0xe8d0a0,c:0x33261e,pat:7,eye:0x6a4a2a}]],['bull',[{a:0xb98f63,b:0xf4ece0,c:0x6a4a30,pat:3,eye:0x4a3020},{a:0x8a8f98,b:0xf0f0f0,c:0x5a5e66,pat:3,eye:0x6a7a8a}]],
 ['rabbit',[{a:0xe8dccc,b:0xffffff,c:0xb8a890,pat:0,eye:0x7a3a3a},{a:0x8a7a6a,b:0xe0d4c4,c:0x4a4038,pat:8,eye:0x3a2a1a}]],['fox',[{a:0xe0702e,b:0xfff0e0,c:0x33221c,pat:2,eye:0xd8a030}]],
 ['pig',[{a:0xf0a8b0,b:0xffd0d0,c:0xc07a80,pat:0,eye:0x3a5a7a,nose:0xe07a88}]],['possum',[{a:0xb8b4b0,b:0xf4f0ec,c:0x5a5654,pat:8,eye:0x1a1a1a,nose:0xf09aa8}]],['raccoon',[{a:0x8a8780,b:0xe8e4dc,c:0x26242a,pat:5,eye:0x7a4a20,nose:0x222222}]],['mouse',[{a:0xa8a29c,b:0xe8e0d8,c:0x7a746e,pat:0,eye:0x1a1a1a}]]];
const OC=[0xff7a66,0x2fb8ac,0xffc45a,0x4a5a8a,0xd9477a,0x7a9a5a,0xe8e4da,0x8a5aa8];
const pickLook=():[string,Coat]=>{const w=[26,6,18,5,9,11,8,8,5,5,4];let t=R()*w.reduce((a,b)=>a+b,0),i=0;while((t-=w[i])>0)i++;const [sh,l]=LOOKS[i],c=R.pick(l);const n=c.nose??(['dog','shep','bull'].includes(sh)?0x2a2226:0xe88f92);
  return[sh,{a:0,b:0,c:0,pat:0,eye:0,...c,nose:n,fur:0.01,outfit:R()<0.55?R.pick([1,2,2,3,5]):0,oc:R.pick(OC),od:R.pick([0xffffff,0xffe2a0,0x2a2f3a]),hat:R()<0.3?R.pick(['cap','beanie','fedora','sunhat','headset','cowboy']):'none',glasses:R()<0.16?R.pick(['shades','round','aviators']):'none',collar:R()<0.3?R.pick(OC):0}];};
const GANG:Record<string,{sh:string,c:Coat}[]>={
 kings:[{sh:'black',c:{a:0x3a3a44,b:0x5a5a66,c:0x202028,pat:1,eye:0xffc62e,outfit:3,oc:0x3a1f5a,od:0xffc62e,hat:'fedora'}},{sh:'tabby',c:{a:0x8a7a6a,b:0xe8dccc,c:0x3a3028,pat:1,eye:0x8fd14a,outfit:3,oc:0x3a1f5a,od:0xffc62e,glasses:'shades'}}],
 kennel:[{sh:'bull',c:{a:0x7a6a5a,b:0xe8dccc,c:0x4a3a2a,pat:3,eye:0xc04a2a,outfit:1,oc:0xb8302e,od:0x1a1a1a,nose:0x222222}},{sh:'shep',c:{a:0x6a5a4a,b:0xb8a080,c:0x1e1a18,pat:7,eye:0xc08a2a,outfit:1,oc:0xb8302e,od:0x1a1a1a,hat:'beanie',nose:0x222222}}],
 trash:[{sh:'raccoon',c:{a:0x7a7870,b:0xe0dcd0,c:0x1e1c22,pat:5,eye:0x9ad14a,outfit:1,oc:0x3f6a3a,od:0xd8c040,nose:0x222222}},{sh:'raccoon',c:{a:0x8f8a80,b:0xe8e4da,c:0x2a262c,pat:5,eye:0xd8a030,outfit:5,oc:0x3f6a3a,od:0xe0dcc8,hat:'cap',nose:0x222222}},{sh:'possum',c:{a:0xa8a4a0,b:0xf0ece8,c:0x4a4644,pat:8,eye:0x1a1a1a,outfit:1,oc:0x3f6a3a,od:0xd8c040}}],
 cop:[{sh:'shep',c:{a:0xb88a50,b:0xe0c890,c:0x2e221a,pat:7,eye:0x6a4a2a,outfit:4,oc:0x27407a,od:0xffffff,hat:'police',nose:0x222222}},{sh:'dog',c:{a:0xd0a060,b:0xfff0d8,c:0x7a5230,pat:0,eye:0x4a3020,outfit:4,oc:0x27407a,od:0xffffff,hat:'police',nose:0x222222}}],
 swat:[{sh:'bull',c:{a:0x5a5a60,b:0x9a9aa0,c:0x2a2a30,pat:3,eye:0xc04a2a,outfit:4,oc:0x1a1f2a,od:0x3a4250,hat:'headset',glasses:'visor',nose:0x222222}}],
 guard:[{sh:'bull',c:{a:0x8a6a4a,b:0xe8dccc,c:0x4a3a2a,pat:3,eye:0x4a3020,outfit:3,oc:0x2a2a30,od:0xffffff,glasses:'shades',nose:0x222222}},{sh:'shep',c:{a:0x4a4038,b:0x9a8060,c:0x1a1614,pat:7,eye:0xc08a2a,outfit:3,oc:0x2a2a30,od:0xffffff,nose:0x222222}}],
};
export const lookFor=(k:string)=>R.pick(GANG[k]);
let uid=1;
const corner=(i:number,j:number,sx:number,sz:number)=>({x:X[i]+sx*9.5,z:Z[j]+sz*9.5});
interface Nav{i:number,j:number,sx:number,sz:number}
export class Npc{
  id=uid++;a:Animal;s:AS=newAS();x:number;y:number;z:number;vx=0;vz=0;vy=0;yaw=0;hp:number;max:number;team:Team;role:string;state='walk';t=0;name=R.pick(NAMES);bold=R();phone=R();voice:number;spd:number;nav:Nav=null;tx=0;tz=0;wpn='';fire=0;aware=0;see=false;seeT=0;alert=0;target:any=null;home:{x:number,z:number,y:number,yaw:number};route:{x:number,z:number}[]=null;ri=0;keep=false;robbed=false;atk=0;dyn:Dyn=null;holder:THREE.Group=null;skip=0;shown=true;bub=0;mark='';call=0;friend=0;cash=R.i(8,60);stuck=0;leash=60;range=20;cover=0;st=0;onKo:()=>void=null;boss=false;hitT=0;car:Vehicle=null;leader:any=null;panic=0;jump=0;immune=false;walkMul=1;
  constructor(sh:string,coat:Coat,x:number,z:number,o:{team?:Team,role?:string,y?:number,hp?:number,yaw?:number,wpn?:string,keep?:boolean,name?:string,scale?:number,res?:number}={}){
    const S0=SHAPES[sh];this.a=new Animal(o.scale?{...S0,s:S0.s*o.scale}:S0,coat,o.res||0.03,0);this.x=x;this.z=z;this.y=o.y??floorAt(x,z,terrain(x,z)+0.5);this.team=o.team||'civ';this.role=o.role||'ped';this.hp=this.max=o.hp||40;this.yaw=o.yaw??R()*6.28;this.wpn=o.wpn||'';this.keep=!!o.keep;if(o.name)this.name=o.name;this.voice=sh==='mouse'?1.8:sh==='pig'||sh==='bull'?0.65:sh==='rabbit'?1.4:R.r(0.8,1.25);this.spd=R.r(1.25,1.9);this.home={x,z,y:this.y,yaw:this.yaw};scene.add(this.a.root);W.npcs.push(this);this.sync();}
  get dead(){return this.state==='ko';} get hostile(){return this.state==='fight'||this.state==='chase';}
  get R(){return 0.24*this.a.shape.s;}
  remove(){const i=W.npcs.indexOf(this);if(i>=0)W.npcs.splice(i,1);if(this.dyn)kill(this.dyn);this.holder?.removeFromParent();if(this.car&&this.car.driver===this)this.car.driver=null;this.a.dispose();this.state='gone';}
  bark(k:string,force=false){if(this.bub>0&&!force||this.dead)return;const t=BARKS[k]?R.pick(BARKS[k]):k;this.bub=3.2;bus.emit('bark',{n:this,t});this.s.talk=1;const p=this;setTimeout(()=>p.s.talk=0,1100);if(dist2(this.x,this.z,W.p.pos.x,W.p.pos.z)<26){if(['dog','shep','bull'].includes(this.a.shape.id)&&R()<0.5)snd.bark(this,this.voice);else snd.talk(this,this.voice,Math.min(9,2+t.length/7|0));}}
  set(st:string,t=0){this.state=st;this.t=t;}
  /** Did this animal notice the player? Distance, facing, light, stealth and cover all matter. */
  canSee(range=this.range){const p=W.p;if(this.dead||p.koT>0||p.hide)return false;if(p.def.abil==='vanish'&&p.abilT>0)return false;const q=p.pos,d=Math.hypot(q.x-this.x,q.z-this.z,(q.y-this.y)*1.2);let r=range*(p.car?1.3:1)*(1-p.def.stats.stealth*0.28)*(1-lvl('stealth')*0.25)*(1-(perk('toes')?.22:0)-Math.min(.3,bonus('sneak')/100))*(p.crouch?0.52:1)*lerp(1,0.78,env.night)*(1-env.fog*0.35);if(d>r)return false;if(d>2.6){const a=Math.abs(wrapA(Math.atan2(q.x-this.x,q.z-this.z)-this.yaw));if(a>1.15&&!(p.noise>0.7&&d<6))return false;}return los(this.x,this.y+0.7,this.z,q.x,p.y+(p.crouch?0.25:0.5),q.z);}
  hurt(n:number,by:any,dx=0,dz=0,o:{stun?:number,fling?:number,quiet?:boolean}={}){if(this.dead||this.state==='gone'||this.immune)return;if(by?.isPlayer){let c=false;if(n<900){c=R()<(perk('crit')?.15:.04)+bonus('crit')/100;n*=(1+bonus('dmg')/100+(perk('claws')?.2:0)+(S.d.level-1)*.02)*(c?2:1)*R.r(.92,1.08);}bus.emit('dealt',{n:this,d:Math.min(n,this.hp),c});}this.hp-=n;this.hitT=0.18;this.a.flash=0.9;this.a.squash(-2);this.vx+=dx*4;this.vz+=dz*4;fx.fur(this.x,this.y+0.5,this.z,this.a.coat.a);if(o.stun)this.st=Math.max(this.st,o.stun);
    if(this.hp<=0){this.ko(dx*(o.fling||4),o.fling?Math.min(7,o.fling*0.6):2.5,dz*(o.fling||4),by);return;}
    if(by?.isPlayer){if(!o.quiet)this.bark('hit');if(this.team==='civ'){if(this.role==='keeper')return;if(this.bold>0.72){this.target=by;this.set('fight');}else{this.panic=9;this.set('flee');}}else{this.alert=1;this.aware=1;this.target=by;if(this.state!=='ride')this.set('fight');bus.emit('ally',this);}}}
  ko(ix:number,iy:number,iz:number,by:any=null){if(this.dead)return;this.hp=0;this.set('ko',this.keep||this.role==='ped'?16:9);this.mark='';this.s.ko=1;snd.bonk(this);fx.stars(this.x,this.y+0.8,this.z,8);
    if(this.car){if(this.car.driver===this)this.car.driver=null;this.car=null;}
    // Ragdoll: the body tumbles in Rapier, carrying the limp animal
    this.holder=new THREE.Group();scene.add(this.holder);this.a.root.position.set(0,-0.22,0);this.a.root.rotation.set(0,0,0);this.holder.add(this.a.root);this.dyn=spawn('body',this.x,this.y+0.45,this.z,{mesh:this.holder,h:[0.24*this.a.shape.s,0.17*this.a.shape.s,0.42*this.a.shape.s],m:12,ry:this.yaw,vx:clamp(ix,-14,14),vy:iy,vz:clamp(iz,-14,14),life:60});
    if(by?.isPlayer){stat('kos');skill('combat',1.2);if(!this.robbed&&this.cash){cash(Math.round(this.cash*(1+bonus('luck')/100)),'');fx.money(this.x,this.y+0.6,this.z);this.robbed=true;}}bus.emit('ko',{n:this,by});this.onKo?.();}
  wake(){if(this.dyn?.gone)this.dyn=null;const p=this.dyn?.b.translation();if(p){this.x=p.x;this.z=p.z;this.y=floorAt(p.x,p.z,p.y+0.3);}if(this.dyn){kill(this.dyn);this.dyn=null;}scene.add(this.a.root);this.holder?.removeFromParent();this.holder=null;this.s.ko=0;this.hp=this.max*0.6;this.set(this.role==='ped'?'flee':'walk');this.panic=5;}
  startWalk(){let b=1e9;for(let i=0;i<NG;i++)for(let j=0;j<NG;j++){if(!nodeExists(i,j))continue;for(const sx of [-1,1])for(const sz of [-1,1]){const c=corner(i,j,sx,sz),d=dist2(c.x,c.z,this.x,this.z);if(d<b&&d>1){b=d;this.nav={i,j,sx,sz};}}}this.next(true);}
  next(first=false){const n=this.nav;if(!n)return;if(!first){const o:Nav[]=[];const {i,j,sx,sz}=n;
      const di=sx,dj=sz; // continue along the two blocks this corner touches, or cross a street
      if(i+di>=0&&i+di<NG&&nodeExists(i+di,j)&&(di>0?hE[i][j]:hE[i-1][j]))o.push({i:i+di,j,sx:-sx,sz},{i:i+di,j,sx:-sx,sz});
      if(j+dj>=0&&j+dj<NG&&nodeExists(i,j+dj)&&(dj>0?vE[i][j]:vE[i][j-1]))o.push({i,j:j+dj,sx,sz:-sz},{i,j:j+dj,sx,sz:-sz});
      o.push({i,j,sx:-sx,sz},{i,j,sx,sz:-sz});this.nav=R.pick(o);}
    const c=corner(this.nav.i,this.nav.j,this.nav.sx,this.nav.sz);this.tx=c.x+R.r(-0.9,0.9);this.tz=c.z+R.r(-0.9,0.9);}
  /** Steer towards a point at the given speed, sliding round obstacles. */
  go(x:number,z:number,v:number,dt:number,stop=0.4){const dx=x-this.x,dz=z-this.z,d=Math.hypot(dx,dz);if(d<stop){this.vx=damp(this.vx,0,10,dt);this.vz=damp(this.vz,0,10,dt);return true;}let a=Math.atan2(dx,dz);if(this.stuck>0){this.stuck-=dt;a+=this.cover||1.2;}const k=v>4?6:8;this.vx=damp(this.vx,Math.sin(a)*v,k,dt);this.vz=damp(this.vz,Math.cos(a)*v,k,dt);this.yaw=dampA(this.yaw,Math.atan2(this.vx,this.vz),9,dt);return false;}
  face(x:number,z:number,dt:number,k=9){this.yaw=dampA(this.yaw,Math.atan2(x-this.x,z-this.z),k,dt);}
  update(dt:number){
    const p=W.p,pp=p.pos,s=this.s,pd=dist2(this.x,this.z,pp.x,pp.z);this.t-=dt;this.bub-=dt;this.fire-=dt;this.hitT-=dt;this.atk+=dt;if(this.hitT<=0)this.a.flash=0;
    if(this.state==='ko'){if(this.dyn?.gone)this.dyn=null;if(this.dyn&&this.dyn.b){const q=this.dyn.b.translation();this.x=q.x;this.y=q.y-0.2;this.z=q.z;}if(pd<60){this.a.update(dt,s);if(R()<dt*3)fx.emitStar?.(this.x,this.y+0.7,this.z);}if(this.t<=0){if(this.role==='ped'||this.role==='keeper')this.wake();else if(!this.keep){fx.smoke(this.x,this.y+0.3,this.z,0xffffff,1,0.6);this.remove();}}return;}
    if(this.state==='ride'){return;}
    this.st-=dt;const stun=this.st>0;let v2=0;s.cower=0;s.phone=0;s.sit=0;s.dance=0;s.sleep=0;s.angry=0;s.lookY=damp(s.lookY,0,4,dt);
    const lasr=Combat.dot;if(lasr&&!stun&&this.role!=='keeper'&&!this.boss&&this.state!=='laser'&&dist2(this.x,this.z,lasr.x,lasr.z)<13&&(this.team!=='civ'||pd<25)&&R()<dt*3){this.friend=1;(this as any).prev=this.state;this.set('laser',5);}
    if(stun){this.vx=damp(this.vx,0,8,dt);this.vz=damp(this.vz,0,8,dt);if(R()<dt*6)fx.emitStar?.(this.x,this.y+0.95,this.z);s.cower=0.5;}
    else switch(this.state){
      case 'walk':{const rainRun=env.rain>0.4?1.7:1;if(this.go(this.tx,this.tz,this.spd*rainRun*this.walkMul,dt,0.9)){if(this.nav)this.next();else this.startWalk();if(R()<0.22)this.set('idle',R.r(2,6));}
        if(pd<4.5&&R()<dt*0.18)this.bark(env.rain>0.4&&R()<0.5?'rain':env.night>0.6&&R()<0.3?'night':'greet');
        // Dive out of the way of traffic
        for(const v of vehicles){if(v.speed<5)continue;const dx=this.x-v.x,dz=this.z-v.z,al=dx*v.fx+dz*v.fz;if(al>0&&al<v.speed*0.75+2){const lat=dx*v.fz-dz*v.fx;if(Math.abs(lat)<v.d.W*0.5+0.7){const sg=lat>=0?1:-1;this.vx=v.fz*sg*6.5;this.vz=-v.fx*sg*6.5;this.jump=0.3;if(v.driver===p)this.bark('car');this.set('dodge',0.55);break;}}}
        break;}
      case 'dodge':if(this.t<=0)this.set('walk');break;
      case 'idle':this.vx=damp(this.vx,0,8,dt);this.vz=damp(this.vz,0,8,dt);s.sit=this.bold<0.45?1:0;if(pd<6){this.face(pp.x,pp.z,dt,2);}if(this.t<=0&&this.role==='ped')this.set('walk');break;
      case 'dance':this.vx=this.vz=0;s.dance=1;break;
      case 'keeper':this.vx=this.vz=0;if(pd<9){this.face(pp.x,pp.z,dt,4);if(this.t<=0&&pd<5){this.t=14;this.bark('keeper');}}else this.yaw=dampA(this.yaw,this.home.yaw,2,dt);break;
      case 'cower':this.vx=damp(this.vx,0,8,dt);this.vz=damp(this.vz,0,8,dt);s.cower=1;if(this.t<=0)this.set(this.role==='keeper'?'keeper':'flee');break;
      case 'flee':{this.panic-=dt;const a=Math.atan2(this.x-pp.x,this.z-pp.z)+Math.sin(this.id+W.time*0.7)*0.5;this.go(this.x+Math.sin(a)*8,this.z+Math.cos(a)*8,this.spd*2.6+2,dt);if(R()<dt*0.35)this.bark('danger');if(this.panic<=0||pd>55){this.nav=null;this.startWalk();this.set('walk');}break;}
      case 'film':this.vx=this.vz=0;this.face(pp.x,pp.z,dt);s.phone=1;if(R()<dt*0.3)this.bark('film');if(pd<4){this.panic=6;this.set('flee');}if(this.t<=0||pd>32)this.set('walk');break;
      case 'call':this.vx=damp(this.vx,0,8,dt);this.vz=damp(this.vz,0,8,dt);this.face(pp.x,pp.z,dt,3);s.phone=1;this.mark='call';this.call+=dt/4.2;if(this.call>=1){this.mark='';this.call=0;bus.emit('reported',this);this.set('film',5);}if(pd<2.4&&R()<dt*0.8){this.mark='';this.call=0;this.panic=6;this.set('flee');}break;
      case 'follow':{const l=this.leader?.pos||this.leader||pp;const d=dist2(this.x,this.z,l.x,l.z);if(d>2.6)this.go(l.x,l.z,d>9?9.5:d>5?6:3.2,dt,2.2);else{this.vx=damp(this.vx,0,8,dt);this.vz=damp(this.vz,0,8,dt);if(W.p.moved<0.2&&W.time%9>6)s.sit=1;}if(d>70&&!W.cut){const q=W.p;this.x=q.x-Math.sin(q.yaw)*4;this.z=q.z-Math.cos(q.yaw)*4;this.y=floorAt(this.x,this.z,q.y+1);}
        const e=this.wpn&&W.npcs.find(n=>n.hostile&&n.team!=='ally'&&n.team!=='civ'&&dist2(n.x,n.z,this.x,this.z)<18);if(e){this.target=e;this.shoot(e,dt);}break;}
      case 'goto':if(this.go(this.tx,this.tz,this.spd*this.walkMul,dt,0.8)){if(this.route&&++this.ri<this.route.length){this.tx=this.route[this.ri].x;this.tz=this.route[this.ri].z;}else{this.set('idle',1e9);bus.emit('arrive',this);}}break;
      case 'laser':{if(!lasr||this.t<=0){this.set((this as any).prev==='fight'?'fight':this.role==='guard'?'guard':(this as any).prev||'walk');break;}this.go(lasr.x,lasr.z,7,dt,0.5);if(dist2(this.x,this.z,lasr.x,lasr.z)<0.9){this.jump=0.25;this.s.atk=(this.s.atk+1)%2;this.atk=this.atk>0.3?0:this.atk;}s.lookP=-0.4;break;}
      case 'calm':this.vx=this.vz=0;s.sit=1;this.face(pp.x,pp.z,dt,3);if(R()<dt)fx.hearts(this.x,this.y+0.9,this.z,1);if(this.t<=0)this.set(this.team==='civ'?'walk':this.role==='guard'?'guard':'walk');break;
      case 'guard':{ // patrols, notices, investigates
        if(this.route){if(this.t<=0){const q=this.route[this.ri%this.route.length];if(this.go(q.x,q.z,1.5,dt,0.6)){this.ri++;this.t=R.r(1.2,3.2);}}else{this.vx=damp(this.vx,0,8,dt);this.vz=damp(this.vz,0,8,dt);this.yaw+=Math.sin(W.time*0.8+this.id)*dt*0.7;}}else{this.go(this.home.x,this.home.z,1.5,dt,0.7);if(Math.hypot(this.vx,this.vz)<0.3)this.yaw=dampA(this.yaw,this.home.yaw+Math.sin(W.time*0.5+this.id)*0.9,2,dt);}
        this.percept(dt,pd);if(this.aware>0.35){this.face(pp.x,pp.z,dt,4);this.mark='?';if(R()<dt*0.4)this.bark('guard');}else this.mark='';
        if(this.aware>=1){this.mark='!';this.bark(this.team==='cop'?'cop':'guardsee',true);this.target=p;this.set('fight');bus.emit('spotted',this);for(const n of W.npcs)if(n!==this&&n.state==='guard'&&n.team===this.team&&dist2(n.x,n.z,this.x,this.z)<16){n.aware=1;}}break;}
      case 'chase':case 'fight':this.battle(dt,pd);break;
    }
    if(W.wanted.stars===0&&this.team==='cop'&&this.state==='fight'&&this.role==='cop'&&!this.keep){this.set('walk');this.mark='';this.nav=null;this.startWalk();}
    v2=Math.hypot(this.vx,this.vz);
    // Integrate with collision
    if(v2>0.02||this.vy||this.jump>0||this.y>this.home.y+99){this.x+=this.vx*dt;this.z+=this.vz*dt;opt.oneWay=true;const h=pushOut(this,this.y+0.05,this.y+0.6,this.R,0.42);opt.oneWay=false;
      if(h&&v2>0.5&&this.stuck<=0){const into=-(this.vx*hit.nx+this.vz*hit.nz);if(into>v2*0.35){this.stuck=0.7+R()*0.6;this.cover=(this.id%2?1:-1)*R.r(1.1,1.7);if(this.hostile&&hit.box&&hit.box.y1-this.y<1.25&&this.vy===0){this.vy=6.4;}else if(this.state==='walk'&&R()<0.25){this.next();}}}
      if(this.jump>0){this.jump=0;if(this.vy===0)this.vy=3.6;}
      const f=floorAt(this.x,this.z,this.y+0.05,0.12,this.vy>0?0.05:0.42);if(this.vy!==0||this.y>f+0.4){this.vy-=20*dt;this.y+=this.vy*dt;if(this.y<=f&&this.vy<=0){this.y=f;this.vy=0;}}else this.y=damp(this.y,f,18,dt);if(isWater(this.x,this.z)&&this.y<WATER-0.3){this.y=WATER-0.3;this.vy=0;s.swim=1;}else s.swim=0;}
    if(this.vy===0&&v2<=0.02){const f=this.y;void f;}
    s.speed=v2;s.ground=this.vy===0;s.vy=this.vy;s.atkT=this.atk;s.turn=0;
    // Animate at a reduced rate when far away
    const cd=Math.hypot(this.x-camera.position.x,this.z-camera.position.z);const vis=cd<120;if(vis!==this.shown){this.shown=vis;this.a.root.visible=vis;}
    if(vis){this.skip+=dt;if(cd<28||this.skip>(cd<60?0.033:0.066)){this.a.update(this.skip,s);this.skip=0;}this.sync();}
  }
  percept(dt:number,pd:number){this.seeT-=dt;if(this.seeT<=0){this.seeT=0.15+R()*0.1;this.see=this.canSee();if(!this.see&&W.p.noise>0.55&&pd<5+W.p.noise*4&&!W.p.hide){this.aware=Math.max(this.aware,0.5);}}if(this.see){this.aware=Math.min(1,this.aware+dt*(pd<4?3.5:pd<9?1.5:0.75)*[0.7,1,1.3][OPT.diff]);}else this.aware=Math.max(0,this.aware-dt*0.16);}
  shoot(t:any,dt:number){const w=WEAPONS[this.wpn];if(!w)return;const q=t.pos||t;this.face(q.x,q.z,dt,10);if(this.fire>0)return;this.fire=w.rate*(w.auto?1.6:2.4)+R()*0.5+(this.boss?0:0.3);if(w.auto&&R()<0.25)this.fire+=1.1;const d=dist2(this.x,this.z,q.x,q.z),ty=(q.y??0)+0.35;if(!los(this.x,this.y+0.75,this.z,q.x,ty,q.z))return;Combat.fire(this,this.wpn,q.x+(q.vx||0)*d/w.speed*0.6,ty+w.grav*Math.pow(d/w.speed,2)*0.5,q.z+(q.vz||0)*d/w.speed*0.6,0.05+[0.05,0.025,0.01][OPT.diff]);}
  battle(dt:number,pd:number){
    const t=this.target||W.p,q=t.pos||t,d=dist2(this.x,this.z,q.x,q.z),dy=(t.y??q.y)-this.y;this.s.angry=0.8;this.mark=this.team==='civ'?'':'!';
    if(t.isPlayer){this.seeT-=dt;if(this.seeT<=0){this.seeT=0.3;this.see=this.canSee(this.team==='cop'?38:30);}if(this.see){this.alert=9;(this as any).lx=q.x;(this as any).lz=q.z;}else{this.alert-=dt;if(this.alert<0){this.mark='';this.aware=0;this.target=null;if(this.role==='cop')this.bark('coplost');this.set(this.role==='guard'||this.role==='gang'?'guard':'walk');if(this.state==='walk'){this.nav=null;this.startWalk();}return;}}
      if(t.koT>0){this.vx=this.vz=0;this.s.sit=1;return;}if(this.home&&this.role==='guard'&&dist2(this.x,this.z,this.home.x,this.home.z)>this.leash){this.set('guard');this.aware=0;return;}}
    else if(t.state==='ko'||t.state==='gone'){this.target=null;this.set(this.leader?'follow':this.role==='guard'?'guard':'walk');return;}
    const gx=t.isPlayer&&!this.see?(this as any).lx??q.x:q.x,gz=t.isPlayer&&!this.see?(this as any).lz??q.z:q.z;
    if(R()<dt*0.12)this.bark(this.team==='cop'?(dy>3?'copsee':'cop'):this.team==='civ'?'fight':this.team==='boss'?'guardsee':this.team==='ally'?'fight':this.team);
    const ranged=!!this.wpn&&(d>2.6||dy>1.4);
    if(ranged){const want=this.boss?7:9;if(d>want+5||!this.see&&t.isPlayer)this.go(gx,gz,6.2,dt,1.5);else if(d<want-4)this.go(this.x*2-gx,this.z*2-gz,3.5,dt);else{const a=Math.atan2(gx-this.x,gz-this.z)+(Math.sin(W.time*0.6+this.id)>0?1.57:-1.57);this.vx=damp(this.vx,Math.sin(a)*2,5,dt);this.vz=damp(this.vz,Math.cos(a)*2,5,dt);this.face(gx,gz,dt,10);}if(d<34)this.shoot(t,dt);}
    else{const reach=1.15*this.a.shape.s+(t.car?1.3:0);if(d>reach)this.go(gx,gz,(this.team==='cop'?7.6:this.boss?7.2:6.6)*(this.a.shape.id==='bull'?0.9:1),dt,0.6);else{this.vx=damp(this.vx,0,10,dt);this.vz=damp(this.vz,0,10,dt);this.face(q.x,q.z,dt,12);}
      if(d<reach+0.35&&Math.abs(dy)<1.3&&this.fire<=0){this.fire=this.boss?0.95:1.25+R()*0.5;this.atk=-0.18;this.s.atk=(this.s.atk+1)%2;const n=this;setTimeout(()=>{if(n.dead||n.st>0||n.state==='gone')return;snd.swipe(n);const e=t.pos||t;if(dist2(n.x,n.z,e.x,e.z)<reach+0.7&&Math.abs((t.y??e.y)-n.y)<1.4){const l=Math.hypot(e.x-n.x,e.z-n.z)||1;if(t.car)t.car.damage(4,n);t.hurt(n.boss?17:n.a.shape.id==='bull'?12:8,n,(e.x-n.x)/l,(e.z-n.z)/l);}},200);}
      if(this.boss&&d>4&&d<13&&this.fire<=0&&R()<dt*0.7){this.fire=2;this.vy=6;this.vx=(q.x-this.x)/d*12;this.vz=(q.z-this.z)/d*12;this.bark('kennel');}}
  }
  sync(){const r=this.a.root;if(this.state==='ko'||this.car)return;r.position.set(this.x,this.y,this.z);r.rotation.y=this.yaw;}
}
/* ---------- population ---------- */
export function makeGang(k:'kings'|'kennel'|'trash'|'cop'|'swat'|'guard',x:number,z:number,o:any={}){const l=lookFor(k);return new Npc(l.sh,{...l.c,fur:0.01},x,z,{team:k==='swat'?'cop':k==='guard'?'kennel':k as Team,role:k==='cop'||k==='swat'?'cop':'guard',hp:k==='swat'?110:k==='cop'?55:60,...o});}
export function makePed(x:number,z:number){const [sh,c]=pickLook();const n=new Npc(sh,c,x,z);n.startWalk();return n;}
export let crowd={max:26};
const spawnedKeepers=new Map<Prop,Npc>(),guardN=new Map<any,Npc>();
let ps=0;const KL:[string,Partial<Coat>,string][]=[['tabby',{a:0xf4efe8,b:0xffffff,c:0xe88a9a,pat:4,eye:0x59b8ff,outfit:1,oc:0xff8ab0,hat:'party'},'Mabel'],['bull',{a:0x8a6a4a,b:0xe8dccc,c:0x4a3a2a,pat:3,eye:0x4a3020,outfit:1,oc:0x5a6a3a,hat:'cap'},'Sarge'],['raccoon',{a:0x8a8780,b:0xe8e4dc,c:0x26242a,pat:5,eye:0x7a4a20,outfit:4,oc:0xe87a2e,hat:'beanie'},'Wrench'],['rabbit',{a:0xe8dccc,b:0xffffff,c:0xb8a890,pat:0,eye:0x7a3a3a,outfit:3,oc:0x2a3a5a,glasses:'round'},'Penelope'],['mouse',{a:0xa8a29c,b:0xe8e0d8,c:0x7a746e,pat:0,eye:0x1a1a1a,hat:'headset'},'Bit'],['fox',{a:0xe0702e,b:0xfff0e0,c:0x33221c,pat:2,eye:0xd8a030,outfit:3,oc:0x2a3a5a},'Reyna'],['dog',{a:0xf0e6d8,b:0xffffff,c:0xb87a44,pat:4,eye:0x3a2a1a,outfit:4,oc:0xffffff,od:0x5aa9a4},'Dr. Biscotti'],['shep',{a:0xb88a50,b:0xe0c890,c:0x2e221a,pat:7,eye:0x6a4a2a,outfit:4,oc:0x27407a,hat:'police'},'Sgt. Rolf'],['persian',{a:0xe8c8b0,b:0xfff0e4,c:0xc89a80,pat:8,eye:0xe8a030,outfit:2,oc:0xff5c9e,hat:'sunhat'},'Madame Fifi'],['fox',{a:0x4a4a5a,b:0xe0e0f0,c:0x1a1a22,pat:2,eye:0x5affea,hat:'headset',glasses:'visor'},'DJ Velvet'],['possum',{a:0xb8b4b0,b:0xf4f0ec,c:0x5a5654,pat:8,eye:0x1a1a1a,hat:'cowboy'},'Old Mudge']];
export function populate(dt:number){
  const p=W.p.pos;if(dist2(p.x,p.z,W.lx,W.lz)>45)W.fill=1.6;W.lx=p.x;W.lz=p.z;W.fill-=dt;const fill=W.fill>0;ps-=dt;if(ps>0)return;ps=fill?0.1:0.35;
  const d=districtAt(p.x,p.z),h=env.hour;let want=crowd.max*(d===D.NEON?1:d===D.DOWNTOWN?0.95:d===D.LITTER?0.9:d===D.HEIGHTS?0.35:d===D.DOCKS?0.4:0.08);const busy=h>7&&h<21?1:h>=21||h<2?(d===D.NEON?0.9:0.45):0.25;want*=busy*(env.rain>0.4?0.55:1);
  let peds=0;for(let i=W.npcs.length-1;i>=0;i--){const n=W.npcs[i];if(n.keep)continue;const dd=dist2(n.x,n.z,p.x,p.z);if(dd>98&&(n.role==='ped'||n.role==='gang')||dd>170&&n.role==='cop'){n.remove();continue;}if(n.role==='ped')peds++;}
  for(let k=0;k<(fill?12:5)&&peds<want;k++){const a=R()*6.28,r=R.r(fill?7:22,fill?58:74),x=p.x+Math.cos(a)*r,z=p.z+Math.sin(a)*r;let bi=0,bj=0,b=1e9;for(let i=0;i<NG;i++)for(let j=0;j<NG;j++){if(!nodeExists(i,j))continue;const q=dist2(X[i],Z[j],x,z);if(q<b){b=q;bi=i;bj=j;}}if(b>70)continue;
    const ax=R()<0.5;let sx=R()<0.5?-1:1,sz=R()<0.5?-1:1;const c=corner(bi,bj,sx,sz);const along=R()*70;if(ax){if(bi+sx<0||bi+sx>=NG||!(sx>0?hE[bi][bj]:hE[bi-1][bj]))continue;c.x+=sx*along;}else{if(bj+sz<0||bj+sz>=NG||!(sz>0?vE[bi][bj]:vE[bi][bj-1]))continue;c.z+=sz*along;}
    const di=districtAt(c.x,c.z);if(di===D.MANGROVE||di===D.OCEAN)continue;const dd=dist2(c.x,c.z,p.x,p.z);if(dd<(fill?6:20)||dd>88)continue;
    const cx=camera.matrixWorld.elements,inv=(c.x-camera.position.x)*-cx[8]+(c.z-camera.position.z)*-cx[10];if(!fill&&inv>0&&dd<48&&los(camera.position.x,camera.position.y,camera.position.z,c.x,terrain(c.x,c.z)+0.8,c.z))continue;
    if(floorAt(c.x,c.z,99)>terrain(c.x,c.z)+0.3&&!((opt.oneWay=true)&&(opt.oneWay=false)))if(ceilAt(c.x,c.z,terrain(c.x,c.z)+0.3)<terrain(c.x,c.z)+1.5)continue;
    makePed(c.x,c.z);peds++;}
  // Shopkeepers and estate guards exist only while you are close
  for(const pr of props){if(pr.t!=='keeper')continue;const dd=dist2(pr.x,pr.z,p.x,p.z),n=spawnedKeepers.get(pr);if(dd<55&&!n){const l=KL[pr.c]||KL[0],it=interiors.find(i=>pr.x>i.x0-1&&pr.x<i.x1+1&&pr.z>i.z0-1&&pr.z<i.z1+1);const yaw=it?Math.atan2(it.door.x-pr.x,it.door.z-pr.z):0;const c:any={a:0,b:0,c:0,pat:0,eye:0,nose:0x9a5a5a,fur:0.01,...l[1]};const k=new Npc(l[0],c,pr.x,pr.z,{role:'keeper',keep:true,y:pr.y,yaw,name:l[2],hp:80});k.set('keeper');if(pr.c===9)k.set('dance');spawnedKeepers.set(pr,k);}else if(dd>75&&n){n.remove();spawnedKeepers.delete(pr);}}
  for(const g of guards){const dd=dist2(g.x,g.z,p.x,p.z),n=guardN.get(g);if(dd<70&&!n){const k=makeGang('guard',g.x,g.z,{y:g.y,role:'guard',keep:true});k.route=[{x:g.x,z:g.z},{x:g.x-10,z:g.z+3},{x:g.x-6,z:g.z-9},{x:g.x+5,z:g.z-6}];k.set('guard');k.leash=38;k.range=16;guardN.set(g,k);}else if(dd>95&&n){n.remove();guardN.delete(g);}}
}
/* ---------- reactions to noise and crime ---------- */
export function witnesses(x:number,z:number,r:number){return W.npcs.filter(n=>!n.dead&&n.state!=='gone'&&n.state!=='ride'&&dist2(n.x,n.z,x,z)<r);}
bus.on('meow',(e:any)=>{for(const n of witnesses(e.x,e.z,5)){if(n.team!=='civ'||n.role!=='ped'||n.st>0)continue;n.face(e.x,e.z,1);if(e.beg&&n.state!=='flee'&&!n.robbed){n.robbed=true;const ch=0.35+W.p.def.stats.charm*0.35+lvl('charm')*0.3;if(R()<ch){const c=Math.round(R.r(4,18)*(1+W.p.def.stats.charm));cash(c,'Begging');n.bark('beg',true);fx.hearts(n.x,n.y+0.9,n.z,3);skill('charm',1.2);stat('begs');}else n.bark('begno',true);}else if(R()<0.4)n.bark('greet');break;}});
bus.on('hiss',(e:any)=>{let c=0;for(const n of witnesses(e.x,e.z,6)){if(n.team==='civ'&&n.role==='ped'){n.mark='';n.call=0;n.panic=6;n.set('flee');n.bark('hiss');c++;}else if(n.role==='guard'&&R()<0.3&&n.hp<n.max*0.4){n.st=1.5;}}if(c)skill('charm',0.3);});
bus.on('purr',(dt:number)=>{const p=W.p;for(const n of witnesses(p.x,p.z,3)){if(n.team!=='civ'||n.role==='keeper'||n.state==='calm')continue;n.friend+=dt;if(n.friend>1.4){n.friend=-20;n.mark='';n.call=0;n.set('calm',6);n.bark('purr',true);skill('charm',1.5);fx.hearts(n.x,n.y+0.9,n.z,4);if(R()<0.5){cash(R.i(5,25),'Tips');}}}});
bus.on('calm',(e:any)=>{for(const n of witnesses(e.x,e.z,e.r)){if(n.boss){n.st=2;continue;}n.mark='';n.call=0;n.aware=0;n.target=null;n.set('calm',e.d+R()*2);}if(W.wanted.stars>0)W.wanted.heat=Math.max(0,W.wanted.heat-25);});
bus.on('stunall',(e:any)=>{for(const n of witnesses(e.x,e.z,e.r)){n.st=e.d*(n.boss?0.5:1);n.mark='';n.call=0;}for(const v of vehicles)if(v.driver&&!v.driver.isPlayer&&dist2(v.x,v.z,e.x,e.z)<e.r)v.brk=e.d;});
bus.on('vanish',()=>{for(const n of W.npcs){if(n.target===W.p){n.alert=0.6;n.see=false;}n.aware=0;}});


