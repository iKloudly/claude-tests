/** Data-driven mission engine: steps, cast, checkpoints, cutscenes, medals. Content lives in data/story.ts. */
import * as THREE from 'three';
import { W, shake } from './ctx';
import { perk, S, cash, stat, writeSave, lvl, OPT } from '../core/state';
import { bus, dist2, clamp, fmtTime, money, R, clamp01 } from '../core/util';
import { pressed, consume, label } from '../core/input';
import { Npc, makeGang } from '../entities/npc';
import { Vehicle, vehicles } from '../entities/vehicle';
import { Marker, fx } from './fx';
import { cam } from './cam';
import { letterbox, sub, objective, timer, big, toast, fade, hud, snap, choose, push, pop } from '../ui/ui';
import { nav } from '../ui/map';
import { parking } from '../world/city';
import { floorAt, raycast, F, pushOut, ceilAt } from '../world/collide';
import { terrain } from '../world/terrain';
import { clearWanted, setStars } from './police';
import { Combat } from './combat';
import { snd, music } from './audio';
import { env } from '../world/env';
import { unseat, seat, traffic, newAI } from './traffic';
import { Coat } from '../entities/animal';

export type Line=[string,string];
export interface Step{ t?:string; x?:number;z?:number;y?:number;r?:number; cp?:boolean; need?:string[]; time?:number; enter?:(c:Ctx)=>void; tick?:(c:Ctx,dt:number)=>boolean|void; exit?:(c:Ctx)=>void; say?:Line[]; info?:(c:Ctx)=>string; veh?:string|boolean; onfoot?:boolean; mark?:boolean }
export interface MDef{ id:string; n:string; act:number; who:string; x:number; z:number; y?:number; pay:number; brief:string; steps:(Step|((c:Ctx)=>Step|Step[]|null))[]; cast?:Record<string,(c:Ctx)=>any>; par:number; dmgPar?:number; side?:boolean; stealth?:boolean; req?:string; hour?:number; onDone?:(c:Ctx)=>void; goal2?:string; nocrime?:boolean; story?:boolean }
export class Ctx{ d:MDef;i=-1;steps:Step[]=[];t=0;st=0;npcs:Npc[]=[];vehs:Vehicle[]=[];cast:Record<string,any>={};v:Record<string,any>={};dmg=0;tl=0;cp={i:0,x:0,y:0,z:0,yaw:0,veh:'',hp:100,col:0,t:0,v:{} as any};mk:Marker=null;over=false;stealth=false;spotted=false;marks:Marker[]=[];
  get p(){return W.p;} npc(n:Npc){n.keep=true;this.npcs.push(n);return n;}
  gang(k:any,x:number,z:number,o:any={}){return this.npc(makeGang(k,x,z,o));}
  actor(sh:string,c:Partial<Coat>,x:number,z:number,o:any={}){const n=this.npc(new Npc(sh,{a:0,b:0,c:0,pat:0,eye:0,fur:0.01,...c} as Coat,x,z,{res:0.024,team:'ally',role:'story',hp:140,...o}));n.set('idle',1e9);return n;}
  car(t:string,x:number,z:number,ry:number,c?:number){for(const o of [...vehicles])if(!o.mission&&!o.own&&o!==W.p.car&&dist2(o.x,o.z,x,z)<7){(o.driver as any)?.remove?.();o.remove();}const w:any={x,z};if(!['speedboat','airboat'].includes(t)&&(pushOut(w,terrain(x,z)+0.4,terrain(x,z)+1.4,1.5,0)||ceilAt(x,z,terrain(x,z)+0.4)<terrain(x,z)+30)){const q=[...parking].sort((a,b)=>dist2(a.x,a.z,x,z)-dist2(b.x,b.z,x,z))[0];x=q.x;z=q.z;ry=q.ry;for(const o of [...vehicles])if(!o.mission&&!o.own&&o!==W.p.car&&dist2(o.x,o.z,x,z)<5){(o.driver as any)?.remove?.();o.remove();}}const v=new Vehicle(t,x,z,ry,c);v.parked=true;v.mission=true;this.vehs.push(v);return v;}
  driver(v:Vehicle,k:any,ai:any,o:any={}){const n=this.gang(k,v.x,v.z,o);seat(n,v);v.parked=false;v.ai=newAI(ai);return n;}
  mark(x:number,z:number,o:{y?:number,r?:number,c?:number}={}){const y=o.y??floorAt(x,z,terrain(x,z)+0.5);const m=new Marker(x,y+0.03,z,o.r||1.6,o.c||0xffc145);this.marks.push(m);return m;}
  clean(){for(const n of this.npcs)if(n.state!=='gone')n.remove();for(const v of this.vehs)if(vehicles.includes(v)&&W.p.car!==v){v.remove();}else v.mission=false;for(const m of this.marks)m.dispose();this.mk?.dispose();this.mk=null;this.npcs=[];this.vehs=[];this.marks=[];this.cast={};}
}
export const M={ cur:null as Ctx|null, defs:[] as MDef[], markers:new Map<string,Marker>(), failT:0 };
let scene_:{l:Line[],i:number,t:number,done:()=>void}|null=null;
/* ---------- cutscenes ---------- */
const actorPos=(who:string,c:Ctx|null)=>{if(who==='You')return{x:W.p.x,y:W.p.y,z:W.p.z,yaw:W.p.yaw,h:0.62*W.p.a.shape.s,n:W.p as any};const n=c?.cast[who.toLowerCase()]||c?.npcs.find(q=>q.name===who&&!q.dead)||W.npcs.find(q=>q.name===who&&!q.dead&&dist2(q.x,q.z,W.p.x,W.p.z)<30);return n&&n.a&&!n.car?{x:n.x,y:n.y,z:n.z,yaw:n.yaw,h:0.62*n.a.shape.s,n}:null;};
function shot(who:string,c:Ctx|null,k:number){const a=actorPos(who,c),p=W.p,me=who==='You';if(!a){const y=p.pos.y+1.0,an=p.yaw+2.5+k;cam.cut={p:[p.pos.x+Math.sin(an)*2.6,y,p.pos.z+Math.cos(an)*2.6],t:[p.pos.x,p.pos.y+0.6,p.pos.z],p2:[p.pos.x+Math.sin(an+0.25)*2.2,y,p.pos.z+Math.cos(an+0.25)*2.2],t2:[p.pos.x,p.pos.y+0.6,p.pos.z],d:6,e:0};return;}
  const yaw=a.yaw+(k%2?0.42:-0.42),hx=a.x,hy=a.y+a.h,hz=a.z;let d=me?1.55:1.7;const cx=Math.sin(yaw),cz=Math.cos(yaw);const r=raycast(hx+cx*0.4,hy+0.1,hz+cz*0.4,cx,0,cz,d,F.THIN,false);if(r<d)d=Math.max(0.7,r);cam.cut={p:[hx+cx*d,hy+0.12,hz+cz*d],t:[hx,hy+0.02,hz],p2:[hx+cx*d*0.88+cz*0.12,hy+0.1,hz+cz*d*0.88-cx*0.12],t2:[hx,hy+0.03,hz],d:5,e:0,fov:36};}
