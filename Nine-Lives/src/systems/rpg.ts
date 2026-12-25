/** Levels, perks, stashes and gear, rooftop viewpoints with fast travel, and bounty targets. */
import * as THREE from 'three';
import { W, shake } from './ctx';
import { S, cash, perk, bonus, stat, GearItem, writeSave } from '../core/state';
import { bus, R, rng, dist2, clamp, damp } from '../core/util';
import { TREES, RARITY, SLOTS, STATS, PREFIX, BOUNTIES, Bounty } from '../data/rpg';
import { prompt } from './play';
import { roofs } from '../world/city';
import { X, Z, terrain, isWater, districtAt, DNAME } from '../world/terrain';
import { floorAt, pushOut, ceilAt } from '../world/collide';
import { Kit } from '../world/props';
import { propMat, U } from '../world/materials';
import { caster } from '../world/light';
import { scene } from '../world/env';
import { noReflect } from '../world/geo';
import { fx } from './fx';
import { snd } from './audio';
import { cam } from './cam';
import { Npc, makeGang } from '../entities/npc';
import { M } from './mission';
import { nav, Blip } from '../ui/map';
import { stream } from '../world/geo';

/* ---------- levels ---------- */
export const MAXL=25;
export const need=(l:number)=>140+90*(l-1);
export function xp(n:number,why=''){const d=S.d;if(d.level>=MAXL||S.mode==='menu')return;n=Math.round(n*(1+bonus('xp')/100));d.xp+=n;bus.emit('xp',{n,why});
  while(d.level<MAXL&&d.xp>=need(d.level)){d.xp-=need(d.level);d.level++;d.pts++;const p=W.p;p.hp=p.maxHp;p.stam=p.maxStam;snd.pass();if(!p.car){fx.ring(p.x,p.y+.12,p.z,1.1,0xffb45a,.4);fx.sparks(p.x,p.y+.5,p.z,18,0xffd98a);}bus.emit('level',d.level);}}
bus.on('ko',(e:any)=>{if(!e.by?.isPlayer)return;const n=e.n;if(n.bounty){return;}xp(n.team==='civ'?3:n.team==='cop'?16:n.boss?90:13,'Knockout');if(perk('rush')){const p=W.p;p.hp=Math.min(p.maxHp,p.hp+10);p.stam=Math.min(p.maxStam,p.stam+25);}});
bus.on('missiondone',(m:any)=>xp(m.side?160:320,m.n));bus.on('takedown',()=>xp(8,'Takedown'));bus.on('sardine',()=>xp(35,'Golden sardine'));bus.on('escaped',(s:number)=>xp(25*Math.max(1,s||1),'Escape'));bus.on('bird',()=>xp(5,'Bird'));
const SX:Record<string,number>={races:110,trials:100,deliveries:45,fares:45,fish:25,robberies:30,pockets:8,sets:60,rescues:60,bigfalls:2,biz:120,helis:120};bus.on('stat',(k:string)=>{if(SX[k])xp(SX[k]);});
export function buyPerk(id:string){for(const t of TREES){const i=t.p.findIndex(p=>p.id===id);if(i<0)continue;if(perk(id)||S.d.pts<1||i>0&&!perk(t.p[i-1].id))return false;S.d.pts--;S.d.perks.push(id);snd.power();bus.emit('perk',id);return true;}return false;}
export function resetPerks(){S.d.pts+=S.d.perks.length;S.d.perks=[];}

/* ---------- gear ---------- */
export const worth=(g:GearItem)=>Math.round(60*Math.pow(2.1,g.r));
export const describe=(g:GearItem)=>g.s.map(q=>`+${q[1]}${STATS[q[0]].u} ${STATS[q[0]].n}`).join(', ');
export function rollGear(min=0,rand=R):GearItem{let r=min;const lk=.34+S.d.level*.006;while(r<4&&rand()<lk)r++;const slot=rand.pick(Object.keys(SLOTS)),keys=Object.keys(STATS),s:[string,number][]=[];for(let i=0;i<1+(r>1?1:0)+(r>3?1:0);i++){const k=keys.splice(Math.floor(rand()*keys.length),1)[0];s.push([k,Math.max(1,Math.round(STATS[k].v*RARITY[r].m*rand.r(.8,1.2)*(i?.7:1)))]);}
  return{id:Date.now()%1e9*10+Math.floor(R()*10)+S.d.gear.length,slot,n:PREFIX[r]+' '+rand.pick(SLOTS[slot].base),r,s};}
