import {game} from './h.mjs';const t=await game({save:{done:{m1:3,m2:2}}});const {ev,log}=t;const k=+process.argv[2];
log('race',await ev(async k=>{const r=g.A.RACES[k];g.at(r.x,r.z,0);const v=new g.Vehicle('sports',r.x,r.z,0);g.W.p.enter(v);g.A.race(k);const vs=g.W.act.vehs;g.OPT.fps=0.0001;let n=0;for(;n<30*200;n++){g.step(1/30);g.endInput();if(n>200&&vs.every(v=>!v.ai||v.ai.pi>=v.ai.path.length-1))break;if(n%200===0)await new Promise(r=>setTimeout(r,0));}
// second pass: drive the player's car along the checkpoints to win
const res=[r.n,'secs',+(n/30).toFixed(0),vs.map(v=>v.ai?v.ai.pi+'/'+v.ai.path.length+' hp'+(v.hp|0):'x').join(' | ')];g.bus.emit('abort');
g.W.p.enter(v);g.A.race(k);for(let i=0;i<130;i++){g.step(1/30);g.endInput();}let c=0;for(let i=0;i<900&&g.W.act;i++){const G=g.nav.goal;if(G&&i%3===0){v.x=G.x;v.z=G.z;c++;}g.step(1/30);g.endInput();}return[...res,'won',g.S.d.rec['race'+k+'_won'],g.S.d.money];},k));await t.end();