export function play(l:Line[],done:()=>void,c:Ctx|null=M.cur){if(W.p.car)W.p.car.vx*=0.2;W.cut=true;S.mode=S.mode==='menu'?'menu':'play';W.p.vx=W.p.vz=0;letterbox(true);scene_={l,i:-1,t:0,done};setTimeout(()=>{},0);// face partner
  const f=l.find(q=>q[0]!=='You'),a=f&&actorPos(f[0],c);if(a&&!W.p.car){W.p.yaw=Math.atan2(a.x-W.p.x,a.z-W.p.z);a.n.yaw=Math.atan2(W.p.x-a.x,W.p.z-a.z);}next(c);}
function next(c:Ctx|null){const s=scene_;if(!s)return;for(const n of W.npcs)n.s.talk=0;W.p.s.talk=0;s.i++;if(s.i>=s.l.length){end();return;}const [w,t]=s.l[s.i];s.t=1.3+t.length*0.052;sub(w==='You'?W.p.def.name:w,t,s.t+0.4);shot(w,c,s.i);const a=actorPos(w,c);if(a){a.n.s.talk=1;const n=a.n;setTimeout(()=>{n.s.talk=0;},Math.min(2600,t.length*46));snd.talk(a,w==='You'?W.p.def.voice*1.25:n.voice||1,Math.min(14,2+t.length/6|0));}else snd.talk(null,0.9,Math.min(12,t.length/6|0));}
function end(){const s=scene_;scene_=null;cam.cut=null;W.cut=false;letterbox(false);sub('','',0);cam.yaw=W.p.pos===W.p?W.p.yaw:W.p.car.ry;s?.done();}
export const inScene=()=>!!scene_;
/* ---------- flow ---------- */
export function startMission(d:MDef,at=0){if(M.cur)return;const c=new Ctx();c.d=d;M.cur=c;W.mission=c;c.stealth=!!d.stealth;clearWanted(false);for(const m of M.markers.values())m.dispose();M.markers.clear();if(d.hour!==undefined&&Math.abs(env.hour-d.hour)>2)env.hour=d.hour;
  for(const s of d.steps){if(typeof s!=='function')c.steps.push(s);else c.steps.push({enter:()=>{},tick:()=>true,...({lazy:s} as any)});}
  big(d.n,d.side?'Side job':'Act '+['','one','two','three'][d.act],'#ffc145',3.2);stat('mstart');c.cp.x=W.p.x;c.cp.y=W.p.y;c.cp.z=W.p.z;c.cp.yaw=W.p.yaw;advance(c,at);}
