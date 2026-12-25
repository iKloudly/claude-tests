import * as THREE from 'three';
import { caster } from '../world/light';
import { WEAPONS, WORDER } from '../data/weapons';
import { W, shake } from './ctx';
import { S, OPT, stat, skill, lvl } from '../core/state';
import { down } from '../core/input';
import { bus, clamp, clamp01, dist2, R, wrapA } from '../core/util';
import { raycast, ray, los, floorAt, F } from '../world/collide';
import { terrain, WATER, isWater } from '../world/terrain';
import { scene, camera, dynLights } from '../world/env';
import { fx } from './fx';
import { snd } from './audio';
import { vehicles } from '../entities/vehicle';
import { Kit, propsNear, TYPES } from '../world/props';
import { gearMat, propMat } from '../world/materials';
import { blast, knock, dyn, push } from './physics';
import type { Player } from '../entities/player';
import type { Npc } from '../entities/npc';

interface Proj{ t:string;x:number;y:number;z:number;vx:number;vy:number;vz:number;own:any;life:number;m:THREE.Mesh;fuse:number;rest:boolean }
const projs:Proj[]=[];const K=()=>new Kit();
const PG:Record<string,THREE.BufferGeometry>={
 sling:K().ball(0x8fd0ff,0,0,0,0.05,1,8).build(),dart:K().cyl(0xffffff,0,0,0,0.018,0.018,0.2,6,Math.PI/2).add(new THREE.ConeGeometry(0.05,0.09,6),0xff4f7a,0,0,-0.12,Math.PI/2).build(),hairball:K().blob(0x9a7a5a,0,0,0,0.09,3).build(),
 yarn:K().ball(0xff5c9e,0,0,0,0.14,1,12).add(new THREE.TorusGeometry(0.14,0.02,5,14),0xffa0c8,0,0,0,0.6).add(new THREE.TorusGeometry(0.14,0.02,5,14),0xd9407f,0,0,0,1.7,0.5).build(),
 bazooka:K().ball(0x6fa8c8,0,0,0,0.13,1.1,12,0.8,2.4).ball(0xe6eef2,0,-0.05,0.02,0.11,0.8,10,0.8,2.3).add(new THREE.ConeGeometry(0.16,0.2,4),0x5a90b0,0,0,-0.38,-Math.PI/2).ball(0x15151a,0.08,0.03,0.2,0.025,1,6).ball(0x15151a,-0.08,0.03,0.2,0.025,1,6).build()};
const MG:Record<string,THREE.BufferGeometry>={
 sling:K().cyl(0x8a5a34,0,0.05,0,0.02,0.025,0.14,8).cyl(0x8a5a34,0.05,0.17,0,0.016,0.018,0.14,8,0,-0.4).cyl(0x8a5a34,-0.05,0.17,0,0.016,0.018,0.14,8,0,0.4).box(0xd83a3a,0,0.22,-0.05,0.15,0.012,0.1).build(),
 dart:K().box(0x2a3040,0,0.04,0,0.09,0.05,0.12).cyl(0xe8eef2,0,0.11,0.05,0.026,0.03,0.3,10,Math.PI/2).cyl(0x6fe0ff,0,0.11,-0.02,0.034,0.034,0.1,10,Math.PI/2).build(),
 hairball:K().box(0x3a3f4a,0,0.05,0,0.12,0.07,0.16).cyl(0x5a6270,0,0.13,0.08,0.05,0.045,0.34,12,Math.PI/2).cyl(0xff8a3a,0,0.13,0.25,0.06,0.055,0.05,12,Math.PI/2).cyl(0xa8876a,0,0.2,-0.05,0.07,0.07,0.12,12).build(),
 yarn:K().box(0x6a4a34,0,0.03,0,0.18,0.05,0.18).ball(0xff5c9e,0,0.13,0,0.1,1,10).build(),laser:K().box(0x2a3040,0,0.04,0,0.07,0.05,0.1).cyl(0x15151a,0,0.09,0.04,0.018,0.018,0.2,8,Math.PI/2).glow(4).ball(0xff2030,0,0.09,0.145,0.014,1,6).build(),
 bazooka:K().box(0x3a3f4a,0,0.05,0,0.14,0.08,0.2).cyl(0x3f6a7a,0,0.17,0.02,0.09,0.09,0.62,14,Math.PI/2).cyl(0xffc45a,0,0.17,0.32,0.11,0.09,0.06,14,Math.PI/2).ball(0x6fa8c8,0,0.17,0.36,0.07,1,8).build()};
