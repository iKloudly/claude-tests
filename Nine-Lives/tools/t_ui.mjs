import {game} from './h.mjs';const t=await game({cat:'duchess',save:{done:{m1:3,m2:2,m3:1,m4:3},money:80000}});const {ev,wait,shot,log,p,hold}=t;
const open=async(id,dx,n)=>{await ev(()=>g.UI.popAll());await ev(id=>{g.S.mode='play';g.bus.emit('open',id);},id);await wait(300);await shot(n);log(id.type,await ev(()=>g.UI.anyScreen()));};
await open({type:'shop',poi:{data:'guns'}},0,'u1');await p.click('[data-w=bazooka]').catch(()=>{});log('bought',await ev(()=>[g.S.d.weapons,g.S.d.money]));
await open({type:'shop',poi:{data:'clothes'}},0,'u2');await p.click('[data-k=h][data-i=fedora]');await p.click('[data-k=o][data-i="2"]');await wait(100);log('wear',await ev(()=>[g.S.d.hat,g.S.d.outfit]));await t.key('Escape');await wait(200);log('closed',await ev(()=>[g.UI.anyScreen(),g.S.mode]));
await t.key('KeyM');await wait(700);await shot('u3');await p.mouse.click(800,300);await wait(200);log('wp',await ev(()=>[g.nav.wp,g.nav.line.length]));await t.key('KeyM');await wait(200);
await t.key('KeyP');await wait(300);await shot('u4');await p.click('[data-a=jobs]');await wait(200);await shot('u5');await ev(()=>g.UI.popAll());await ev(()=>g.S.mode='play');await ev(()=>g.UI.openPhone('feed'));await wait(200);await shot('u6');await ev(()=>{g.UI.popAll();g.S.mode='play';});
await t.key('Escape');await wait(300);await shot('u7');await p.click('[data-a=o]');await wait(200);await shot('u8');log('pause',await ev(()=>g.S.mode));await p.click('[data-tab=Controls]');await p.click('[data-b=hiss]');await t.key('KeyZ');log('rebind',await ev(()=>g.OPT.keys));await wait(200);await t.key('Escape');await wait(250);await t.key('Escape');await wait(300);log('mode',await ev(()=>g.S.mode));
// save, corrupt, recover
log('save',await ev(async()=>{const st=g.state;g.UI.snap();st.writeSave(1);g.S.d.money=777;st.writeSave(1);localStorage.setItem('ninelives.slot1','zzz|{broken');const r=st.readSave(1);return[!!r,r?.recovered,r?.money,Object.keys(r?.done||{}).length];}));
// death flow
await ev(()=>{g.W.p.inv=0;g.W.p.hurt(999,null);});await wait(1500);await shot('u9');await wait(4200);await shot('u10');log('respawn',await ev(()=>[g.S.d.lives,g.S.d.money,g.W.p.koT,g.W.interior?.id,g.W.p.hp]));
// nap
await ev(()=>{const b=g.pois.find(q=>q.type==='bed');g.at(b.x,b.z,0,b.y+.05);});await wait(500);log('bed',await ev(()=>g.prompt.cur?.t));await t.key('KeyE');await wait(3200);log('nap',await ev(()=>[g.env.hour,g.S.d.stats.naps,g.W.cut]));
await ev(()=>g.A.rhythm('club'));await wait(4200);const hits=await ev(()=>{const {seq,now}=g.A.rhythm.seq();return new Promise(r=>{let n=0;const f=()=>{const t=now();for(const q of seq)if(!q.h&&Math.abs(q.t-t)<0.03){g.A.rhythm.hit(q.l);n++;}if(n<16)requestAnimationFrame(f);else r(n);};f();});});await shot('u11');log('rhythm',hits);await t.key('Escape');await wait(200);log('mode',await ev(()=>g.S.mode));
await ev(()=>{g.UI.openPhone('stats');});await wait(200);await shot('u12');await t.end();
