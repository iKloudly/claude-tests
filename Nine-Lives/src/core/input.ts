import { OPT, saveOpt } from './state';
import { bus, clamp } from './util';
export const ACTIONS:Record<string,[string,string,string]>={ // label, default key, gamepad button
 fwd:['Move forward','KeyW',''],back:['Move back','KeyS',''],left:['Move left','KeyA',''],right:['Move right','KeyD',''],sprint:['Sprint / nitro','ShiftLeft','10'],jump:['Jump / climb / handbrake','Space','0'],crouch:['Crouch / sneak','ControlLeft','11'],dodge:['Dodge','KeyC','1'],
 use:['Interact','KeyE','2'],veh:['Enter / exit vehicle','KeyF','3'],abil:['Special ability','KeyQ','4'],fire:['Attack / fire','Mouse0','7'],aim:['Aim','Mouse2','6'],wheel:['Weapon wheel','Tab','5'],
 map:['Map','KeyM','8'],phone:['Phone','KeyP','12'],hero:['Character','KeyI',''],meow:['Meow (hold: purr)','KeyV','13'],hiss:['Hiss / intimidate','KeyX',''],horn:['Horn / siren','KeyH','10'],radio:['Next radio station','KeyR','14'],camera:['Camera distance','KeyB',''],pause:['Pause','Escape','9']};
export const inp={ mx:0,my:0,wheel:0,pad:false,ax:0,ay:0,locked:false, gate:true };
const held=new Set<string>(),hit=new Set<string>();let padPrev:boolean[]=[],padNow:boolean[]=[];
export const keyOf=(a:string)=>OPT.keys[a]||ACTIONS[a][1];
export const pretty=(k:string)=>({Mouse0:'Left click',Mouse2:'Right click',Mouse1:'Middle click',ShiftLeft:'Shift',ControlLeft:'Ctrl',Escape:'Esc',Space:'Space',AltLeft:'Alt'} as any)[k]||k.replace(/^Key|^Digit/,'');
const PADN=['A','B','X','Y','LB','RB','LT','RT','Back','Start','L3','R3','D-up','D-down','D-left','D-right'];
export const label=(a:string)=>inp.pad&&ACTIONS[a][2]?PADN[+ACTIONS[a][2]]:pretty(keyOf(a));
let capture:(k:string)=>void=null;
export function rebind(a:string,cb:()=>void){capture=k=>{capture=null;if(k!=='Escape'){for(const o in ACTIONS)if(o!==a&&keyOf(o)===k)OPT.keys[o]=keyOf(a);OPT.keys[a]=k;saveOpt();}cb();};}
const press=(k:string)=>{if(!held.has(k)){held.add(k);hit.add(k);}};
export function initInput(canvas:HTMLElement){
  addEventListener('keydown',e=>{if(capture){e.preventDefault();e.stopPropagation();capture(e.code);return;}if((e.target as any)?.tagName==='INPUT')return;if(['Tab','Space','ArrowUp','ArrowDown','AltLeft'].includes(e.code)||(e.ctrlKey&&['KeyS','KeyD','KeyR','KeyF','KeyE','KeyP','KeyH'].includes(e.code)))e.preventDefault();inp.pad=false;if(!e.repeat){press(e.code);bus.emit('key',e.code);}},true);
  addEventListener('keyup',e=>held.delete(e.code));addEventListener('blur',()=>{held.clear();bus.emit('blur');});
  addEventListener('mousedown',e=>{if(capture){e.preventDefault();capture('Mouse'+e.button);return;}if(inp.locked||!inp.gate)press('Mouse'+e.button);});addEventListener('mouseup',e=>held.delete('Mouse'+e.button));
  addEventListener('contextmenu',e=>e.preventDefault());addEventListener('wheel',e=>{inp.wheel+=Math.sign(e.deltaY);},{passive:true});
  addEventListener('mousemove',e=>{if(inp.locked){inp.mx+=clamp(e.movementX,-200,200);inp.my+=clamp(e.movementY,-200,200);}});
  document.addEventListener('pointerlockchange',()=>{const was=inp.locked;inp.locked=document.pointerLockElement===canvas;if(was&&!inp.locked)bus.emit('unlock');});
}
export const lock=()=>{const c=document.getElementById('c') as any;try{const p=c.requestPointerLock?.();p?.catch?.(()=>{});}catch{}};
export const unlock=()=>{if(document.pointerLockElement)document.exitPointerLock();};
export const down=(a:string)=>held.has(keyOf(a))||(ACTIONS[a][2]!==''&&padNow[+ACTIONS[a][2]]);
export const pressed=(a:string)=>hit.has(keyOf(a))||(ACTIONS[a][2]!==''&&padNow[+ACTIONS[a][2]]&&!padPrev[+ACTIONS[a][2]]);
export const consume=(a:string)=>{hit.delete(keyOf(a));if(ACTIONS[a][2]!=='')padPrev[+ACTIONS[a][2]]=true;};
export const digit=()=>{for(let i=1;i<=9;i++)if(hit.has('Digit'+i))return i;return 0;};
export function pollInput(dt:number){
  let x=(down('right')?1:0)-(down('left')?1:0),y=(down('fwd')?1:0)-(down('back')?1:0);const g=navigator.getGamepads?.()?.find?.(p=>p&&p.connected);padPrev=padNow;padNow=[];
  if(g){padNow=g.buttons.map(b=>b.pressed||b.value>0.4);const dz=(v:number)=>Math.abs(v)<0.16?0:(v-Math.sign(v)*0.16)/0.84;const a=dz(g.axes[0]),b=dz(g.axes[1]),c=dz(g.axes[2]),d=dz(g.axes[3]);if(padNow.some(Boolean)||a||b||c||d)inp.pad=true;if(inp.pad){if(a||b){x=a;y=-b;}inp.mx+=c*Math.abs(c)*1500*dt;inp.my+=d*Math.abs(d)*1000*dt;}}
  const l=Math.hypot(x,y);if(l>1){x/=l;y/=l;}inp.ax=x;inp.ay=y;
}
export function endInput(){hit.clear();inp.mx=inp.my=inp.wheel=0;}
/** Test hook: drive the game from automation. */
export const fake={down:(k:string)=>press(k),up:(k:string)=>held.delete(k),mouse:(x:number,y:number)=>{inp.mx+=x;inp.my+=y;}};