function advance(c:Ctx,to=c.i+1){const o=c.steps[c.i];o?.exit?.(c);c.mk?.dispose();c.mk=null;c.i=to;c.st=0;c.tl=0;timer('');nav.goal=null;hud.goalY=0;let s=c.steps[to];
  while(s&&(s as any).lazy){const r=(s as any).lazy(c);const a=r?Array.isArray(r)?r:[r]:[];c.steps.splice(to,1,...a);s=c.steps[to];}
  if(!s){pass(c);return;}
  if(s.cp){const p=W.p;Object.assign(c.cp,{i:to,x:p.pos.x,y:p.pos.y+0.2,z:p.pos.z,yaw:p.car?p.car.ry:p.yaw,veh:p.car?p.car.d.id:'',col:p.car?.color,t:c.t,v:{...c.v}});if(to>0)toast('Checkpoint','',1.4);}
  for(const n of s.need||[]){const e=c.cast[n];if(!e||e.state==='gone'||e.dead||(e.d&&!vehicles.includes(e)))c.cast[n]=c.d.cast[n](c);}
  if(s.say){play(s.say,()=>{if(M.cur===c&&c.steps[c.i]===s){s.enter?.(c);advance(c);}},c);return;}
  s.enter?.(c);if(s.time)c.tl=s.time*[1.25,1,0.88][OPT.diff];
  if(s.x!==undefined&&s.mark!==false){const y=s.y??floorAt(s.x,s.z,terrain(s.x,s.z)+0.5);c.mk=new Marker(s.x,y+0.03,s.z,s.r||2);nav.goal={x:s.x,z:s.z};hud.goalY=y;nav.t=0;}
}
export const setGoal=(x:number,z:number,y=0)=>{nav.goal={x,z};hud.goalY=y;};
export const jump=(c:Ctx,n=1)=>advance(c,c.i+n);
function pass(c:Ctx){const d=c.d,first=!S.d.done[d.id];const fast=c.t<=d.par,clean=d.stealth?!c.spotted:c.dmg<=(d.dmgPar??60);const med=1+(fast?1:0)+(clean?1:0);S.d.done[d.id]=Math.max(S.d.done[d.id]||0,med);const p=Math.round(d.pay*(first?1:0.3)*(1+(med-1)*0.15)*(perk('boss')?1.15:1));cash(p,d.n);stat('missions');if(!d.side)S.d.act=Math.max(S.d.act,d.act);d.onDone?.(c);
  big(d.side?'Job done':'Mission passed',`${money(p)} &nbsp; Time ${fmtTime(c.t)} (gold ${fmtTime(d.par)})${fast?' ✓':''} &nbsp; ${d.goal2||(d.stealth?'Unseen':'Under '+(d.dmgPar??60)+' damage')}${clean?' ✓':''}`,'#ffc145',6,['','🥉','🥈','🥇'][med]);snd.pass();finish(c);snap();writeSave();bus.emit('missiondone',d);}
