import { chromium } from 'playwright';
export async function open(url,{w=1280,h=720}={}){
  const b=await chromium.launch({channel:'chromium',headless:true,args:['--use-gl=angle','--use-angle=gl-egl','--ignore-gpu-blocklist','--enable-gpu','--autoplay-policy=no-user-gesture-required'],env:{...process.env,GALLIUM_DRIVER:'d3d12'}});
  const p=await b.newPage({viewport:{width:w,height:h}});const errs=[];
  p.on('console',m=>{if(m.type()==='error'||m.type()==='warning'){const t=m.text();if(!/GPU stall|swiftshader|AudioContext/i.test(t))errs.push(t.slice(0,500));}});p.on('pageerror',e=>errs.push('PAGEERROR '+(e.stack||e.message).slice(0,700)));
  p.setDefaultTimeout(6000);await p.goto(url,{timeout:30000});return{b,p,errs};
}
