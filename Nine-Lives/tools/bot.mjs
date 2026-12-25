// Plays missions through the real mission engine at high simulation speed. Teleports instead of travelling: this checks logic, not travel.
import {game} from './h.mjs';
const ids=process.argv.slice(2);const t=await game();const {ev,wait,log,p}=t;
const save=await ev(()=>{g.OPT.fps=0.0001;return 1;});void save;
for(const id of ids){try{const r=await ev(async([id,alt])=>{const M=g.M,W=g.W,p=W.p,S=g.S,UI=g.UI;const d=M.defs.find(q=>q.id===id);
  const all=M.defs.filter(q=>!q.side).map(q=>q.id),side=id[0]==='s';const upto=side?all.indexOf(d.req):all.indexOf(id)-1;S.d.done={};for(let k=0;k<=upto;k++)S.d.done[all[k]]=1;S.d.money=50000;if(alt)S.d.choice={heist:'loud',crew:'reyna'};
  const press=k=>{g.fake.down(k);};const rel=k=>g.fake.up(k);let pass=false,failMsg='';g.passed=null;
  p.koT=0;p.hp=p.maxHp;if(p.car)p.exit(true);p.place(d.x,(d.y??g.floorAt(d.x,d.z,g.terrain(d.x,d.z)+.6))+.05,d.z);
  for(let i=0;i<20;i++){g.step(1/30);g.endInput();}
  const pr=g.prompt.cur&&g.prompt.cur.t;press('KeyE');g.step(1/30);g.endInput();rel('KeyE');const viaPrompt=!!M.cur;if(!M.cur)g.startMission(d);
  const c=M.cur,trail=[];let n=0,last=-1,stuck=0,sim=0;const t0=performance.now();
  while(M.cur===c&&performance.now()-t0<13000&&stuck<2600){n++;sim+=1/30;const s=c.steps[c.i];if(c.i!==last){trail.push([c.i,(s?.t||(s?.say?'scene':'act')).slice(0,46),+sim.toFixed(0)]);last=c.i;stuck=0;}else stuck++;
    if(c.over){failMsg='FAILED at step '+c.i+' '+(s?.t||'')+': '+document.querySelector('#big p').textContent;break;}
    p.hp=p.maxHp;if(p.car&&!p.car.dead)p.car.hp=Math.max(p.car.hp,p.car.d.hp);for(const q of c.npcs)if(q.team==='ally'&&!q.dead)q.hp=Math.max(q.hp,q.max||100);
    if(g.inScene()){if(n%6===0)press('Space');}
    else if(UI.anyScreen()){(document.querySelector(alt?'#stack [data-i="1"]':'#stack [data-i="0"]')||document.querySelector('#stack .y'))?.click();}
    else if(s){const tx=s.t||'';
      const fo=c.npcs.filter(q=>q.team!=='ally'&&!q.dead&&(q.state==='fight'||q.state==='guard'));
      if(/photo:/i.test(tx)){if(stuck===30)S.d.stats.photos=(S.d.stats.photos||0)+1;}
      else if(/^Knock|^Cause/.test(tx)){if(n%10===0)S.d.stats.damage=(S.d.stats.damage||0)+60;}
      else if(/birds/.test(tx)){if(n%20===0)S.d.stats.birds=(S.d.stats.birds||0)+1;}
      else if(c.v.cr&&/shipments/.test(tx)){if(n%40===0){const q=c.v.cr.find(q=>!q.v.dead);if(q)q.v.damage(500,p);}}
      else if(c.v.vs&&/vans/.test(tx)){if(n%40===0){const q=c.v.vs.find(q=>!q.dead);if(q)q.damage(500,p);}}
      else if(/Ram the van/.test(tx)){if(n%20===0)c.cast.xvan.damage(25,p);const v=c.cast.xvan;if(p.car&&n%30===0){p.car.x=v.x+8;p.car.z=v.z;}}
      else if(g.nav.goal){const G=g.nav.goal;const near=Math.hypot(p.pos.x-G.x,p.pos.z-G.z);
        const boardV=g.vehicles.find(v=>v.mission&&Math.hypot(v.x-G.x,v.z-G.z)<1&&v.driver===null);
        const isBoard=boardV&&!p.car&&s.need&&s.need.some(k=>c.cast[k]===boardV);
        if(isBoard){if(n%15===0){p.place(boardV.x+boardV.fz*(boardV.d.W/2+.7),boardV.y+.05,boardV.z-boardV.fx*(boardV.d.W/2+.7));}if(n%15===4){press('KeyF');}if(n%15===6)rel('KeyF');}
        else if(p.car){if(near>1.5&&n%12===0){p.car.x=G.x;p.car.z=G.z;p.car.vx=p.car.vz=0;if(!p.car.boat)p.car.y=g.terrain(G.x,G.z)+.1;}else if(s.onfoot&&near<4){press('KeyF');}}
        else if(near>1&&n%8===0){const gy=UI.hud.goalY||0;p.place(G.x+(fo.length?1:0),(gy||g.floorAt(G.x,G.z,g.terrain(G.x,G.z)+.6))+.05,G.z);}
        if(n%14===0)press('KeyE');if(n%14===2)rel('KeyE');}
      if(!c.stealth||id!=='m5')for(const q of fo)if(q.target===p||/Clear|Drop/.test(tx))if(n%18===0&&q.state!=='ride')q.hurt(28,p,0,1);
      if(W.wanted.stars&&/lose|Shake/i.test(tx)&&stuck>100)g.clearWanted();if(W.wanted.stars&&stuck>200)g.clearWanted();}
    g.step(1/30);g.endInput();rel('Space');if(n%45===0)await new Promise(r=>setTimeout(r,0));}
  const res={id,pass:!!S.d.done[id]&&!failMsg,medal:S.d.done[id],prompt:pr,viaPrompt,sim:Math.round(sim),steps:trail.length,choice:{...S.d.choice},ending:S.d.ending,cur:M.cur?trail.slice(-3):undefined,failMsg:failMsg||undefined};
  if(M.cur)W.mission=M.cur,g.bus?.emit?.('abort');if(M.cur){try{UI.popAll();}catch{}M.failT=0;const cc=M.cur;cc.over=false;g.abort();}
  g.clearWanted();if(p.car)p.exit(true);for(let i=0;i<60;i++){g.step(1/30);g.endInput();if(i%20===0)await new Promise(r=>setTimeout(r,60));}return res;},[id,!!process.env.ALT]);log(r);}catch(e){log({id,CRASH:String(e.message).slice(0,900)});}}
await t.end();