export function giveGear(g:GearItem){const d=S.d;while(d.gear.some(q=>q.id===g.id))g.id++;d.gear.push(g);if(d.gear.length>40){const i=d.gear.filter(q=>d.eq[q.slot]!==q.id).sort((a,b)=>a.r-b.r)[0];if(i){d.gear.splice(d.gear.indexOf(i),1);cash(worth(i),'Sold '+i.n);}}const cur=d.gear.find(q=>q.id===d.eq[g.slot]);const auto=!cur||cur.r<g.r;if(auto)equip(g);bus.emit('gear',{g,auto});}
export function equip(g:GearItem){S.d.eq[g.slot]=g.id;const p=W.p;if(p){p.hp=Math.min(p.hp,p.maxHp);}}
export function sellGear(g:GearItem){const i=S.d.gear.indexOf(g);if(i<0||S.d.eq[g.slot]===g.id)return;S.d.gear.splice(i,1);cash(worth(g),'Sold '+g.n);snd.cash();}

/* ---------- stashes ---------- */
export interface Spot{ x:number;y:number;z:number;ry:number;roof:boolean }
export const chests:Spot[]=[];
const box=()=>new Kit().box(0x7a5230,0,.17,0,.62,.3,.4).box(0x5a3a20,0,.17,0,.64,.05,.42).box(0xe0b050,.2,.17,0,.05,.32,.43).box(0xe0b050,-.2,.17,0,.05,.32,.43);
const closed=box().box(0x8a5f38,0,.35,0,.64,.08,.42).glow(1.6).box(0xffd070,0,.3,.215,.1,.1,.03).build(),opened=box().box(0x8a5f38,0,.45,-.24,.64,.08,.42,0,-1.15).build();
const cm=new THREE.InstancedMesh(closed,propMat,48),om=new THREE.InstancedMesh(opened,propMat,48);for(const m of [cm,om]){m.frustumCulled=false;caster(m);m.count=0;}
const beamM=new THREE.ShaderMaterial({transparent:true,depthWrite:false,side:THREE.DoubleSide,blending:THREE.AdditiveBlending,uniforms:{uTime:U.uTime},vertexShader:'varying float h;void main(){h=uv.y;gl_Position=projectionMatrix*modelViewMatrix*instanceMatrix*vec4(position,1.);}',fragmentShader:'varying float h;uniform float uTime;void main(){gl_FragColor=vec4(vec3(1.,.72,.32)*(.55+.1*sin(uTime*2.))*pow(1.-h,2.),1.);}'});
const beams=new THREE.InstancedMesh(new THREE.CylinderGeometry(.16,.24,3.2,10,1,true).translate(0,1.6,0),beamM,48);beams.frustumCulled=false;beams.count=0;
const o3=new THREE.Object3D();let dirty=0;

/* ---------- viewpoints ---------- */
export interface View extends Spot{ n:string }
export const views:View[]=[];const flags:THREE.Group[]=[];
function mkFlag(v:View){const g=new THREE.Group(),k=new Kit().cyl(0x3a3f4a,0,.12,0,.32,.4,.24,12).cyl(0xc8ced6,0,1.7,0,.035,.05,3.2,8).ball(0xffcf6a,0,3.35,0,.1,1,10);const m=new THREE.Mesh(k.build(),propMat);caster(m);const fg=new THREE.PlaneGeometry(1.15,.62,14,5);fg.translate(.6,0,0);
  const fm=new THREE.ShaderMaterial({side:THREE.DoubleSide,uniforms:{uTime:U.uTime,on:{value:0},uDay:U.uDay},vertexShader:'varying vec2 vUv;varying float s;uniform float uTime;void main(){vUv=uv;vec3 p=position;float w=sin(p.x*5.-uTime*5.)*.09*p.x;p.z+=w;s=cos(p.x*5.-uTime*5.);gl_Position=projectionMatrix*modelViewMatrix*vec4(p,1.);}',fragmentShader:'varying vec2 vUv;varying float s;uniform float on,uDay;void main(){vec2 p=(vUv-.5)*vec2(1.85,1.);vec3 c=mix(vec3(.32,.34,.38),vec3(.9,.36,.2),on);float d=length((p-vec2(0.,-.09))*vec2(1.,1.2))-.17;for(int i=0;i<4;i++){float a=(float(i)-1.5)*.17;d=min(d,length(p-vec2(a,.17-.35*a*a*4.))-.072);}c=mix(c,vec3(1.,.93,.8),smoothstep(.012,-.012,d));gl_FragColor=vec4(c*(.35+.75*uDay)*(.85+.2*s),1.);}'});
  const f=new THREE.Mesh(fg,fm);f.position.y=2.95;g.add(m,f);g.position.set(v.x,v.y,v.z);g.updateMatrixWorld();scene.add(g);flags.push(g);}