function finish(c:Ctx){c.over=true;M.cur=null;W.mission=null;W.noCrime=false;objective('','');timer('');nav.goal=null;hud.goalY=0;traffic.on=true;c.mk?.dispose();for(const m of c.marks)m.dispose();c.marks=[];c.mk=null;
  for(const n of c.npcs)if(n.state!=='gone'){n.keep=false;if(n.car&&n.car.driver===n&&n.team!=='ally'){unseat(n);}if(n.team==='ally'||n.role==='story'){const q=n;setTimeout(()=>{if(q.state!=='gone')q.remove();},n.car?200:9000);}else if(!n.dead){n.set('flee');n.panic=8;n.team='civ';n.role='ped';}}for(const v of c.vehs)v.mission=false;music.mood='explore';}
export function fail(why:string){const c=M.cur;if(!c||c.over)return;c.over=true;if(scene_){scene_=null;cam.cut=null;W.cut=false;letterbox(false);}big('Mission failed',why,'#ff4f5a',3);snd.fail();M.failT=2.6;}
async function retry(c:Ctx){const e=push(`<div class="pan" style="width:min(460px,92vw)"><h2>${c.d.n}</h2><p>Try again from the last checkpoint?</p><button class="btn go y">Retry</button> <button class="btn n">Give up</button></div>`,'dimm',{esc:false});
  e.querySelector('.n').addEventListener('click',()=>{pop();c.clean();finish(c);if(W.p.koT>0)bus.emit('respawn');});e.querySelector('.y').addEventListener('click',async()=>{pop();await fade(1,250);const p=W.p,q=c.cp;c.clean();Combat.clear();clearWanted(false);p.revive(q.x,q.y,q.z);p.yaw=q.yaw;p.hp=p.maxHp;cam.init=false;cam.yaw=q.yaw;c.t=q.t;c.v={...q.v};c.over=false;c.i=q.i-1;c.stealth=!!c.d.stealth;if(q.veh){const v=c.car(q.veh,q.x,q.z,q.yaw,q.col);v.y=q.y;c.cast.ride=v;p.enter(v);}W.noCrime=false;advance(c,q.i);fade(0,400);});}
