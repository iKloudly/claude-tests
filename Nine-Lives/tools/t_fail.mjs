import {game} from './h.mjs';const t=await game({save:{done:{m1:3,m2:2,m3:1,m4:3},money:8000}});const {ev,wait,shot,log,p,hold}=t;
// fail mission 4 mid-drive then retry from checkpoint in the car
await ev(()=>{const d=g.M.defs.find(d=>d.id==='m4');g.at(d.x,d.z,0);g.startMission(d);});await wait(700);await t.key('KeyE');await wait(500);
await ev(()=>{const v=g.M.cur.cast.mine;g.W.p.place(v.x+1.6*v.fz,v.y+.05,v.z-1.6*v.fx);});await wait(300);await t.key('KeyF');await wait(500);log('step',await ev(()=>[g.M.cur.i,!!g.W.p.car,g.M.cur.cp.veh]));await hold('KeyW',1200);await shot('n1');
await ev(()=>{g.W.p.inv=0;if(g.W.p.car)g.W.p.exit(true);g.W.p.inv=0;g.W.p.hurt(9999);});await wait(3400);await shot('n2');log('retry screen',await ev(()=>!!document.querySelector('#stack .y')));await p.click('#stack .y');await wait(1200);log('retried',await ev(()=>[g.M.cur?.i,g.M.cur?.over,g.W.p.car?.d.id,g.W.p.koT,g.W.p.hp,g.S.d.lives,!!g.M.cur.cast.xvan]));await shot('n3');
// watch the van drive for a bit
log('van',await ev(()=>{const v=g.M.cur.cast.xvan;return[v.x|0,v.z|0,+v.speed.toFixed(1),v.ai?.pi,v.ai?.path.length];}));await wait(5000);log('van',await ev(()=>{const v=g.M.cur?.cast.xvan;return v&&[v.x|0,v.z|0,+v.speed.toFixed(1),v.ai?.pi,v.hp];}));
await ev(()=>{g.M.failT=0;g.bus.emit('abort');});await wait(300);log('abort',await ev(()=>[!!g.M.cur,g.S.mode,g.W.npcs.filter(n=>n.role==='story').length]));
if(process.argv[2]!=='race'){}
// race simulated at speed: do the AI racers finish?
log('race',await ev(async()=>{if(g.W.p.car)g.W.p.exit(true);g.clearWanted(false);const o=[];for(let k=0;k<4;k++){const r=g.A.RACES[k];g.at(r.x,r.z,0);const v=new g.Vehicle('sports',r.x,r.z,0);g.W.p.enter(v);g.A.race(k);const vs=g.W.act.vehs;g.OPT.fps=0.0001;let n=0;for(;n<30*170;n++){g.step(1/30);g.endInput();if(n>200&&vs.every(v=>!v.ai||v.ai.pi>=v.ai.path.length-1))break;if(n%200===0)await new Promise(r=>setTimeout(r,0));}o.push([r.n,'t',+(n/30).toFixed(0),vs.map(v=>v.ai?v.ai.pi+'/'+v.ai.path.length:'x').join(' ')]);g.bus.emit('abort');g.W.p.exit(true);for(const v of vs)v.remove();}g.OPT.fps=0;return o;}));
await t.end();