const spotOn=(x:number,z:number,y:number,r=.45)=>{const f=floorAt(x,z,y+.6,.1);if(Math.abs(f-y)>.5)return null;const p={x,z};if(pushOut(p,f+.08,f+.9,r,.05))return null;if(ceilAt(x,z,f+.3,.2)<f+1.6)return null;return f;};
export function initRpg(){
  const g=rng(4242),far=(l:Spot[],x:number,z:number,d:number)=>l.every(q=>dist2(q.x,q.z,x,z)>d);
  const NM=['Neon Strip lookout','Downtown lookout','Litterbox lookout','Heights lookout','Docks lookout','Mangrove lookout'];
  // One climbable lookout per district, then two spares
  const cand=roofs.filter(r=>r.w>4.5&&r.l>4.5).map(r=>({...r,d:districtAt(r.x,r.z)}));
  for(let d=0;d<6;d++){const c=cand.filter(r=>r.d===d).map(r=>({r,s:Math.abs(r.y-(d===1?26:d===3||d===5?7:15))+g()*3}));c.sort((a,b)=>a.s-b.s);for(const q of c){const r=q.r;let ok=false;for(const [a,b] of [[0,0],[.25,.25],[-.25,.25],[.25,-.25],[-.25,-.25]]){const x=r.x+r.w*a,z=r.z+r.l*b,y=spotOn(x,z,r.y,.6);if(y!==null){views.push({x,y,z,ry:0,roof:true,n:NM[d]});ok=true;break;}}if(ok)break;}
    // The Heights have no flat roofs, so its lookout stands on the highest open ground
    if(!views.some(v=>v.n===NM[d])){let best:View=null;for(let x=-700;x<700;x+=9)for(let z=-700;z<700;z+=9){if(districtAt(x,z)!==d)continue;const h=terrain(x,z);if(best&&h<=best.y)continue;const y=spotOn(x,z,h,1);if(y!==null)best={x,y,z,ry:0,roof:false,n:NM[d]};}if(best)views.push(best);}}
  for(let t=0;t<60&&views.length<8;t++){const r=g.pick(cand);if(r.y<9||r.y>24||!far(views,r.x,r.z,230))continue;const y=spotOn(r.x,r.z,r.y,.6);if(y!==null)views.push({x:r.x,y,z:r.z,ry:0,roof:true,n:['Aquarium view','Canal view','Harbour view','Skyline view'][views.length%4]});}
  for(let t=0;t<900&&chests.length<40;t++){if(chests.length<28){const r=g.pick(cand);if(r.y>34)continue;const x=r.x+r.w*g.r(-.36,.36),z=r.z+r.l*g.r(-.36,.36);if(!far(chests,x,z,42)||!far(views,x,z,14))continue;const y=spotOn(x,z,r.y);if(y!==null)chests.push({x,y,z,ry:g()*6.28,roof:true});}
    else{const x=g.r(-700,640),z=g.r(-640,690);if(isWater(x,z)||!far(chests,x,z,55)||X.some(q=>Math.abs(q-x)<13)||Z.some(q=>Math.abs(q-z)<13))continue;const y0=terrain(x,z),y=spotOn(x,z,y0);if(y!==null)chests.push({x,y,z,ry:g()*6.28,roof:false});}}
  scene.add(cm,om,beams);noReflect.push(beams);views.forEach(mkFlag);}
