// Frame pacing: drive and run across town for ~40 s in real time; reports the spikes a player feels.
import {game} from './h.mjs';const [preset='medium']=process.argv.slice(2);const t=await game({w:1280,h:720});const {ev,wait,log,p}=t;
await ev(pr=>{if(pr!=='auto'){Object.assign(g.OPT,g.PRESET[pr],{preset:pr});g.apply();}
 window.F=[];let l=performance.now();const tick=()=>{const n=performance.now();F.push([n-l,g.perf.cpu]);l=n;requestAnimationFrame(tick);};requestAnimationFrame(tick);},preset);
const rep=async n=>{const r=await ev(()=>{const f=F.map(q=>q[0]).slice(3);F.length=0;const s=[...f].sort((a,b)=>a-b),q=k=>+s[Math.floor(s.length*k)].toFixed(1),sum=f.reduce((a,b)=>a+b,0);return{fps:+(f.length/sum*1000).toFixed(1),p50:q(.5),p95:q(.95),p99:q(.99),max:q(.9999),over50:f.filter(x=>x>50).length,over100:f.filter(x=>x>100).length,cpu:+g.perf.cpu.toFixed(1),calls:g.perf.calls,tris:g.perf.tris,ratio:g.dynRes?.()};});log(n,r);};
await ev(()=>{g.env.hour=15;g.setWeather('clear',true);g.at(g.X[6]-4,212,Math.PI);});await wait(1500);await rep('settle');
await p.keyboard.down('KeyW');await p.keyboard.down('ShiftLeft');await wait(11000);await rep('sprint');await p.keyboard.up('ShiftLeft');
await ev(()=>{const p=g.W.p,v=new g.Vehicle('sports',g.X[7]+2.6,g.Z[8]-20,Math.PI,0xd8283c);p.enter(v);g.cam.yaw=Math.PI;});await wait(13000);await rep('drive');await p.keyboard.up('KeyW');
await ev(()=>{g.W.p.exit(true);g.env.hour=21.5;g.setWeather('rain',true);g.at(g.X[9]+9,g.Z[6]+30,Math.PI);});await wait(1500);await rep('teleport');
await p.keyboard.down('KeyW');await wait(8000);await p.keyboard.up('KeyW');await rep('rainwalk');await t.end();