let mount:THREE.Mesh=null;
const dotM=new THREE.Mesh(new THREE.SphereGeometry(0.05,8,6),new THREE.MeshBasicMaterial({color:new THREE.Color(0xff1020).multiplyScalar(8)}));dotM.visible=false;
const beam=new THREE.Mesh(new THREE.CylinderGeometry(0.006,0.006,1,4),new THREE.MeshBasicMaterial({color:new THREE.Color(0xff1020).multiplyScalar(2),transparent:true,opacity:0.35,depthWrite:false}));beam.visible=false;
const dir=new THREE.Vector3(),tmp=new THREE.Vector3();
export const Combat={
  dot:null as {x:number,y:number,z:number}, aimPt:new THREE.Vector3(), aimNpc:null as any, spread:0, lastShot:0,
  init(){scene.add(dotM,beam);},
  mountWeapon(){if(mount){mount.removeFromParent();mount=null;}const g=MG[S.d.wpn];if(g&&W.p?.a){mount=new THREE.Mesh(g,gearMat);caster(mount);W.p.a.mount.add(mount);}},
  select(w:string){if(S.d.wpn===w||!S.d.weapons.includes(w))return;S.d.wpn=w;this.mountWeapon();snd.ui(0.8);bus.emit('weapon');},
  cycle(d:number){const o=WORDER.filter(w=>S.d.weapons.includes(w)),i=o.indexOf(S.d.wpn);this.select(o[(i+Math.sign(d)+o.length)%o.length]);},
  hostileTo(p:any,n:any){return n.hostile||n.team==='kennel'||n.team==='trash'||n.team==='boss'||n.mark;},
  softTarget(p:Player,r:number):any{let b=null,bs=1e9;for(const n of W.npcs){if(n.dead||n.team==='ally'||n.role==='keeper'||n.state==='ride')continue;const d=dist2(n.x,n.z,p.x,p.z);if(d>r||Math.abs(n.y-p.y)>1.8)continue;const a=Math.abs(wrapA(Math.atan2(n.x-p.x,n.z-p.z)-p.yaw));if(a>1.5&&d>1.4)continue;const s=d+a*2+(n.hostile?-4:0);if(s<bs){bs=s;b=n;}}return b;},
  /** Everything within reach of a claw swipe. */
  melee(own:any,x:number,y:number,z:number,r:number,dmg:number,kb:number,pounce=false){let c=0;const p=own as Player;
    for(const n of W.npcs){if(n.dead||n.state==='ride'||n.team==='ally')continue;if(dist2(n.x,n.z,x,z)>r+0.25||Math.abs(n.y+0.35-y)>0.95)continue;const l=Math.hypot(n.x-p.x,n.z-p.z)||1,dx=(n.x-p.x)/l,dz=(n.z-p.z)/l;
      const behind=Math.abs(wrapA(Math.atan2(dx,dz)-n.yaw))<1.1,un=!n.hostile&&n.aware<0.9;let q=dmg;if(un&&behind&&(p.crouch||pounce)&&!n.boss){q=999;stat('takedowns');skill('stealth',3);bus.emit('takedown',n);bus.emit('toast',{t:'Silent takedown',s:'',i:'paw',q:1});}
      n.hurt(q,own,dx,dz,{fling:kb,quiet:q>900});c++;snd.hit(n);fx.sparks(n.x,n.y+0.5,n.z,3,0xffffff);if(n.team==='civ'||n.team==='cop')bus.emit('crime',{t:n.role==='cop'?'assault an officer':'assault',s:n.role==='cop'?34:n.dead?26:14,x:n.x,z:n.z,v:n,quiet:q>900});}
    for(const v of vehicles){if(v===p.car||dist2(v.x,v.z,x,z)>v.d.L/2+0.4)continue;const lx=(x-v.x)*v.fz-(z-v.z)*v.fx,lz=(x-v.x)*v.fx+(z-v.z)*v.fz;if(Math.abs(lx)<v.d.W/2+0.4&&Math.abs(lz)<v.d.L/2+0.4){v.damage(5,own);v.dent(x,z,0.12);snd.crash(v,0.22);c++;if(v.driver&&v.driver!==own)bus.emit('crime',{t:'vandalism',s:6,x,z});break;}}
    return c;},
  aimRay(){camera.getWorldDirection(dir);const c=camera.position;let max=140;const q=W.p.pos;const back=Math.max(0,(q.x-c.x)*dir.x+(q.y-c.y)*dir.y+(q.z-c.z)*dir.z);const t=raycast(c.x+dir.x*back,c.y+dir.y*back,c.z+dir.z*back,dir.x,dir.y,dir.z,max,F.THIN)+back;let d=Math.min(t,max);this.aimNpc=null;
    let best=OPT.assist?0.055:0.018;for(const n of W.npcs){if(n.dead||n.team==='ally'||n.state==='ride')continue;tmp.set(n.x-c.x,n.y+0.45*n.a.shape.s-c.y,n.z-c.z);const l=tmp.length();if(l>d+1.5||l<back-1)continue;const a=tmp.angleTo(dir);if(a<best+0.35/l*0.6){best=a;this.aimNpc=n;}}
    this.aimPt.copy(c).addScaledVector(dir,d);if(this.aimNpc){const n=this.aimNpc;this.aimPt.set(n.x,n.y+0.42*n.a.shape.s,n.z);}return d;},
  playerFire(p:Player){const w=WEAPONS[S.d.wpn];if(p.fireCd>0)return;if(w.id==='laser')return;const am=S.d.ammo[w.id]||0;if(am<=0){p.fireCd=0.4;snd.no();bus.emit('toast',{t:'Out of ammo',s:w.name,q:1});return;}
    p.fireCd=w.rate;S.d.ammo[w.id]=am-1;this.aimRay();const q=this.aimPt;if(!p.car)p.yaw=Math.atan2(q.x-p.x,q.z-p.z);const lead=this.aimNpc?dist2(p.x,p.z,q.x,q.z)/w.speed:0;const tx=q.x+(this.aimNpc?this.aimNpc.vx*lead:0),tz=q.z+(this.aimNpc?this.aimNpc.vz*lead:0);
    this.fire(p,w.id,tx,q.y+w.grav*Math.pow(dist2(p.x,p.z,tx,tz)/w.speed,2)*0.5,tz,w.spread*(p.aim?0.5:1.4)*(1-lvl('combat')*0.5));shake(w.id==='bazooka'?0.5:0.08);this.lastShot=W.time;p.a.squash(-0.8);p.noise=1.4;stat('shots');bus.emit('gunshot',{x:p.x,z:p.z});},
  fire(own:any,id:string,tx:number,ty:number,tz:number,spread:number){const w=WEAPONS[id],q=own.pos||own;const y=(own.car?q.y+1.3:own.y+0.72);let dx=tx-q.x,dy=ty-y,dz=tz-q.z;const l=Math.hypot(dx,dy,dz)||1;dx=dx/l+R.r(-1,1)*spread;dy=dy/l+R.r(-1,1)*spread;dz=dz/l+R.r(-1,1)*spread;const o=own.car?1.6:0.45;const x=q.x+dx*o,z=q.z+dz*o,yy=y+dy*o;const sp=id==='yarn'?Math.min(w.speed,6+l*0.7):w.speed;
    const m=new THREE.Mesh(PG[id],propMat);m.position.set(x,yy,z);m.lookAt(x+dx,yy+dy,z+dz);scene.add(m);projs.push({t:id,x,y:yy,z,vx:dx*sp+(own.car?q.vx:0),vy:dy*sp+(id==='yarn'?3.5:0),vz:dz*sp+(own.car?q.vz:0),own,life:id==='yarn'?2.2:3,m,fuse:0,rest:false});snd.shot({x,y:yy,z},id);if(id!=='yarn')fx.muzzle(x,yy,z,w.color);},
  update(dt:number){
    const p=W.p;
    // Laser pointer: a dot nobody can ignore
    const lz=S.d.wpn==='laser'&&!p.car&&p.koT<=0&&S.mode==='play'&&!W.cut&&(down('fire')||p.aim&&down('aim'));if(lz){this.aimRay();const q=this.aimPt;this.dot={x:q.x,y:q.y,z:q.z};dotM.visible=beam.visible=true;dotM.position.copy(q);tmp.set(p.x,p.y+0.75,p.z);beam.position.copy(tmp).lerp(q,0.5);const l=tmp.distanceTo(q);beam.scale.set(1,l,1);beam.quaternion.setFromUnitVectors(new THREE.Vector3(0,1,0),q.clone().sub(tmp).normalize());stat('laser',dt);}else{this.dot=null;dotM.visible=beam.visible=false;}
    for(let i=projs.length-1;i>=0;i--){const q=projs[i],w=WEAPONS[q.t];q.life-=dt;let done=q.life<=0;
      if(!q.rest){const n=Math.max(1,Math.ceil(Math.hypot(q.vx,q.vy,q.vz)*dt/0.6)),h=dt/n;for(let k=0;k<n&&!done;k++){q.vy-=w.grav*h;const l=Math.hypot(q.vx,q.vy,q.vz)||1,d=l*h;
          // Bodies first
          if(q.t!=='yarn'){for(const c of W.npcs){if(c.dead||c===q.own||c.state==='ride'||(!q.own.isPlayer&&c.team===q.own.team)||(q.own.isPlayer&&c.team==='ally')||(q.own.team==='ally'&&(c.team==='civ')))continue;const s=c.a.shape.s;if(Math.hypot(c.x-q.x,c.z-q.z)<0.42*s+0.08&&q.y>c.y&&q.y<c.y+0.95*s){this.impact(q,c);done=true;break;}}
            if(done)break;if(q.own!==p&&p.koT<=0&&q.own.team!=='ally'){const pp=p.pos;const r=p.car?1.1:0.4;if(Math.hypot(pp.x-q.x,pp.z-q.z)<r&&q.y>p.y-0.1&&q.y<p.y+(p.car?1.4:0.85)){if(w.blast)this.explode(q);else{p.hurt(w.dmg*0.55,q.own,q.vx/l,q.vz/l);if(p.car)p.car.damage(w.dmg*0.35,q.own);}done=true;break;}}
            for(const v of vehicles){if(v===q.own.car||(q.own.car&&v===q.own.car))continue;if(q.y>v.y+v.d.H||q.y<v.y)continue;const ax=q.x-v.x,az=q.z-v.z;if(Math.abs(ax*v.fz-az*v.fx)<v.d.W/2&&Math.abs(ax*v.fx+az*v.fz)<v.d.L/2){if(w.blast)this.explode(q);else{v.damage(w.dmg*0.5,q.own);v.dent(q.x,q.z,0.1);fx.sparks(q.x,q.y,q.z,4);snd.hit(q,0.5);if(q.own.isPlayer&&v.driver)bus.emit('crime',{t:'shooting up traffic',s:12,x:v.x,z:v.z});}done=true;break;}}if(done)break;}
          const t=raycast(q.x,q.y,q.z,q.vx/l,q.vy/l,q.vz/l,d,q.t==='yarn'?0:F.THIN&0);
          if(t<Infinity){q.x+=q.vx/l*Math.max(0,t-0.03);q.y+=q.vy/l*Math.max(0,t-0.03);q.z+=q.vz/l*Math.max(0,t-0.03);if(q.t==='yarn'){const nx=ray.nx,ny=ray.ny||(!ray.box?1:0),nz=ray.nz,vn=q.vx*nx+q.vy*ny+q.vz*nz;q.vx=(q.vx-1.45*vn*nx)*0.7;q.vy=(q.vy-1.45*vn*ny)*0.7;q.vz=(q.vz-1.45*vn*nz)*0.7;if(Math.hypot(q.vx,q.vy,q.vz)<1.2)q.rest=true;snd.thud(q,0.25);}else{this.impact(q,null);done=true;}break;}
          q.x+=q.vx*h;q.y+=q.vy*h;q.z+=q.vz*h;if(q.y<WATER&&isWater(q.x,q.z)){fx.splash(q.x,WATER,q.z,8);done=true;if(w.blast&&q.t!=='yarn')this.explode(q);}
          if(!done&&q.t!=='yarn')for(const d2 of dyn){const b=d2.b.translation();if(Math.hypot(b.x-q.x,b.y-q.y,b.z-q.z)<0.4){push(d2,q.vx*0.12,1.5,q.vz*0.12);if(!w.blast){done=true;fx.sparks(q.x,q.y,q.z,3);}break;}}}
        const sh=propsNear(q.x,q.z,0.45,c=>!!TYPES[c.t]?.dyn&&q.y>c.y-0.1&&q.y<c.y+TYPES[c.t].dyn.h[1]*2*c.s+0.1);if(sh.length&&q.t!=='yarn'){for(const c of sh)knock(c,q.vx*0.1,2.5,q.vz*0.1);this.impact(q,null);done=true;}
        if(q.t==='bazooka'){fx.smoke(q.x,q.y,q.z,0xdddddd,0.4,0.4);fx.trail(q.x,q.y,q.z,0xffb060,0.2);}else if(q.t!=='yarn')fx.trail(q.x,q.y,q.z,w.color,0.05,0.4);else fx.trail(q.x,q.y,q.z,0xff5c9e,0.06,0.5);}
      if(q.t==='yarn'&&done&&q.life<=0)this.explode(q);
      q.m.position.set(q.x,q.y,q.z);if(q.t==='yarn'&&!q.rest){q.m.rotation.x+=dt*9;}else if(q.t!=='yarn')q.m.lookAt(q.x+q.vx,q.y+q.vy,q.z+q.vz);
      if(done){q.m.removeFromParent();projs.splice(i,1);}}
  },
  impact(q:Proj,n:Npc|null){const w=WEAPONS[q.t],l=Math.hypot(q.vx,q.vz)||1;if(w.blast){this.explode(q);return;}if(n){const pl=q.own.isPlayer;n.hurt(w.dmg*(pl?1+lvl('combat')*0.6:1),q.own,q.vx/l*0.5,q.vz/l*0.5,{stun:w.stun,fling:5});if(pl){W.hitstop=Math.max(W.hitstop,0.02);bus.emit('hitmark',n.dead);if(n.team==='civ'||n.team==='cop')bus.emit('crime',{t:'shooting',s:n.role==='cop'?34:26,x:n.x,z:n.z,v:n});}snd.hit(n,0.8);}else{fx.sparks(q.x,q.y,q.z,4,w.color);fx.dust(q.x,q.y,q.z,3,0.5);}},
  explode(q:{x:number,y:number,z:number,own:any,t:string}){bus.emit('explode',{x:q.x,y:q.y,z:q.z,r:WEAPONS[q.t].blast,by:q.own,dmg:WEAPONS[q.t].dmg});},
  clear(){for(const q of projs)q.m.removeFromParent();projs.length=0;},
};
bus.on('explode',(e:any)=>{const {x,y,z,r}=e,D=e.dmg||130,p=W.p;snd.boom(e);const pd=Math.hypot(p.pos.x-x,p.pos.z-z);shake(clamp01(1.4-pd/38));blast(x,y,z,r+2,9);
  for(const n of [...W.npcs]){if(n.dead||n.state==='ride')continue;const d=Math.hypot(n.x-x,n.y-y,n.z-z);if(d<r+0.5){const k=1-d/(r+0.5),l=Math.max(0.3,dist2(n.x,n.z,x,z));n.hurt(D*(0.35+k),e.by,(n.x-x)/l,(n.z-z)/l,{fling:7+k*6});if(e.by?.isPlayer&&(n.team==='civ'||n.team==='cop'))bus.emit('crime',{t:'explosives',s:40,x:n.x,z:n.z,v:n});}else if(d<30&&n.team==='civ'&&n.role==='ped'){n.panic=9;n.set('flee');}}
  for(const v of [...vehicles]){if(v===e.src)continue;const d=dist2(v.x,v.z,x,z);if(d<r+1&&Math.abs(v.y-y)<4){const k=1-d/(r+1),l=d||1;v.parked=false;v.vx+=(v.x-x)/l*k*13*1200/v.d.mass;v.vz+=(v.z-z)/l*k*13*1200/v.d.mass;v.vy=3+k*6;v.y+=0.3;v.air=0.01;v.yr+=R.r(-3,3);v.damage(D*(0.4+k),e.by);v.dent(x,z,0.8);}}
  for(const q of propsNear(x,z,r,c=>!!TYPES[c.t]?.dyn&&Math.abs(c.y-y)<r))knock(q,(q.x-x)*1.6,R.r(3,7),(q.z-z)*1.6);
  const d=Math.hypot(p.pos.x-x,p.y-y,p.pos.z-z);if(d<r&&!(e.by===p&&e.t==='pound')){const k=1-d/r,l=pd||1;p.hurt(D*(0.2+k*0.55)*(e.by===p?0.5:0.8),e.by,(p.x-x)/l*2,(p.z-z)/l*2,'blast');if(!p.car){p.vy=6*k+2;p.ground=false;}}
  if(e.by?.isPlayer)bus.emit('crime',{t:'explosives',s:30,x,z});});