function openChest(i:number){const c=chests[i],d=S.d;d.chests.push(i);dirty=0;const p=W.p;p.atkT=0;snd.thud(c,.8);setTimeout(()=>snd.pick(),140);fx.sparks(c.x,c.y+.4,c.z,20,0xffd070);fx.ring(c.x,c.y+.1,c.z,1.6,0xffd070,.4);cash(Math.round(R.r(80,220)*(1+d.level*.12)),'Stash');if(R()<.35){const w=d.weapons.filter(q=>q!=='claws'&&q!=='laser');if(w.length){const k=R.pick(w);d.ammo[k]=(d.ammo[k]||0)+(k==='bazooka'?2:k==='yarn'?3:20);}}giveGear(rollGear(d.chests.length%10===0?2:0));stat('chests');xp(40,'Stash '+d.chests.length+' of '+chests.length);if(d.chests.length===chests.length)giveGear(rollGear(4));}
function seeView(i:number){const v=views[i],d=S.d,p=W.p;d.views.push(i);p.hp=p.maxHp;p.stam=p.maxStam;snd.pass();const a0=cam.yaw;let t=0;W.cut=true;p.vx=p.vz=0;bus.emit('letterbox',true);const tick=()=>{t++;const a=a0+t*.0;void a;};tick();const c=Math.cos(a0),s=Math.sin(a0);cam.cut={p:[v.x-s*9,v.y+6,v.z-c*9],t:[v.x+s*40,v.y-2,v.z+c*40],p2:[v.x+c*13-s*4,v.y+9,v.z-s*13-c*4],t2:[v.x+s*60-c*50,v.y-8,v.z+c*60+s*50],d:4.6,e:0,fov:58};
  setTimeout(()=>{if(cam.cut)cam.cut=null;W.cut=false;cam.init=false;bus.emit('letterbox',false);xp(90,'Lookout');bus.emit('toast',{t:v.n,s:'Fast travel unlocked. Nearby stashes are on your map.'});writeSave();},4600);}
export const canTravel=()=>!W.mission&&!W.act&&!W.wanted.stars&&!W.cut&&W.p.koT<=0&&W.combat<.4;
export async function travel(i:number,fade:(v:number,ms?:number)=>Promise<any>){const v=views[i];if(!canTravel())return false;await fade(1,350);W.p.place(v.x+1,floorAt(v.x+1,v.z,v.y+.6,.1),v.z,Math.PI);cam.init=false;cam.yaw=Math.PI;cam.pitch=.15;stream(v.x,v.z,330,99);for(const n of [...W.npcs])if(n.team==='civ'&&!n.keep&&dist2(n.x,n.z,v.x,v.z)>150)n.remove();stat('travels');await fade(0,500);return true;}
/** Stashes show once spotted from a lookout, or when close. */
export const seesChest=(c:Spot)=>{for(const i of S.d.views){const v=views[i];if(v&&dist2(v.x,v.z,c.x,c.z)<230)return true;}const q=W.p.pos;return dist2(q.x,q.z,c.x,c.z)<(perk('nose')?150:48);};

