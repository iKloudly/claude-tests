/** Shared run-time state, settings and versioned saves with corruption recovery. */
import { bus, clamp } from './util';
import { Coat } from '../entities/animal';
export const SAVE_V=4;
export interface GearItem{ id:number; slot:string; n:string; r:number; s:[string,number][] }
/** Saves go to plain files on desktop (cloud-sync friendly) and to browser storage on the web. */
const desk=(globalThis as any).desktop,files:Record<string,string>=desk?desk.all():{};
export const store={get:(k:string):string|null=>desk?files[k]??null:localStorage.getItem(k),set:(k:string,v:string)=>{if(desk){files[k]=v;desk.write(k,v);}else localStorage.setItem(k,v);},del:(k:string)=>{if(desk){delete files[k];desk.remove(k);}else localStorage.removeItem(k);}};
export interface Save{ v:number; cat:string; coat:Partial<Coat>; hat:string; glasses:string; outfit:number; money:number; lives:number; hp:number; done:Record<string,number>; act:number; ending:string; weapons:string[]; ammo:Record<string,number>; wpn:string; hats:string[]; gls:string[]; outs:number[]; cars:string[]; biz:string[]; props:string[]; sard:number[]; skill:Record<string,number>; stats:Record<string,number>; rec:Record<string,number>; rep:Record<string,number>; ach:string[]; x:number; y:number; z:number; hour:number; day:number; time:number; hint:Record<string,number>; when:number; choice:Record<string,string>; feed:string[]; xp:number; level:number; pts:number; perks:string[]; gear:GearItem[]; eq:Record<string,number>; chests:number[]; views:number[]; bnt:string[] }
export const fresh=(cat:string):Save=>({v:SAVE_V,cat,coat:{},hat:'none',glasses:'none',outfit:0,money:60,lives:9,hp:999,done:{},act:1,ending:'',weapons:['claws'],ammo:{},wpn:'claws',hats:['none'],gls:['none'],outs:[0],cars:[],biz:[],props:['safehouse'],sard:[],skill:{agility:0,stealth:0,driving:0,combat:0,charm:0},stats:{},rec:{},rep:{kings:0,kennel:0,trash:0},ach:[],x:37,y:0.2,z:212,hour:8.5,day:1,time:0,hint:{},when:Date.now(),choice:{},feed:[],xp:0,level:1,pts:0,perks:[],gear:[],eq:{},chests:[],views:[],bnt:[]});
export const S:{d:Save,slot:number,mode:'menu'|'play'|'pause'|'cut'|'ui'}={d:fresh('biscuit'),slot:0,mode:'menu'};
const K=(s:number)=>'ninelives.slot'+s;
const sum=(t:string)=>{let h=5381;for(let i=0;i<t.length;i++)h=((h*33)^t.charCodeAt(i))>>>0;return h.toString(36);};
export function writeSave(slot=S.slot){S.d.when=Date.now();const t=JSON.stringify(S.d),old=store.get(K(slot));try{if(old&&parse(old))store.set(K(slot)+'.bak',old);store.set(K(slot),sum(t)+'|'+t);bus.emit('saved');}catch(e){bus.emit('toast',{t:'Save failed',s:'Browser storage is full or blocked.'});}}
function migrate(d:any):Save{const f=fresh(d.cat||'biscuit') as any;for(const k in f)if(d[k]===undefined||d[k]===null)d[k]=f[k];for(const k in f.skill)d.skill[k]??=0;d.v=SAVE_V;return d;}
function parse(t:string):Save|null{try{const i=t.indexOf('|');if(i<0||sum(t.slice(i+1))!==t.slice(0,i))return null;const d=JSON.parse(t.slice(i+1));return d&&d.cat&&typeof d.money==='number'?migrate(d):null;}catch{return null;}}
/** Returns the slot's save, silently falling back to the last good backup. */
export function readSave(slot:number):Save&{recovered?:boolean}|null{const t=store.get(K(slot));if(!t)return null;const d=parse(t);if(d)return d;const b=store.get(K(slot)+'.bak'),q=b&&parse(b);return q?Object.assign(q,{recovered:true}):null;}
export const deleteSave=(s:number)=>{store.del(K(s));store.del(K(s)+'.bak');};
export const stat=(k:string,n=1)=>{S.d.stats[k]=(S.d.stats[k]||0)+n;bus.emit('stat',k);};
/** Skills run 0-100 and level by use. */
export function skill(k:string,n:number){const o=S.d.skill[k]||0;S.d.skill[k]=clamp(o+n*(1-o/130),0,100);if(Math.floor(o/20)<Math.floor(S.d.skill[k]/20))bus.emit('toast',{t:k[0].toUpperCase()+k.slice(1)+' improved',s:'Skill level '+Math.floor(S.d.skill[k]/20)+' of 5',i:'up'});}
/** Perks are owned or not; gear bonuses add up over whatever is worn. */
export const perk=(id:string)=>S.d.perks.includes(id);
export const bonus=(k:string)=>{let n=0;const d=S.d;for(const g of d.gear)if(d.eq[g.slot]===g.id)for(const q of g.s)if(q[0]===k)n+=q[1];return n;};
export const lvl=(k:string)=>(S.d.skill[k]||0)/100;
export function cash(n:number,why=''){if(!n)return;S.d.money=Math.max(0,Math.round(S.d.money+n));if(n>0)stat('earned',Math.round(n));bus.emit('cash',{n,why});}
const OPT_V=2,PKEYS=['preset','scale','shadows','draw','mirror','bloom','ao','grass','res','adapt','goal'];
/** Graphics options from an older renderer are dropped so the game can pick fresh ones; everything else is kept. */
const storedOpt=()=>{let o:any={};try{o=JSON.parse(store.get('ninelives.opt')||'{}');}catch{}if(o.ver!==OPT_V){for(const k of PKEYS)delete o[k];delete o.found;o.ver=OPT_V;}return o;};
export const OPT:Record<string,any>=Object.assign({preset:'high',scale:1,shadows:2,draw:1,mirror:true,bloom:true,ao:true,grass:2,res:1,adapt:true,goal:60,fps:0,fov:62,shake:1,master:0.8,sfx:0.9,music:0.55,voice:0.9,radio:0.7,sens:1,invert:false,subs:true,subBig:false,color:0,holdSprint:true,holdCrouch:false,holdAim:true,diff:1,assist:true,showFps:false,keys:{},found:false,autoq:true,ver:OPT_V},storedOpt());
export const saveOpt=()=>store.set('ninelives.opt',JSON.stringify(OPT));
export const PRESET:Record<string,any>={low:{scale:0.67,shadows:0,draw:0.6,mirror:false,bloom:true,ao:false,grass:0},medium:{scale:0.8,shadows:1,draw:0.8,mirror:true,bloom:true,ao:true,grass:1},high:{scale:1,shadows:2,draw:1,mirror:true,bloom:true,ao:true,grass:2},ultra:{scale:1,shadows:3,draw:1.25,mirror:true,bloom:true,ao:true,grass:3}};
