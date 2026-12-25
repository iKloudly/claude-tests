// Real-time FPS on this machine for each preset, street level, downtown, day and wet night.
import {game} from './h.mjs';const t=await game();const {ev,wait,log}=t;
for(const pr of ['low','medium','high']){await ev(pr=>{const P={low:{scale:0.7,shadows:0,draw:0.6,mirror:false,bloom:false},medium:{scale:0.85,shadows:1,draw:0.8,mirror:false,bloom:true},high:{scale:1,shadows:2,draw:1,mirror:true,bloom:true}}[pr];Object.assign(g.OPT,P,{preset:pr});g.apply();},pr);
 for(const [n,h,w] of [['day',13,'clear'],['wetnight',21.5,'rain']]){await ev(([h,w])=>{g.at(g.X[9]+9,g.Z[6]+30,Math.PI);g.env.hour=h;g.setWeather(w,true);},[h,w]);await wait(2500);const a=await ev(()=>[g.perf.frames,performance.now()]);await wait(4000);const b=await ev(()=>[g.perf.frames,performance.now(),g.perf]);log(pr,n,'fps',((b[0]-a[0])/(b[1]-a[1])*1000).toFixed(1),'cpu',b[2].cpu.toFixed(1),'calls',b[2].calls,'tris',b[2].tris);}}
await t.end();
