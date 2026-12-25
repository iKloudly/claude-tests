import { open } from './browser.mjs';
/** Boot straight into a new game. Returns page helpers. */
export async function game({cat='biscuit',save={},w=1280,h=720,init}={}){
  const {b,p,errs}=await open('http://localhost:5173/',{w,h});if(init)await p.evaluate(init);
  await p.waitForFunction(()=>window.__game,null,{timeout:40000});
  await p.evaluate(async([cat,save])=>{window.__auto=true;const g=window.g=__game;const d=Object.assign(JSON.parse(JSON.stringify(g.S.d)),{cat},save);await g.UI.hooks.start(0,d,false);g.at=(x,z,yaw=0,y)=>{const p=g.W.p;if(p.car)p.exit(true);p.place(x,y??g.floorAt(x,z,g.terrain(x,z)+0.6),z,yaw);g.cam.yaw=yaw;g.cam.pitch=0.2;g.cam.init=false;};},[cat,save]);
  const ev=(f,a)=>p.evaluate(f,a),wait=t=>p.waitForTimeout(t),shot=n=>p.screenshot({path:`tools/shots/${n}.jpg`}),hold=async(k,t)=>{for(const q of [].concat(k))await p.keyboard.down(q);await wait(t);for(const q of [].concat(k))await p.keyboard.up(q);};
  const log=(...a)=>console.log(...a.map(q=>typeof q==='string'?q:JSON.stringify(q)));await wait(400);
  const end=async()=>{log('ERRS',errs.length,[...new Set(errs)].slice(0,6).join('\n'));await b.close();};
  return{b,p,errs,ev,wait,shot,hold,log,end,key:k=>p.keyboard.press(k)};
}
