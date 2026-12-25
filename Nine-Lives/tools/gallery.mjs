// Look check: the same twelve views every time. node tools/gallery.mjs <prefix> [preset]
import {game} from './h.mjs';const [pre='g',preset='high']=process.argv.slice(2);const t=await game({w:1280,h:720,save:{money:900}});const {ev,wait,log,shot}=t;
await ev(pr=>{Object.assign(g.OPT,g.PRESET[pr],{preset:pr,adapt:false});g.apply();},preset);
const only=process.argv[4]?.split(',');const V=[['street',13,'clear','X[9]+9','Z[6]+30',Math.PI,.18],['dusk',18.9,'clear','X[6]+9','Z[7]+20',Math.PI,.1],['night',21.6,'clear','X[8]+9','Z[5]+20',Math.PI*.5,.12],['rain',21.5,'rain','X[9]+9','Z[6]+30',Math.PI,.14],['beach',10,'clear','640','40',Math.PI*.5,.12],['suburb',9,'clear','X[3]+9','Z[3]+20',0,.15],['swamp',16,'clear','-380','300',-1,.12],['docks',17.6,'clear','60','620',.6,.12],['home',8,'clear','X[6]-4','212',Math.PI,.2]];
for(const [n,h,w,x,z,yaw,pitch] of V){if(only&&!only.includes(n))continue;await ev(([h,w,x,z,yaw,pitch])=>{const X=g.X,Z=g.Z;g.env.hour=h;g.setWeather(w,true);g.at(eval(x),eval(z),yaw);g.cam.pitch=pitch;},[h,w,x,z,yaw,pitch]);await wait(2200);await shot(pre+'_'+n);}
if(!only||only.includes('cat')){// close on the cat, running, and a car
await ev(()=>{g.env.hour=16;g.setWeather('clear',true);g.at(g.X[9]+9,g.Z[6]+30,Math.PI);g.cam.pitch=.1;g.cam.zoom=.6;g.cam.yaw=Math.PI+2.4;});await wait(900);await shot(pre+'_cat');
await ev(()=>{g.cam.zoom=1;const p=g.W.p;const v=new g.Vehicle('sports',p.x-6,p.z,Math.PI,0xd8283c);p.enter(v);g.cam.yaw=Math.PI+.5;g.cam.pitch=.14;});await wait(1200);await shot(pre+'_car');}await t.end();