bus.on('shock',(e:any)=>{blast(e.x,e.y,e.z,e.r,e.f);for(const n of [...W.npcs]){if(n.dead||n.state==='ride'||n.team==='ally')continue;const d=dist2(n.x,n.z,e.x,e.z);if(d<e.r&&Math.abs(n.y-e.y)<2.5){const l=d||1,k=1-d/e.r;n.hurt(e.dmg*(0.5+k),W.p,(n.x-e.x)/l,(n.z-e.z)/l,{fling:9,stun:1.6});if(n.team==='civ'||n.team==='cop')bus.emit('crime',{t:'assault',s:18,x:n.x,z:n.z,v:n});}}
  for(const v of vehicles){const d=dist2(v.x,v.z,e.x,e.z);if(d<e.r&&!v.boat){const l=d||1,k=1-d/e.r;v.parked=false;v.vx+=(v.x-e.x)/l*k*10;v.vz+=(v.z-e.z)/l*k*10;v.vy=2+k*5;v.y+=0.3;v.air=0.01;v.damage(14*k,W.p);}}
  for(const q of propsNear(e.x,e.z,e.r,c=>!!TYPES[c.t]?.dyn&&Math.abs(c.y-e.y)<2))knock(q,(q.x-e.x)*1.5,R.r(3,6),(q.z-e.z)*1.5);});