/* ---------- bounties ---------- */
export const place=(b:Bounty)=>({x:X[b.x]+11,z:Z[b.z]+11});
let live:{b:Bounty,n:Npc,crew:Npc[]}|null=null;export const liveBounty=()=>live;
function spawnBounty(b:Bounty){const {x,z}=place(b),lv=1+S.d.level*.04;const opt=(q:any)=>({hp:Math.round(q.hp*lv),wpn:q.wpn,keep:true,role:'guard',scale:q.scale,name:q.name,yaw:R()*6});const n=makeGang(b.gang,x,z,opt({hp:b.hp,wpn:b.wpn,scale:b.s,name:b.n}));(n as any).bounty=b.id;n.set('guard');n.route=[{x,z},{x:x+5,z},{x:x+5,z:z+5},{x,z:z+5}];n.leash=46;n.range=17;const crew:Npc[]=[];for(let i=0;i<b.crew;i++){const a=i/b.crew*6.28,c=makeGang(b.gang,x+Math.cos(a)*3.4,z+Math.sin(a)*3.4,opt({hp:60,wpn:i===0&&S.d.level>5?'sling':''}));c.set('guard');c.route=[{x:c.x,z:c.z},{x:c.x+4,z:c.z+2}];c.leash=40;c.range=15;crew.push(c);}live={b,n,crew};}
bus.on('ko',(e:any)=>{if(!live||e.n!==live.n)return;const b=live.b,l=live;live=null;for(const c of l.crew){c.keep=false;}l.n.keep=false;if(!e.by?.isPlayer&&S.d.bnt.includes(b.id))return;S.d.bnt.push(b.id);cash(Math.round(b.pay*(perk('boss')?1.15:1)),'Bounty');giveGear(rollGear(b.hp>400?3:2));xp(200+b.hp*.4,'Bounty');W.hitstop=.25;shake(.6);bus.emit('bounty',b);stat('bounties');});
function bounties(){const q=W.p.pos;if(live){const p=place(live.b);if(live.n.state==='gone'||dist2(q.x,q.z,p.x,p.z)>135||W.mission||W.act){for(const n of [live.n,...live.crew])if(n.state!=='gone')n.remove();live=null;}else if(live.n.hostile&&!(live as any).said){(live as any).said=1;live.n.bark(live.b.say,true);}return;}
  if(W.mission||W.act||S.mode!=='play'||W.cut)return;for(const b of BOUNTIES){if(S.d.bnt.includes(b.id))continue;const p=place(b);if(dist2(q.x,q.z,p.x,p.z)<85){spawnBounty(b);break;}}}

/* ---------- frame ---------- */
prompt.extra.push(()=>{const p=W.p;if(p.car||W.mission?.stealth&&0)return null;for(let i=0;i<chests.length;i++){const c=chests[i];if(dist2(c.x,c.z,p.x,p.z)<1.5&&Math.abs(c.y-p.y)<1.2&&!S.d.chests.includes(i))return{t:'Open the stash',pri:7,act:()=>openChest(i)};}for(let i=0;i<views.length;i++){const v=views[i];if(!S.d.views.includes(i)&&dist2(v.x,v.z,p.x,p.z)<2.2&&Math.abs(v.y-p.y)<1.4&&!M.cur&&!W.act)return{t:'Take in the view',pri:7,act:()=>seeView(i)};}return null;});
nav.extra.push(()=>{const o:Blip[]=[],d=S.d;views.forEach((v,i)=>{const on=d.views.includes(i);o.push({x:v.x,z:v.z,c:on?'#ffb68a':'#8f96a3',i:'flag',n:on?v.n+' (click to travel)':'Undiscovered lookout',view:on?i:undefined} as any);});chests.forEach((c,i)=>{if(!d.chests.includes(i)&&seesChest(c))o.push({x:c.x,z:c.z,c:'#e8b660',i:'chest',n:'Stash'});});for(const b of BOUNTIES)if(!d.bnt.includes(b.id)){const p=place(b);o.push({x:p.x,z:p.z,c:'#ff6a5a',i:'skull',n:'Bounty: '+b.n});}return o;});
let bt=0,lastD:any=null;
export function updateRpg(dt:number){const q=W.p.pos;if(lastD!==S.d){lastD=S.d;dirty=0;}dirty-=dt;bt-=dt;
  if(dirty<=0){dirty=.8;let a=0,b=0;for(let i=0;i<chests.length;i++){const c=chests[i];if(dist2(c.x,c.z,q.x,q.z)>190)continue;o3.position.set(c.x,c.y,c.z);o3.rotation.set(0,c.ry,0);o3.updateMatrix();if(S.d.chests.includes(i))om.setMatrixAt(b++,o3.matrix);else{beams.setMatrixAt(a,o3.matrix);cm.setMatrixAt(a++,o3.matrix);}}cm.count=beams.count=a;om.count=b;cm.instanceMatrix.needsUpdate=om.instanceMatrix.needsUpdate=beams.instanceMatrix.needsUpdate=true;
    flags.forEach((f,i)=>{f.visible=dist2(f.position.x,f.position.z,q.x,q.z)<260;const u=((f.children[1] as THREE.Mesh).material as THREE.ShaderMaterial).uniforms.on;u.value=S.d.views.includes(i)?1:0;});}
  if(bt<=0){bt=.5;bounties();}void clamp;void damp;}