export function abort(){const c=M.cur;if(!c)return;if(scene_){scene_=null;cam.cut=null;W.cut=false;letterbox(false);}c.clean();finish(c);toast('Mission abandoned','Come back when you are ready.');}
export const unlocked=(d:MDef)=>(!d.req||!!S.d.done[d.req])&&(d.side||!S.d.done[d.id]);
export const nextStory=()=>M.defs.find(d=>!d.side&&!S.d.done[d.id]&&(!d.req||S.d.done[d.req]));
export function updateMission(dt:number){
  if(scene_){const s=scene_;s.t-=dt;if(pressed('use')&&s.i>=0){consume('use');scene_.i=scene_.l.length-1;next(M.cur);}else if(s.t<=0||pressed('jump')||pressed('fire')){consume('jump');consume('fire');next(M.cur);}return;}
  const c=M.cur;
  if(M.failT>0){M.failT-=dt;if(M.failT<=0&&c)retry(c);return;}
  if(!c){ // markers for available work
    for(const d of M.defs){const on=!d.story&&unlocked(d)&&!(d.side&&S.d.done[d.id])&&!W.act,m=M.markers.get(d.id);if(on&&!m&&dist2(d.x,d.z,W.p.pos.x,W.p.pos.z)<180)M.markers.set(d.id,new Marker(d.x,(d.y??floorAt(d.x,d.z,terrain(d.x,d.z)+0.5))+0.03,d.z,1.5,d.side?0x2ee6d6:0xffc145));else if(m&&(!on||dist2(d.x,d.z,W.p.pos.x,W.p.pos.z)>220)){m.dispose();M.markers.delete(d.id);}}return;}
  if(c.over)return;c.t+=dt;c.st+=dt;const s=c.steps[c.i];if(!s)return;const p=W.p,q=p.pos;
  if(c.tl>0){c.tl-=dt;timer(fmtTime(Math.max(0,c.tl)),'');if(c.tl<=0){fail('Out of time.');return;}}
  objective(c.d.n,s.t||'',s.info?.(c)||'');
  let done:any=s.tick?.(c,dt);if(c.over||M.cur!==c||c.steps[c.i]!==s)return;
  if(s.x!==undefined&&!s.tick){const d=dist2(q.x,q.z,s.x,s.z),okv=s.veh?(p.car&&(typeof s.veh!=='string'||c.cast[s.veh]===p.car)):s.onfoot?!p.car:true;const sy=s.y??-99;if(d<(s.r||2)+(p.car?1.5:0)&&okv&&(sy<-50||Math.abs(p.y-sy)<2.2)&&(!p.car||p.car.speed<9||(s.r||2)>6))done=true;else if(d<(s.r||2)+1&&s.onfoot&&p.car&&c.st%4<dt)toast('On foot',`Get out with ${label('veh')}.`,2);}
  if(done){snd.ui(1.4);advance(c);}
}
bus.on('hurt',(e:any)=>{if(M.cur)M.cur.dmg+=e.n;});
bus.on('wasted',()=>{if(M.cur&&!M.cur.over)fail('You were knocked out.');});
bus.on('spotted',(n:any)=>{const c=M.cur;if(!c)return;c.spotted=true;if(c.stealth){fail('You were spotted.');}});
bus.on('ko',(e:any)=>{const c=M.cur;if(c&&!c.over&&e.n.team==='ally'&&c.npcs.includes(e.n)&&e.n.hp<=0&&!c.v.allyok)fail(e.n.name+' was knocked out.');});
bus.on('explode',(e:any)=>{const c=M.cur;if(c&&!c.over&&e.src&&c.cast&&Object.entries(c.cast).some(([k,v])=>v===e.src&&!k.startsWith('x')))fail('The vehicle was destroyed.');});
bus.on('abort',()=>abort());
/* ---------- step factories ---------- */
export const say=(...l:Line[]):Step=>({say:l});
export const go=(t:string,x:number,z:number,o:Partial<Step>={}):Step=>({t,x,z,r:2.2,...o});
export const board=(t:string,k:string,o:Partial<Step>={}):Step=>({t,need:[k],enter:c=>{const v=c.cast[k];c.mk=c.mark(v.x,v.z,{r:v.d.L/2});setGoal(v.x,v.z,v.y);},tick:c=>{const v=c.cast[k];nav.goal={x:v.x,z:v.z};c.mk?.move(v.x,v.y,v.z);return W.p.car===v;},exit:c=>{const m=c.mk;m?.dispose();c.marks=c.marks.filter(q=>q!==m);c.mk=null;},...o});
export const beat=(t:string,sp:(c:Ctx)=>Npc[],o:Partial<Step>={}):Step=>({t,enter:c=>{c.v.foes=sp(c);for(const n of c.v.foes){n.target=W.p;n.alert=30;if(n.state!=='ride'&&n.state!=='guard')n.set('fight');}},info:c=>{const l=c.v.foes.filter((n:Npc)=>!n.dead&&n.state!=='gone').length;return l+' left';},tick:c=>{const l=c.v.foes.filter((n:Npc)=>!n.dead&&n.state!=='gone');if(l.length){l.sort((a:any,b:any)=>dist2(a.x,a.z,W.p.x,W.p.z)-dist2(b.x,b.z,W.p.x,W.p.z));setGoal(l[0].x,l[0].z,l[0].y);for(const n of l)if(n.state==='fight')n.alert=Math.max(n.alert,6);}music.mood='combat';return!l.length;},exit:()=>{music.mood='explore';},...o});
export const use=(t:string,lbl:string,x:number,z:number,o:Partial<Step>&{hold?:number,yy?:number,pulse?:(c:Ctx,k:number)=>void}={}):Step=>({t,enter:c=>{const y=o.yy??floorAt(x,z,terrain(x,z)+0.5);c.mk=c.mark(x,z,{y,r:0.9});setGoal(x,z,y);c.v.h=0;c.v.use={x,z,y,lbl};},tick:(c,dt)=>{const u=c.v.use,p=W.p;const near=!p.car&&dist2(p.x,p.z,u.x,u.z)<1.5&&Math.abs(p.y-u.y)<1.4;c.v.near=near;if(near&&pressed('use')){consume('use');if(!o.hold)return true;if(!c.v.h)c.v.h=0.001;}if(c.v.h>0&&o.hold){if(!near){c.v.h=0;timer('');return;}c.v.h+=dt;p.vx=p.vz=0;p.s.atk++;p.atkT=c.v.h%0.32;timer(Math.round(clamp01(c.v.h/o.hold)*100)+'%',lbl);o.pulse?.(c,c.v.h/o.hold);if(c.v.h>=o.hold){timer('');return true;}}},exit:c=>{c.v.use=null;c.v.near=false;c.mk?.dispose();c.marks=c.marks.filter(q=>q!==c.mk);c.mk=null;},...o});
export const lose=(t:string,n:number,o:Partial<Step>={}):Step=>({t,enter:()=>{W.noCrime=false;setStars(Math.max(n,W.wanted.stars));},tick:c=>{music.mood='chase';return c.st>2&&W.wanted.stars===0;},exit:()=>{music.mood='explore';},...o});
export const act=(f:(c:Ctx)=>void):Step=>({tick:c=>{f(c);return true;}});
export const pick=(t:string,pts:(c:Ctx)=>{x:number,z:number,y?:number}[],o:Partial<Step>={}):Step=>({t,enter:c=>{c.v.pts=pts(c).map(q=>{const y=q.y??floorAt(q.x,q.z,terrain(q.x,q.z)+0.5);return{...q,y,m:c.mark(q.x,q.z,{y,r:1})};});c.v.tot=c.v.pts.length;},info:c=>`${c.v.tot-c.v.pts.length} / ${c.v.tot}`,tick:c=>{const p=W.p;c.v.pts=c.v.pts.filter((q:any)=>{if(dist2(p.x,p.z,q.x,q.z)<1.6&&Math.abs(p.y-q.y)<1.9){q.m.dispose();c.marks=c.marks.filter(m=>m!==q.m);snd.pick();fx.sparks(q.x,q.y+0.5,q.z,12);return false;}return true;});const l=c.v.pts;if(l.length){l.sort((a:any,b:any)=>dist2(a.x,a.z,p.x,p.z)-dist2(b.x,b.z,p.x,p.z));setGoal(l[0].x,l[0].z,l[0].y);}return!l.length;},...o});
export { choose, shake, clamp, lvl, R };void THREE;
