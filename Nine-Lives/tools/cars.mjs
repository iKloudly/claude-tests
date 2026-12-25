// Close views of vehicles in daylight: node tools/cars.mjs <prefix> [types]
import {game} from './h.mjs';const [pre='v',types='sports,compact,muscle,van,police,bike']=process.argv.slice(2);const t=await game({w:960,h:540});const {ev,wait,shot}=t;
await ev(()=>{Object.assign(g.OPT,g.PRESET.high,{preset:'high',adapt:false});g.apply();g.env.hour=10.5;g.setWeather('clear',true);g.at(g.X[9]+9,g.Z[6]+30,Math.PI);});
let i=0;for(const ty of types.split(',')){const a=i++%2?2.45:-.6;await ev(([ty,a])=>{const p=g.W.p,x=g.X[9]-2,z=g.Z[6]+36;for(const v of [...g.vehicles])if(Math.hypot(v.x-x,v.z-z)<14)v.remove();const v=new g.Vehicle(ty,x,z,Math.PI);v.parked=true;const R=v.d.L*1.05+1;g.cam.cut={p:[x+Math.sin(a)*R,1.5+v.d.H*.35,z+Math.cos(a)*R],t:[x,v.d.H*.42,z],d:1,e:1,fov:40};},[ty,a]);await wait(1100);await shot(pre+'_'+ty);}
await t.end();
