import type { Player } from '../entities/player';
import type { Npc } from '../entities/npc';
/** Late-bound references so systems can reach each other without import cycles. */
export const W={ p:null as Player, npcs:[] as Npc[], time:0, dt:0, ts:1, cut:false, wanted:{stars:0,heat:0,seen:0,lkx:0,lkz:0,search:0,radius:0}, mission:null as any, hitstop:0, shake:0, interior:null as any, camYaw:0, camPitch:0, danger:0, combat:0, noCrime:false, act:null as any, fill:1.5, lx:0, lz:0 };
export const shake=(a:number)=>{W.shake=Math.min(1.2,Math.max(W.shake,a));};
