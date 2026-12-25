// Fishing from bite to catch with human-like lag, and losing all nine lives.
import {game} from './h.mjs';const {p,ev,wait,log,end,key}=await game({save:{money:5000}});
await ev(()=>{g.W.p.god=false;g.at(738,-130,Math.PI/2,1.8);});await wait(1200);log('prompt',await ev(()=>g.prompt.cur?.t));
if(!process.env.LIVES){await key('KeyE');await wait(500);log('act',await ev(()=>g.W.act?.n));for(const k of ['KeyF','KeyS']){await key(k);await wait(400);log('after',k,await ev(()=>[g.W.act?.n??'none',g.W.p.frozen]));await key('KeyE');await wait(400);}
const casts=await ev(async()=>{const out=[];g.OPT.fps=0.0001;const k=(t,c)=>window.dispatchEvent(new KeyboardEvent(t,{code:c,key:c,bubbles:true}));
 for(let n=0;n<10;n++){if(!g.W.act){k('keydown','KeyE');g.step(1/30);g.endInput();k('keyup','KeyE');for(let i=0;i<5&&!g.W.act;i++){g.step(1/30);g.endInput();}}
  if(!g.W.act){out.push('no start');continue;}const m0=g.S.d.money,f0=g.S.d.stats?.fish??0;let i=0,h=[],hold=false,reel=0,max=0;
  for(;i<30*60&&g.W.act;i++){const el=document.querySelector('.fish');if(el&&el.classList.contains('hide')){if(/bite!/i.test(document.querySelector('#hud').textContent)&&(h.b=(h.b||0)+1)>10){k('keydown','KeyE');g.step(1/30);g.endInput();k('keyup','KeyE');h.b=0;continue;}}
   else if(el){reel++;const z=parseFloat(el.children[0].style.bottom)/100+0.13,c=parseFloat(el.children[1].style.bottom)/100;h.push([z,c]);max=Math.max(max,parseFloat(el.querySelector('i').style.height)||0);const q=h[Math.max(0,h.length-7)],q0=h[Math.max(0,h.length-10)];if(i%4===0){const v=(q[1]-q0[1])*10;const w=q[1]+v*0.35<q[0];if(w!==hold){hold=w;k(w?'keydown':'keyup','Space');}}}
   g.step(1/30);g.endInput();}
  if(hold)k('keyup','Space');out.push({s:+(i/30).toFixed(1),reel:+(reel/30).toFixed(1),paid:g.S.d.money-m0,max:Math.round(max),fish:(g.S.d.stats?.fish??0)-f0,ended:!g.W.act});for(let j=0;j<20;j++){g.step(1/30);g.endInput();}}
 g.OPT.fps=0;return out;});casts.forEach(c=>log('cast',c));
}else{
const L=[];for(let i=0;i<9;i++){L.push(await ev(async()=>{const P=g.W.p;P.inv=0;P.hurt(9999,null);const s=performance.now();await new Promise(r=>{const t=setInterval(()=>{if((!P.dead&&P.hp>0&&performance.now()-s>1200)||performance.now()-s>9000){clearInterval(t);r();}},50);});await new Promise(r=>setTimeout(r,500));return[g.S.d.lives,Math.round(P.hp),g.S.d.money,+((performance.now()-s)/1000).toFixed(1)];}));}
log('lives,hp,money,secs',L);}
await end();
