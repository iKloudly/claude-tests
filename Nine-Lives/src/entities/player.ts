import * as THREE from 'three';
import { Animal, SHAPES, newAS, AS, Coat, HATS } from './animal';
import { CATS, CatDef } from '../data/cats';
import { S, OPT, stat, skill, lvl, cash, perk, bonus } from '../core/state';
import { inp, down, pressed, consume, digit } from '../core/input';
import { clamp, clamp01, damp, dampA, wrapA, lerp, bus, R, smooth } from '../core/util';
import { floorAt, pushOut, hit, ceilAt, raycast, ray, F, opt, groundBox, Box } from '../world/collide';
import { isWater, WATER, surface, terrain } from '../world/terrain';
import { scene, env } from '../world/env';
import { fx } from '../systems/fx';
import { snd } from '../systems/audio';
import { W, shake } from '../systems/ctx';
import { Vehicle, nearestVehicle } from './vehicle';
import { propsNear, TYPES } from '../world/props';
import { knock, dyn, push } from '../systems/physics';
import { Combat } from '../systems/combat';
import { WEAPONS, WORDER } from '../data/weapons';
import { caster } from '../world/light';

const G=21;
const tv=new THREE.Vector3(),tp=new THREE.Vector3(),tj=new THREE.Vector3(),tq=new THREE.Quaternion(),te=new THREE.Euler();
/** The glider is a corner-shop carrier bag, held by the handles. */
const mkBag=()=>{const g=new THREE.SphereGeometry(.62,20,9,0,Math.PI*2,0,1.45);const p=g.attributes.position;for(let i=0;i<p.count;i++){const x=p.getX(i),y=p.getY(i),z=p.getZ(i),a=Math.atan2(z,x),k=1+.07*Math.sin(a*8)*(1-y/.7);p.setXYZ(i,x*k*1.15,y*.62+.45,z*k*.85);}g.computeVertexNormals();const m=new THREE.Mesh(g,new THREE.MeshStandardMaterial({color:0xf7f4ec,roughness:.45,side:THREE.DoubleSide,transparent:true,opacity:.9}));caster(m);const l:number[]=[];for(const [x,z] of [[.6,.35],[-.6,.35],[.6,-.35],[-.6,-.35]])l.push(x,.5,z,x*.16,-.32,z*.3);const lg=new THREE.BufferGeometry();lg.setAttribute('position',new THREE.Float32BufferAttribute(l,3));m.add(new THREE.LineSegments(lg,new THREE.LineBasicMaterial({color:0xe8e2d4})));return m;};
export class Player{
  isPlayer=true;def:CatDef;a:Animal;s:AS=newAS();x=0;y=0;z=0;vx=0;vy=0;vz=0;yaw=0;hp=100;stam=100;ground=true;coy=0;buf=0;climb:Box=null;cnx=0;cnz=0;car:Vehicle=null;crouch=false;swim=false;sprint=false;aim=false;
  sitting=false;vault:any=null;blockT=0;inv=0;dodgeT=0;atkT=9;combo=0;comboT=0;pounceT=0;abilT=0;abilCd=0;koT=0;hide:any=null;napT=0;busy=0;danceT=0;stepD=0;peak=0;air=0;hurtT=0;jumpCd=0;climbCd=0;lookY=0;lookP=0;purrT=0;meowT=0;fly=0;moved=0;target:any=null;fireCd=0;wallrun=0;noise=0;wetT=0;fallFrom=0;enterT=0;frozen=false;combatT=0;carIn=0;lastCar:Vehicle=null;swatV=0;
  get maxHp(){return 60+this.def.stats.health*80+(S.d.level-1)*3+(perk('fur')?30:0)+bonus('hp');} get maxStam(){return 90+lvl('agility')*60+(perk('lungs')?40:0)+bonus('stam');}
  // Drawn pose: eases over every snap in the simulated one
  vp=new THREE.Vector3();vo=new THREE.Vector3();lt=new THREE.Vector3();vq=new THREE.Quaternion();vt=1;vkey=0;vreset=true;hop:{p:THREE.Vector3,q:THREE.Quaternion,t:number}=null;glide=0;jumps=0;bag:THREE.Mesh=null;top=0;
  get H(){return this.crouch?0.3:0.62;} get R(){return 0.2*Math.min(1.15,this.a.shape.s);}
  build(){this.def=CATS.find(c=>c.id===S.d.cat)||CATS[0];const old=this.a;const c:Coat={...this.def.coat,...S.d.coat,hat:S.d.hat,glasses:S.d.glasses,outfit:S.d.outfit};this.a=new Animal(SHAPES[this.def.shape],c,0.018,OPT.preset==='low'?0:OPT.preset==='medium'?7:10);if(old){this.a.root.position.copy(old.root.position);const par=old.root.parent;old.dispose();(par||scene).add(this.a.root);}else scene.add(this.a.root);Combat.mountWeapon();}
  place(x:number,y:number,z:number,yaw=this.yaw){if(this.car)this.exit(true);this.x=x;this.z=z;this.y=y;this.vx=this.vy=this.vz=0;this.yaw=yaw;this.peak=y;this.climb=null;this.vault=null;this.ground=true;this.vreset=true;}
  get pos(){return this.car||this;}
  hurt(n:number,by:any=null,dx=0,dz=0,kind='hit'){if(this.inv>0||this.koT>0||W.cut||S.mode==='menu')return;n*=[0.55,1,1.45][OPT.diff]*(1-Math.min(.5,bonus('armor')/100));if(this.car)n*=0.55;this.hp-=n;this.hurtT=0.5;this.combatT=8;if(!this.car){this.a.flash=0.8;this.vx+=dx*3;this.vz+=dz*3;this.a.squash(-1.6);if(this.climb&&n>8){this.climb=null;this.climbCd=0.6;}}snd.hit(this.pos);if(R()<0.4)snd.meow(this.pos,this.def.voice,'angry');shake(clamp01(n/30)*0.5);bus.emit('hurt',{n,by,kind});if(this.hp<=0){this.hp=0;this.down();}}
  down(){this.koT=0.01;this.s.ko=1;this.vx=this.vz=0;if(this.car){this.exit(true);}snd.yowl(this.pos,this.def.voice*0.8);fx.stars(this.x,this.y+0.8,this.z,8);bus.emit('wasted');}
  revive(x:number,y:number,z:number){this.koT=0;this.s.ko=0;this.a.ko=0;this.hp=this.maxHp;this.stam=this.maxStam;this.inv=2.5;this.place(x,y,z,0);}
  enter(v:Vehicle){if(this.car)return;this.climb=null;this.car=v;v.parked=false;v.driver=this;v.ai=null;v.idle=0;this.enterT=0.35;this.carIn=0;this.crouch=false;v.g.updateMatrixWorld();const hp=this.a.root.getWorldPosition(new THREE.Vector3()),hq=this.a.root.getWorldQuaternion(new THREE.Quaternion());v.g.worldToLocal(hp);hq.premultiply(v.g.getWorldQuaternion(new THREE.Quaternion()).invert());v.g.add(this.a.root);this.hop=hp.length()<6&&!this.vreset?{p:hp,q:hq,t:0}:null;this.a.root.position.set(v.d.seat[0],v.d.seat[1]-0.2,v.d.seat[2]);this.a.root.rotation.set(0,0,0);if(this.bag)this.bag.visible=false;snd.thud(v,0.6);bus.emit('enter',v);stat('vehicles');}
  exit(force=false){const v=this.car;if(!v)return;if(!force&&v.speed>16)return;this.car=null;v.driver=null;v.thr=0;v.parked=v.speed<2;v.siren=false;this.lastCar=v;this.hop=null;this.a.root.getWorldPosition(this.vp);this.a.root.getWorldQuaternion(this.vq);scene.add(this.a.root);let ok=false;for(const s of [1,-1,0]){const px=v.x+(s?v.fz*s*(v.d.W/2+0.5):-v.fx*(v.d.L/2+0.6)),pz=v.z+(s?-v.fx*s*(v.d.W/2+0.5):-v.fz*(v.d.L/2+0.6));const f=floorAt(px,pz,v.y+0.6,0.15,0.5);const q={x:px,z:pz};if(!pushOut(q,f+0.1,f+0.7,0.2,0.3)||s===0){this.x=q.x;this.z=q.z;this.y=Math.max(f,v.boat?WATER+0.7:f);ok=true;break;}}void ok;
    this.vx=v.vx*0.6;this.vz=v.vz*0.6;this.vy=v.speed>4?4:1.5;this.ground=false;this.peak=this.y;this.yaw=v.ry;this.a.root.scale.setScalar(this.a.shape.s);this.lt.set(this.x,this.y,this.z);this.vo.copy(this.vp).sub(this.lt);if(this.vo.length()>4)this.vo.set(0,0,0);this.vt=0;this.vkey=0;this.vreset=false;snd.thud(v,0.4);bus.emit('exit',v);if(v.boat){const q=W.time;void q;}}
  ability(){const d=this.def;if(this.abilCd>0||this.koT>0){snd.no();return;}if(this.car&&d.abil!=='yowl'&&d.abil!=='purr'&&d.abil!=='zoomies'){snd.no();return;}
    this.abilCd=d.cd*(1-lvl(d.abil==='vanish'?'stealth':d.abil==='purr'?'charm':'agility')*0.3);this.abilT=d.dur;stat('abilities');const p=this.pos;
    if(d.abil==='zoomies'){snd.meow(p,1.2,'chirp');snd.power();if(this.car)this.car.boost=2;}
    else if(d.abil==='purr'){bus.emit('calm',{x:p.x,z:p.z,r:15,d:d.dur});fx.hearts(p.x,p.y+0.9,p.z,10);fx.ring(p.x,p.y+0.4,p.z,9,0xff8ac0,0.9);skill('charm',2);}
    else if(d.abil==='vanish'){snd.power();fx.smoke(this.x,this.y+0.3,this.z,0x2a2040,1.6,0.8);for(let i=0;i<8;i++)fx.smoke(this.x,this.y+0.3,this.z,0x3a2a60,1.4,0.6);bus.emit('vanish');}
    else if(d.abil==='pound'){this.vy=this.ground?6.5:Math.max(this.vy,2);this.ground=false;this.wallrun=-1;}
    else if(d.abil==='yowl'){snd.yowl(p,d.voice);for(let i=0;i<3;i++)setTimeout(()=>fx.ring(p.x,p.y+0.6,p.z,11,0xffe27a,0.5),i*140);bus.emit('stunall',{x:p.x,y:p.y,z:p.z,r:12,d:4});shake(0.4);}
    else if(d.abil==='wallrun'){snd.power();}}
  slam(){this.wallrun=0;snd.boom(this);shake(0.9);fx.ring(this.x,this.y+0.15,this.z,8,0xffc27a,0.4);fx.dust(this.x,this.y,this.z,22,2.4);bus.emit('shock',{x:this.x,y:this.y,z:this.z,r:7,f:11,dmg:45});this.a.squash(-5);}
  attack(){const w=S.d.wpn;if(w!=='claws'){Combat.playerFire(this);return;}if(this.atkT<0.24)return;
    const spd=Math.hypot(this.vx,this.vz);if((!this.ground&&!this.climb)||(this.sprint&&spd>6.5)){if(this.pounceT<=0){const t=Combat.softTarget(this,6);let dx=Math.sin(this.yaw),dz=Math.cos(this.yaw);if(t){dx=t.x-this.x;dz=t.z-this.z;const l=Math.hypot(dx,dz)||1;dx/=l;dz/=l;this.yaw=Math.atan2(dx,dz);}this.vx=dx*11.5;this.vz=dz*11.5;this.vy=Math.max(this.vy,3.6);this.ground=false;this.pounceT=0.55;snd.meow(this,this.def.voice,'chirp');}return;}
    this.combo=this.comboT>0?(this.combo+1)%4:0;this.comboT=0.7;this.atkT=0;this.s.atk=this.combo;const t=Combat.softTarget(this,3.2);if(t){this.yaw=Math.atan2(t.x-this.x,t.z-this.z);const d=Math.hypot(t.x-this.x,t.z-this.z);if(d>1&&this.ground){this.vx+=Math.sin(this.yaw)*Math.min(5,d*3);this.vz+=Math.cos(this.yaw)*Math.min(5,d*3);}}snd.swipe(this);this.swatV=0.09;}
  private swat(){const heavy=this.combo===3,dx=Math.sin(this.yaw),dz=Math.cos(this.yaw),px=this.x+dx*0.55,pz=this.z+dz*0.55;
    const hits=Combat.melee(this,px,this.y+0.4,pz,1.05,WEAPONS.claws.dmg*(0.55+this.def.stats.melee*0.85)*(heavy?2:1)*(1+lvl('combat')*0.5),heavy?7:3);
    for(const p of propsNear(px,pz,1.05,q=>!!TYPES[q.t]?.dyn&&Math.abs(q.y-this.y)<1.35))knock(p,dx*R.r(2.5,4.5)+R.r(-.8,.8),R.r(1.4,3),dz*R.r(2.5,4.5)+R.r(-.8,.8));
    for(const d of dyn){const t=d.b.translation();if(Math.hypot(t.x-px,t.z-pz)<0.9&&Math.abs(t.y-this.y-0.3)<1)push(d,dx*5,2.5,dz*5);}
    if(heavy&&perk('quake')&&this.ground){fx.ring(px,this.y+.1,pz,3,0xffc27a,.3);bus.emit('shock',{x:px,y:this.y,z:pz,r:3.2,f:6,dmg:16});}
    if(hits){W.hitstop=heavy?0.09:0.045;shake(heavy?0.3:0.12);}else if(ray.t)0;}
  update(dt:number,cam:{yaw:number,pitch:number}){
    const d=this.def.stats,s=this.s,ag=lvl('agility');this.inv-=dt;this.atkT+=dt;this.comboT-=dt;this.abilCd=Math.max(0,this.abilCd-dt);this.abilT=Math.max(0,this.abilT-dt);this.hurtT=Math.max(0,this.hurtT-dt);this.combatT=Math.max(0,this.combatT-dt);this.fireCd-=dt;this.jumpCd-=dt;this.climbCd-=dt;this.meowT-=dt;this.enterT-=dt;this.danceT-=dt;this.noise=Math.max(0,this.noise-dt*2);
    this.a.flash=clamp01(this.hurtT*1.6)*(this.hurtT>0.25?1:0);if(this.swatV>0){this.swatV-=dt;if(this.swatV<=0)this.swat();}
    {const cap=this.maxHp*(perk('heal')?1:.5);if(this.hp<cap&&this.combatT<=0&&this.koT<=0)this.hp=Math.min(cap,this.hp+dt*(perk('heal')?7:4));}
    const act=S.mode==='play'&&!W.cut&&this.koT<=0&&!this.frozen;const ax=act?inp.ax:0,ay=act?inp.ay:0;
    if(this.car){this.drive(dt,act,ax,ay);return;}
    if(this.koT>0){this.koT+=dt;s.ko=1;}
    // Wish direction in world space
    const cy=cam.yaw,mag=Math.min(1,Math.hypot(ax,ay)),fxx=Math.sin(cy),fzz=Math.cos(cy);let wx=0,wz=0;if(mag>0.05){wx=fxx*ay-fzz*ax;wz=fzz*ay+fxx*ax;const l=Math.hypot(wx,wz);wx/=l;wz/=l;}
    const zoom=this.def.abil==='zoomies'&&this.abilT>0;
    if(act){
      if(OPT.holdSprint)this.sprint=down('sprint')&&mag>0.3;else if(pressed('sprint'))this.sprint=!this.sprint;if(mag<0.2)this.sprint=false;
      if(!OPT.holdCrouch){if(pressed('crouch'))this.crouch=!this.crouch;}else this.crouch=down('crouch');if(this.sprint&&!OPT.holdCrouch)this.crouch=false;
      if(!this.crouch&&this.ground&&ceilAt(this.x,this.z,this.y+0.25,0.15)<this.y+0.6)this.crouch=true;
      this.aim=S.d.wpn!=='claws'&&(OPT.holdAim?down('aim'):pressed('aim')?!this.aim:this.aim);
      if(pressed('jump'))this.buf=0.14;if(pressed('abil'))this.ability();
      if(pressed('meow')){this.purrT=0;this.meowT=0.35;}if(down('meow'))this.purrT+=dt;else{if(this.meowT>0&&this.purrT<0.35&&this.purrT>0){this.meow();this.meowT=0;}this.purrT=0;}
      if(this.purrT>0.35){if(R()<dt*2)fx.hearts(this.x,this.y+0.8,this.z,1);bus.emit('purr',dt);}
      if(pressed('hiss')){snd.hiss(this);s.angry=1;bus.emit('hiss',{x:this.x,z:this.z});}
      if(pressed('dodge')&&this.dodgeT<=0&&this.ground&&this.stam>14){this.dodgeT=0.34;this.inv=Math.max(this.inv,0.34);this.stam-=14;const m=mag>0.1;const dx=m?wx:-Math.sin(this.yaw),dz=m?wz:-Math.cos(this.yaw);this.vx=dx*12;this.vz=dz*12;this.vy=2.2;this.a.squash(-2);snd.swipe(this);fx.dust(this.x,this.y,this.z,5);}
      const auto=S.d.wpn!=='claws'&&WEAPONS[S.d.wpn].auto;if(auto?down('fire'):pressed('fire'))this.attack();
      if(mag>0.1||this.buf>0||pressed('fire')){this.danceT=0;this.napT=0;if(this.hide&&mag>0.1){this.hide=null;this.a.root.visible=true;}}
      const dg=digit();if(dg&&WORDER[dg-1]&&S.d.weapons.includes(WORDER[dg-1]))Combat.select(WORDER[dg-1]);if(inp.wheel&&S.mode==='play')Combat.cycle(inp.wheel);
    }else{this.sprint=false;}
    s.angry=Math.max(0,s.angry-dt*1.4);this.dodgeT-=dt;this.buf-=dt;this.pounceT-=dt;
    const wp=OPT.assist?1:1;void wp;
    const rainy=this.def.id==='pharaoh'&&env.rain>0.3&&!W.interior?0.8:1;
    let top=mag*(this.crouch?2.1:this.aim?2.6:this.sprint&&this.stam>1?8.2+d.speed*2.6+ag*1.4:4.9+d.speed*0.8)*rainy*(1+bonus('speed')/100+(perk('legs')?.08:0));if(zoom)top*=1.65;if(this.glide>0)top=10.5;if(this.swim)top=mag*3;
    if(this.sprint&&this.ground&&mag>0.3&&!zoom)this.stam-=dt*(7-ag*3);else if(!this.climb)this.stam+=dt*(this.ground?22:4)*(perk('lungs')?1.3:1);
    if(this.stam<=0){this.stam=0;this.sprint=false;if(this.climb){this.climb=null;this.climbCd=0.9;this.vx=this.cnx*2;this.vz=this.cnz*2;bus.emit('tip','stamina');}}this.stam=Math.min(this.stam,this.maxStam);
    if(this.vault)this.vaulting(dt);
    else if(this.climb)this.climbing(dt,ax,ay,act);
    else{
      const k=this.dodgeT>0?1.5:this.ground?(mag>0.05?(top>6?7.5:10.5):11):this.swim?4:this.pounceT>0?0.4:3.4;const tx=wx*top,tz=wz*top;
      if(this.dodgeT<=0||!this.ground){this.vx=damp(this.vx,mag>0.05||this.ground||this.swim?tx:this.vx*0.98,k,dt);this.vz=damp(this.vz,mag>0.05||this.ground||this.swim?tz:this.vz*0.98,k,dt);}
      const sp=Math.hypot(this.vx,this.vz);
      if(this.aim){this.yaw=dampA(this.yaw,cam.yaw,18,dt);}else if(sp>0.4&&mag>0.05){const want=Math.atan2(this.vx,this.vz),o=this.yaw;this.yaw=dampA(this.yaw,want,this.ground?lerp(13,8,clamp01(sp/11)):this.glide>0?3:5,dt);s.turn=damp(s.turn,clamp(wrapA(want-o)*5,-3,3),9,dt);}else s.turn=damp(s.turn,0,9,dt);
      // Jump with buffering and coyote time; crouch-jump is a long leap
      this.coy=this.ground?0.13:this.coy-dt;
      if(this.ground||this.swim)this.jumps=0;
      if(this.buf>0&&!this.ground&&this.coy<=0&&!this.swim&&this.jumps<1&&this.jumpCd<=0&&act&&perk('double')&&this.wallrun>=0){this.buf=0;this.jumps++;this.jumpCd=.18;this.vy=7.4+d.agility;if(mag>.1){this.vx=lerp(this.vx,wx*Math.max(top,5),.7);this.vz=lerp(this.vz,wz*Math.max(top,5),.7);}this.peak=this.y;this.a.squash(3);fx.ring(this.x,this.y+.05,this.z,1.1,0xffffff,.25);snd.swipe(this);}
      if(this.buf>0&&(this.coy>0||this.swim)&&this.jumpCd<=0&&act){this.buf=0;this.coy=0;this.jumpCd=0.18;const j=(7.7+d.agility*1.5+ag*0.8);
        if(this.crouch&&!this.swim&&mag>0.1){this.vy=j*0.92;this.vx=wx*(11+d.agility*2);this.vz=wz*(11+d.agility*2);this.pounceT=0.5;this.crouch=false;skill('agility',0.25);}else this.vy=this.swim?6.5:j;
        this.ground=false;this.swim=false;this.peak=this.y;this.a.squash(2.4);snd.step(this,2,2.4);stat('jumps');}
      // Bag chute: hold jump on the way down
      const gl=act&&perk('glide')&&!this.ground&&!this.swim&&this.vy<-.8&&this.wallrun>=0&&down('jump')&&(this.glide>0||this.air>.28);if(gl){if(this.glide<=0){snd.swipe(this);this.a.squash(2);}this.glide=Math.min(1,this.glide+dt*5);this.vy=damp(this.vy,-2.1,7,dt)+G*1.18*dt;this.peak=this.y;this.pounceT=0;}else this.glide=Math.max(0,this.ground?0:this.glide-dt*6);
      if(!down('jump')&&this.vy>3.2&&!this.ground&&this.pounceT<=0&&this.wallrun>=0)this.vy-=dt*24;
      if(!this.ground&&!this.swim)this.vy-=G*(this.vy<0?1.18:1)*(this.wallrun<0&&this.vy<1?2.6:1)*dt;this.vy=Math.max(this.vy,-42);
      this.move(dt,wx,wz,mag,act);
    }
    this.moved=Math.hypot(this.vx,this.vz);
    // Footsteps and noise
    if((this.ground&&this.moved>0.5)||this.climb){this.stepD+=this.moved*dt+(this.climb?Math.abs(this.vy)*dt:0);if(this.stepD>(this.sprint?1.25:0.62)){this.stepD=0;const sf=groundBox?1:surface(this.x,this.z);const loud=this.crouch?0.2:this.sprint?1.5:0.8;snd.step(this,sf,loud*(this.def.id==='tank'?1.8:1));if(this.sprint&&!W.interior)fx.dust(this.x,this.y,this.z,2,0.7,env.wet>0.4?0xbfd6e6:0xd8c8b0);this.noise=Math.max(this.noise,this.crouch?0.08:this.sprint?1:0.45)*(this.def.id==='tank'?1.4:1);stat('dist',this.sprint?1.25:0.62);if(this.sprint)skill('agility',0.012);if(this.crouch)skill('stealth',0.01);}}
    // Look towards the camera focus when idle
    s.lookY=damp(s.lookY,this.aim?0:mag<0.1?clamp(wrapA(cam.yaw-this.yaw),-1.1,1.1):clamp(s.turn*0.3,-0.6,0.6),5,dt);s.lookP=damp(s.lookP,mag<0.1||this.aim?clamp(-cam.pitch*0.8,-0.5,0.5):0,5,dt);
    s.speed=this.climb?this.vy||Math.hypot(this.vx,this.vz):this.moved;s.ground=this.ground;s.vy=this.vy;s.climb=this.climb?1:0;s.crouch=this.crouch||this.hide?1:0;s.atkT=this.atkT;s.swim=this.swim?1:0;s.pounce=this.pounceT>0?1:0;s.dance=this.danceT>0?1:0;s.sleep=this.napT>0?1:0;s.sit=this.sitting?1:0;s.seat=0;
    let sl=0;if(this.ground&&this.moved>0.3){const q=0.35,a=floorAt(this.x+Math.sin(this.yaw)*q,this.z+Math.cos(this.yaw)*q,this.y+0.1,0.02,0.3),b=floorAt(this.x-Math.sin(this.yaw)*q,this.z-Math.cos(this.yaw)*q,this.y+0.1,0.02,0.3);sl=clamp(Math.atan2(a-b,q*2),-0.6,0.6);}s.slope=damp(s.slope,sl,10,dt);
    this.a.update(dt,s);
    this.pose(dt);
    this.a.fade=this.def.abil==='vanish'&&this.abilT>0?0.35:1;
    if(this.def.abil==='wallrun'&&this.abilT>0&&this.climb)fx.trail(this.x,this.y+0.2,this.z,0xffc62e);if(zoom){fx.trail(this.x,this.y+0.35,this.z,0xff8a2a,0.2);if(R()<0.4)fx.dust(this.x,this.y,this.z,1);}
    if(this.koT>0&&R()<dt*5)fx.stars(this.x,this.y+0.6,this.z,1);
  }
  /** Ease the drawn body towards the simulated one, so grabbing a wall, vaulting and hopping out of a car never pop. */
  private pose(dt:number){const r=this.a.root,vel=tv.set(this.vx,this.vy,this.vz).multiplyScalar(dt);
    if(this.climb){te.set(-Math.PI/2,Math.atan2(-this.cnx,-this.cnz),0,'YXZ');tp.set(this.x+this.cnx*.02,this.y+.28,this.z+this.cnz*.02);}else{te.set(0,this.yaw,0,'YXZ');tp.set(this.x,this.y,this.z);}tq.setFromEuler(te);
    const key=this.climb?1+(this.cnx?this.cnx>0?1:2:this.cnz>0?3:4):this.vault?9:0;
    if(this.vreset){this.vreset=false;this.vo.set(0,0,0);this.vq.copy(tq);this.vt=1;this.vkey=key;}
    else{tj.copy(tp).sub(this.lt).sub(vel);const j=tj.length();if((key!==this.vkey||!this.vault&&j>.1)&&j<3)this.vo.sub(tj);if(key!==this.vkey){this.vt=0;this.vkey=key;}}
    this.lt.copy(tp);this.vt=Math.min(1,this.vt+dt/.38);this.vo.multiplyScalar(Math.exp(-(9+this.vt*9)*dt));
    if(this.vt>=1)this.vq.copy(tq);else this.vq.slerp(tq,1-Math.exp(-lerp(9,40,this.vt*this.vt)*dt));
    r.position.copy(tp).add(this.vo);r.quaternion.copy(this.vq);this.vp.copy(r.position);
    if(this.glide>0||this.bag?.visible){if(!this.bag)this.bag=mkBag();const b=this.bag;if(b.parent!==scene)scene.add(b);b.visible=this.glide>.02&&this.a.root.visible;const g=this.glide,s=.25+.75*g;b.position.set(r.position.x,r.position.y+.55+.15*g,r.position.z);b.rotation.set(clamp(Math.hypot(this.vx,this.vz)*.025,0,.3),this.yaw,Math.sin(W.time*2.3)*.07+clamp(-this.s.turn*.12,-.3,.3),'YXZ');b.scale.set(s,s*(1+Math.sin(W.time*9)*.025),s);}}
  meow(){const beg=this.crouch;snd.meow(this,this.def.voice,beg?'beg':'meow');this.s.talk=1;setTimeout(()=>this.s.talk=0,450);this.noise=1;bus.emit('meow',{x:this.x,z:this.z,beg});stat('meows');}
  move(dt:number,wx:number,wz:number,mag:number,act:boolean){
    const steps=Math.max(1,Math.ceil(Math.hypot(this.vx,this.vz)*dt/0.16));const pre=this.vy;let wall=false,nx=0,nz=0,bx:Box=null;opt.oneWay=true;
    for(let i=0;i<steps;i++){this.x+=this.vx*dt/steps;this.z+=this.vz*dt/steps;if(pushOut(this,this.y+0.02,this.y+this.H,this.R,this.ground?0.36:0.16)){wall=true;nx=hit.nx;nz=hit.nz;bx=hit.box;}}
    if(wall){const vn=this.vx*nx+this.vz*nz;const into=-vn;if(vn<0){this.vx-=nx*vn;this.vz-=nz*vn;}
      // Grab the wall: jump into it, or push against it in mid-air
      const push_=-(wx*nx+wz*nz);if(act&&bx&&this.climbCd<=0&&!(bx.f&F.NOCLIMB)&&mag>0.2&&push_>0.35&&this.koT<=0){const tall=bx.y1-this.y;
        if(!this.ground&&tall>0.25&&this.stam>4){if(tall<1.0&&this.vy<4.5){this.vy=Math.max(this.vy,5.6);this.vx=wx*2.6;this.vz=wz*2.6;this.climbCd=0.12;}else if(tall>=1.0&&(this.vy<6.5||into>1)){opt.oneWay=false;this.startClimb(bx,nx,nz);return;}}
        else if(this.ground&&tall<0.9&&tall>0.3&&this.sprint){this.vy=6;this.ground=false;}}}
    this.y+=this.vy*dt;
    if(this.vy>0){const c=ceilAt(this.x,this.z,this.y+0.2,0.12);if(this.y+this.H>c){this.y=c-this.H;this.vy=Math.min(this.vy,0);}}
    opt.oneWay=false;
    const wasG=this.ground;const f=floorAt(this.x,this.z,this.y-(this.vy<0?this.vy*dt:0),0.11,wasG?0.38:0.08);const box=groundBox;
    if(!wasG)this.peak=Math.max(this.peak,this.y);
    // Water
    const wt=isWater(this.x,this.z)&&f<WATER-0.35;if(wt&&this.y<WATER-0.22){if(!this.swim){this.swim=true;snd.splash(this);fx.splash(this.x,WATER,this.z,18,1.3);this.vy*=0.1;bus.emit('tip','swim');}this.ground=false;this.y=damp(this.y,WATER-0.3+Math.sin(W.time*3)*0.03,9,dt);this.vy=damp(this.vy,0,8,dt);this.peak=this.y;this.stam-=dt*24.5;if(this.stam<=0.5)this.hurt(dt*7,null,0,0,'water');if(R()<dt*8)fx.splash(this.x,WATER,this.z,1,0.6);return;}else if(this.swim&&!wt){this.swim=false;}
    if(this.y<=f+0.001&&this.vy<=0.01||(wasG&&this.y-f<0.34&&this.vy<=0)){
      if(!wasG&&this.vy<-1){const fall=this.peak-f;this.a.squash(-clamp(-this.vy*0.32,0.8,6));bus.emit('thump',-this.vy);if(-this.vy>5){snd.thud(this,clamp01(-this.vy/22));fx.dust(this.x,f,this.z,Math.min(14,-this.vy|0),1+clamp01(-this.vy/20));}
        if(box&&box.f&F.BOUNCE&&-this.vy>4){this.y=f;this.vy=Math.min(13.5,-this.vy*0.82+2.5);this.peak=f;snd.bounce(this);this.a.squash(3);stat('bounces');return;}
        if(this.wallrun<0)this.slam();
        if(fall>26&&!(this.def.id==='pharaoh'&&fall<38)){this.hurt((fall-26)*4.2,null,0,0,'fall');shake(0.6);}else if(fall>9){stat('bigfalls');skill('agility',0.8);bus.emit('landfeet',fall);}
        if(-this.vy>10)this.noise=1;}
      this.y=wasG?damp(this.y,f,30,dt):f;if(Math.abs(this.y-f)<0.01||this.y<f)this.y=f;this.vy=0;this.ground=true;this.peak=this.y;this.air=0;if(this.pounceT<0.3)this.pounceT=0;
    }else{if(wasG){this.peak=this.y;this.vy=Math.min(this.vy,0);}this.ground=false;this.air+=dt;}
    void pre;
    // Pounce connects
    if(this.pounceT>0&&!this.ground){const n=Combat.melee(this,this.x+Math.sin(this.yaw)*0.4,this.y+0.3,this.z+Math.cos(this.yaw)*0.4,0.95,26*(0.6+this.def.stats.melee*0.8),6,true);if(n){this.pounceT=0;this.vx*=-0.15;this.vz*=-0.15;this.vy=4.4;W.hitstop=0.08;shake(0.35);stat('pounces');}}
    if(this.moved>3){for(const p of propsNear(this.x,this.z,0.5,q=>!!TYPES[q.t]?.dyn&&TYPES[q.t].dyn.m<4&&Math.abs(q.y-this.y)<0.5))knock(p,this.vx*0.5,1.2,this.vz*0.5);}
    for(const e of dyn){const t=e.b.translation();if(Math.hypot(t.x-this.x,t.z-this.z)<0.5&&Math.abs(t.y-this.y-0.25)<0.5&&this.moved>1)push(e,this.vx*0.1,0.12,this.vz*0.1);}
  }
  startClimb(b:Box,nx:number,nz:number){if(Math.abs(nx)>Math.abs(nz)){nx=Math.sign(nx);nz=0;}else{nz=Math.sign(nz);nx=0;}this.climb=b;this.cnx=nx;this.cnz=nz;this.vx=this.vz=0;this.vy=0;this.ground=false;this.crouch=false;snd.scratch(this);stat('climbs');bus.emit('climb');}
  /** Blocked under an awning, balcony or cornice: look outwards for its edge and swing up on top of it. */
  private overhang():boolean{opt.oneWay=true;let ok=false;for(let o=0.35;o<3.4;o+=0.2){const px=this.x+this.cnx*o,pz=this.z+this.cnz*o;if(ceilAt(px,pz,this.y+0.3,0.1)<this.y+2.6)continue;for(const b of [0.4,0.22]){const tx=this.x+this.cnx*(o-b),tz=this.z+this.cnz*(o-b),f=floorAt(tx,tz,this.y+2.5,0.05);if(f>this.y+0.3&&f<this.y+2.5){this.vault={x0:this.x,y0:this.y,z0:this.z,mx:px+this.cnx*0.3,my:f+0.25,mz:pz+this.cnz*0.3,x1:tx,y1:f+0.02,z1:tz,t:0,d:0.3+o*0.09};ok=true;break;}}break;}opt.oneWay=false;if(ok){this.climb=null;this.blockT=0;this.climbCd=0.3;snd.scratch(this);}return ok;}
  private vaulting(dt:number){const v=this.vault;v.t=Math.min(1,v.t+dt/v.d);const t=v.t,a=(1-t)*(1-t),b=2*t*(1-t),c=t*t;this.x=v.x0*a+v.mx*b+v.x1*c;this.y=v.y0*a+v.my*b+v.y1*c;this.z=v.z0*a+v.mz*b+v.z1*c;this.vx=this.vz=0;this.vy=2;this.ground=false;this.peak=this.y;this.yaw=Math.atan2(-this.cnx,-this.cnz);if(t>=1){this.vault=null;this.ground=true;this.vy=0;this.vx=-this.cnx*1.5;this.vz=-this.cnz*1.5;this.a.squash(-1.5);}}
  climbing(dt:number,ax:number,ay:number,act:boolean){
    const d=this.def.stats,run=this.def.abil==='wallrun'&&this.abilT>0,b=this.climb,pipe=!!(b.f&F.PIPE);const up=act?ay:0,side=act?ax:0;const sp=(run?11:(1.9+d.agility*2.1+lvl('agility')*1.1)*(pipe?1.25:1)*(this.sprint?1.25:1));
    const hang=Math.abs(up)+Math.abs(side)<0.1;if(!run)this.stam=Math.min(this.maxStam,this.stam+dt*(hang?20:pipe?-1.5:-(15-d.agility*7-lvl('agility')*3)));if(this.stam<14)bus.emit('tip','hang');
    this.vy=up*sp;const tx=this.cnz,tz=-this.cnx;const sd=side*sp*0.75;let nxp=this.x+tx*sd*dt,nzp=this.z+tz*sd*dt;const ny=this.y+this.vy*dt;this.vx=tx*sd;this.vz=tz*sd;
    // Re-probe the wall in front, at chest and paw height
    const pr=(y:number)=>raycast(nxp+this.cnx*0.1,y,nzp+this.cnz*0.1,-this.cnx,0,-this.cnz,0.85,F.THIN,false);const t=pr(ny+0.4);const hb=ray.box;const t2=pr(ny+0.08),hb2=ray.box;
    if(t<Infinity){this.climb=hb;const w=t-0.1-0.13;this.x=nxp-this.cnx*w;this.z=nzp-this.cnz*w;this.y=ny;}
    else if(up>0.1||t2===Infinity){ // over the top (or round the corner)
      if(t2<Infinity||up>0.1){this.climb=null;this.climbCd=0.25;this.vy=5.4;this.vx=-this.cnx*3.4;this.vz=-this.cnz*3.4;this.yaw=Math.atan2(-this.cnx,-this.cnz);this.peak=this.y;this.a.squash(1.5);skill('agility',0.3);return;}
      this.climb=null;this.climbCd=0.3;this.vy=1;return;}
    else if(hb2){this.y=ny;}
    opt.oneWay=true;const c=ceilAt(this.x+this.cnx*0.1,this.z+this.cnz*0.1,this.y+0.3,0.1);opt.oneWay=false;if(this.vy>0&&this.y+0.65>c){this.y=c-0.65;this.blockT+=dt;if(this.blockT>0.1&&this.overhang())return;}else this.blockT=0;
    const f=floorAt(this.x+this.cnx*0.12,this.z+this.cnz*0.12,this.y+0.1,0.08,0.2);if(this.vy<=0&&this.y<=f+0.02){this.y=f;this.climb=null;this.ground=true;this.x+=this.cnx*0.1;this.z+=this.cnz*0.1;this.peak=f;return;}
    this.yaw=Math.atan2(-this.cnx,-this.cnz);
    if(this.buf>0&&act){this.buf=0;this.climb=null;this.climbCd=0.28;const away=ay<-0.1||Math.abs(ax)<0.1&&ay<0.3;if(away){this.vx=this.cnx*7.5;this.vz=this.cnz*7.5;this.vy=6.6;this.yaw=Math.atan2(this.cnx,this.cnz);}else{this.vy=8;this.vx=tx*side*5+this.cnx*1.5;this.vz=tz*side*5+this.cnz*1.5;this.stam-=8;this.climbCd=0.32;}this.a.squash(2);snd.step(this,1,2);this.peak=this.y;}
    if(act&&pressed('crouch')){this.climb=null;this.climbCd=0.5;this.vx=this.cnx*1.5;this.vz=this.cnz*1.5;consume('crouch');}
    if(act&&pressed('fire')){snd.scratch(this);fx.dust(this.x,this.y+0.5,this.z,3,0.6);bus.emit('scratchwall');}
  }
  drive(dt:number,act:boolean,ax:number,ay:number){
    const v=this.car,s=this.s;let hopping=false;if(this.hop){const h=this.hop,sx=v.d.seat[0],sy=v.d.seat[1]-.2,sz=v.d.seat[2];h.t=Math.min(1,h.t+dt/.4);const t=h.t*h.t*(3-2*h.t),a=(1-t)*(1-t),b=2*t*(1-t),c=t*t,my=Math.max(h.p.y,sy)+.95;this.a.root.position.set(h.p.x*a+(h.p.x*.55+sx*.45)*b+sx*c,h.p.y*a+my*b+sy*c,h.p.z*a+(h.p.z*.4+sz*.6)*b+sz*c);this.a.root.quaternion.copy(h.q).slerp(tq.identity(),t);hopping=h.t<.85;if(h.t>=1)this.hop=null;act=act&&h.t>.6;}v.thr=act?ay:0;const sk=0.7+this.def.stats.driving*0.35+lvl('driving')*0.15;v.steer=damp(v.steer,act?-ax*sk:0,Math.abs(ax)>0.05?6.5:10,dt);v.hb=act&&down('jump');v.top=0.94+this.def.stats.driving*0.1+lvl('driving')*0.06;this.carIn+=dt;
    if(act){if(pressed('horn')){if(v.lamps.length)v.siren=!v.siren;else{snd.horn(v,v.d.kind==='bike'?1.5:v.d.mass>2000?0.7:1);bus.emit('horn',v);}}if(pressed('abil'))this.ability();if(down('sprint')&&this.stam>2&&ay>0&&!v.boat){v.boost=0.1;this.stam-=dt*26;if(R()<0.6){fx.fire(v.x-v.fx*v.d.L/2,v.y+0.3,v.z-v.fz*v.d.L/2,0.45);}}else this.stam=Math.min(this.maxStam,this.stam+dt*13);
      if((pressed('fire')||down('fire')&&WEAPONS[S.d.wpn].auto)&&S.d.wpn!=='claws')Combat.playerFire(this);const dg=digit();if(dg&&WORDER[dg-1]&&S.d.weapons.includes(WORDER[dg-1]))Combat.select(WORDER[dg-1]);}
    if(v.speed>8)skill('driving',dt*0.05);if(v.slip>0.4){skill('driving',dt*0.2);stat('drift',dt*v.speed);}stat('driven',v.speed*dt);
    this.x=v.x;this.y=v.y+0.3;this.z=v.z;this.vx=v.vx;this.vz=v.vz;this.yaw=v.ry;this.ground=true;this.peak=this.y;this.moved=v.speed;s.speed=0;s.ground=true;s.climb=0;s.crouch=0;s.seat=hopping?0:1;s.sit=hopping?0:1;if(hopping)s.ground=false;s.turn=-v.steer*2;s.lookY=damp(s.lookY,v.steer*0.7,6,dt);s.vy=0;s.dance=0;s.swim=0;s.sleep=0;s.atkT=9;this.a.update(dt,s);this.hide=null;this.napT=0;
  }
}
