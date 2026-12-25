/** Everything you hear is synthesised: effects, voices, engines, ambience, score and six radio stations. */
import { OPT, S } from '../core/state';
import { clamp, clamp01, damp, lerp, R, rng, bus } from '../core/util';
import { U } from '../world/materials';
let C:AudioContext,master:GainNode,sfx:GainNode,mus:GainNode,voc:GainNode,noise:AudioBuffer,verb:ConvolverNode,duck:GainNode;
export const ears={x:0,y:0,z:0,rx:1,rz:0};
export const audioReady=()=>!!C;
export function initAudio(){
  if(C){C.resume();return;}
  C=new AudioContext();master=C.createGain();const cp=C.createDynamicsCompressor();cp.threshold.value=-14;cp.ratio.value=5;master.connect(cp).connect(C.destination);
  sfx=C.createGain();voc=C.createGain();mus=C.createGain();duck=C.createGain();sfx.connect(master);voc.connect(master);mus.connect(duck).connect(master);
  noise=C.createBuffer(1,C.sampleRate*2,C.sampleRate);const d=noise.getChannelData(0);for(let i=0;i<d.length;i++)d[i]=Math.random()*2-1;
  verb=C.createConvolver();const ir=C.createBuffer(2,C.sampleRate*1.4,C.sampleRate);for(let c=0;c<2;c++){const q=ir.getChannelData(c);for(let i=0;i<q.length;i++)q[i]=(Math.random()*2-1)*Math.pow(1-i/q.length,2.6);}verb.buffer=ir;const vg=C.createGain();vg.gain.value=0.22;verb.connect(vg).connect(master);
  vols();loops();
}
export function vols(){if(!C)return;master.gain.value=OPT.master;sfx.gain.value=OPT.sfx;voc.gain.value=OPT.voice;}
interface P{x:number,y?:number,z:number,r?:number}
function out(p?:P,v=1,bus_=sfx):AudioNode|null{if(!C||C.state!=='running')return null;const g=C.createGain();if(!p){g.gain.value=v;g.connect(bus_);return g;}
  const dx=p.x-ears.x,dy=(p.y??ears.y)-ears.y,dz=p.z-ears.z,d=Math.hypot(dx,dy,dz),r=p.r||9;const a=v*Math.min(1,r/(d+r*0.35))*clamp01(1.25-d/(r*13));if(a<0.006)return null;g.gain.value=a;const pn=C.createStereoPanner();pn.pan.value=d<0.5?0:clamp((dx*ears.rx+dz*ears.rz)/d,-0.85,0.85);
  if(d>25){const f=C.createBiquadFilter();f.type='lowpass';f.frequency.value=clamp(14000-d*110,900,14000);g.connect(f).connect(pn);}else g.connect(pn);pn.connect(bus_);return g;}
const env=(g:AudioParam,t:number,a:number,pk:number,d:number)=>{g.setValueAtTime(0.0001,t);g.linearRampToValueAtTime(pk,t+a);g.exponentialRampToValueAtTime(0.0001,t+a+d);};
function tone(o:AudioNode,type:OscillatorType,f0:number,f1:number,dur:number,v:number,t=0,a=0.005){if(!o)return;const T=C.currentTime+t,os=C.createOscillator(),g=C.createGain();os.type=type;os.frequency.setValueAtTime(f0,T);os.frequency.exponentialRampToValueAtTime(Math.max(20,f1),T+dur);env(g.gain,T,a,v,dur);os.connect(g).connect(o);os.start(T);os.stop(T+dur+a+0.02);}
function nz(o:AudioNode,type:BiquadFilterType,f0:number,f1:number,q:number,dur:number,v:number,t=0,a=0.003){if(!o)return;const T=C.currentTime+t,s=C.createBufferSource(),f=C.createBiquadFilter(),g=C.createGain();s.buffer=noise;s.loop=true;f.type=type;f.frequency.setValueAtTime(f0,T);f.frequency.exponentialRampToValueAtTime(Math.max(30,f1),T+dur);f.Q.value=q;env(g.gain,T,a,v,dur);s.connect(f).connect(g).connect(o);s.start(T,Math.random());s.stop(T+dur+a+0.02);}
/** Formant voice used for meows, hisses and mumbled speech. */
function voice(o:AudioNode,f:number[],dur:number,form:[number,number][],v=0.5,rough=0,t0=0){if(!o)return;const T=C.currentTime+t0,os=C.createOscillator(),g=C.createGain(),vib=C.createOscillator(),vg=C.createGain();os.type='sawtooth';f.forEach((q,i)=>i?os.frequency.linearRampToValueAtTime(q,T+dur*i/(f.length-1)):os.frequency.setValueAtTime(q,T));vib.frequency.value=rough?38:6.5;vg.gain.value=f[0]*(rough?0.2:0.016);vib.connect(vg).connect(os.frequency);env(g.gain,T,dur*0.18,v,dur*0.82);
  form.forEach(([a,b],i)=>{const bp=C.createBiquadFilter();bp.type='bandpass';bp.Q.value=5+i*2;bp.frequency.setValueAtTime(a,T);bp.frequency.linearRampToValueAtTime(b,T+dur*0.45);bp.frequency.linearRampToValueAtTime(a*0.9,T+dur);const bg=C.createGain();bg.gain.value=[1.5,1.1,0.6][i];os.connect(bp).connect(bg).connect(g);});g.connect(o);os.start(T);vib.start(T);os.stop(T+dur+0.05);vib.stop(T+dur+0.05);}
export const snd={
  meow(p:P=null,k=1,mood='meow'){const o=out(p,0.75,voc),r=R.r(0.93,1.08)*k;if(mood==='angry')voice(o,[430*r,620*r,380*r],0.7,[[700,1300],[1700,2300],[3100,3300]],0.5,1);else if(mood==='beg')voice(o,[620*r,900*r,820*r,560*r],0.75,[[600,1250],[1900,2500],[3200,3600]],0.42);else if(mood==='chirp')voice(o,[700*r,1050*r],0.16,[[900,1400],[2200,2600],[3300,3500]],0.35);else voice(o,[480*r,760*r,690*r,430*r],R.r(0.42,0.6),[[520,1150],[1500,2250],[3000,3400]],0.45);},
  yowl(p:P,k=1){const o=out(p,1,voc);voice(o,[420*k,980*k,900*k,1040*k,380*k],1.1,[[700,1500],[1700,2600],[3200,3700]],0.8,1);nz(o,'bandpass',1800,3200,2,1,0.35);},
  hiss(p:P=null){const o=out(p,0.7,voc);nz(o,'highpass',2600,4200,0.7,0.55,0.55,0,0.04);nz(o,'bandpass',900,1500,3,0.4,0.2,0,0.03);},
  bark(p:P,k=1){const o=out({...p,r:12},0.7,voc);for(let i=0;i<R.i(1,2);i++)voice(o,[300*k,360*k,170*k],0.15,[[500,900],[1200,1600],[2500,2600]],0.7,1,i*0.24);},
  chitter(p:P){const o=out(p,0.5,voc);for(let i=0;i<4;i++)voice(o,[800+i*60,560],0.06,[[900,1300],[2200,2500],[3400,3500]],0.4,1,i*0.08);},
  talk(p:P,k=1,n=5){const o=out(p,0.4,voc);for(let i=0;i<n;i++){const f=R.r(210,300)*k;voice(o,[f,f*R.r(0.85,1.25)],R.r(0.07,0.12),[[R.r(350,800),R.r(400,900)],[R.r(1100,2200),R.r(1100,2200)],[2900,3000]],0.36,0,i*0.105);}},
  step(p:P,s:number,v=1){const o=out(p,0.12*v);const f=[420,650,300,240,260,520,300][s]||420;nz(o,'lowpass',f*2.4,f,0.8,0.06,0.8);if(s===0||s===5)tone(o,'sine',150,70,0.05,0.25);},
  thud(p:P,v=1){const o=out(p,0.5*v);tone(o,'sine',140,45,0.16,0.9);nz(o,'lowpass',700,200,1,0.1,0.5);},
  swipe(p:P){nz(out(p,0.35),'bandpass',1500,4200,1.4,0.13,0.6,0,0.02);},
  scratch(p:P){const o=out(p,0.4);for(let i=0;i<3;i++)nz(o,'bandpass',2600,1500,3,0.09,0.6,i*0.1);},
  hit(p:P,v=1){const o=out(p,0.6*v);tone(o,'triangle',320,80,0.12,0.8);nz(o,'bandpass',1800,500,1,0.09,0.7);},
  bonk(p:P){const o=out(p,0.5);tone(o,'sine',620,240,0.2,0.7);tone(o,'triangle',930,300,0.12,0.3);},
  glass(p:P,v=1){const o=out(p,0.4*v);nz(o,'highpass',5200,3000,0.8,0.22,0.6);for(let i=0;i<5;i++)tone(o,'sine',R.r(2200,5600),R.r(1800,4000),0.13,0.16,i*0.03+R()*0.03);},
  crash(p:P,v=1){const o=out({...p,r:16},0.75*clamp(v,0.15,1.1));nz(o,'lowpass',2600,240,0.8,0.32+v*0.2,1);tone(o,'square',95,38,0.2,0.4);for(let i=0;i<3;i++)tone(o,'triangle',R.r(300,900),R.r(150,400),0.18,0.14,i*0.035);if(v>0.5)this.glass(p,v);},
  boom(p:P){const o=out({...p,r:40},1.1);nz(o,'lowpass',1500,60,0.7,1.5,1.2);tone(o,'sine',110,24,1.0,1.2);nz(o,'bandpass',500,150,0.6,0.6,0.7,0.05);},
  shot(p:P,t='hairball'){const o=out({...p,r:14},0.6);if(t==='bazooka'){tone(o,'sine',190,50,0.35,1);nz(o,'lowpass',1800,300,1,0.5,0.8);}else if(t==='dart'){nz(o,'bandpass',3200,1500,2,0.09,0.8);tone(o,'sine',900,350,0.08,0.4);}else if(t==='sling'){tone(o,'sawtooth',240,720,0.1,0.3);nz(o,'highpass',2500,4000,1,0.07,0.4);}else if(t==='yarn'){tone(o,'triangle',220,460,0.14,0.5);}else{tone(o,'sine',340,110,0.13,0.9);nz(o,'bandpass',900,350,1.5,0.14,0.7);voice(o,[190,130],0.1,[[500,400],[1100,900],[2400,2400]],0.4,1);}},
  siren(p:P){const o=out({...p,r:26},0.22);tone(o,'triangle',650,1250,0.5,0.5,0,0.03);tone(o,'triangle',1250,650,0.5,0.5,0.5,0.03);},
  horn(p:P,k=1){const o=out({...p,r:18},0.35);tone(o,'sawtooth',390*k,388*k,0.4,0.35,0,0.02);tone(o,'sawtooth',492*k,490*k,0.4,0.35,0,0.02);},
  cash(){const o=out(null,0.35);tone(o,'sine',1320,1320,0.09,0.5);tone(o,'sine',1760,1760,0.22,0.5,0.07);},
  ui(k=1){tone(out(null,0.16),'triangle',620*k,760*k,0.06,0.6);},
  no(){const o=out(null,0.25);tone(o,'square',210,160,0.16,0.3);},
  pick(){const o=out(null,0.4);[784,988,1175,1568].forEach((f,i)=>tone(o,'triangle',f,f,0.2,0.4,i*0.06));},
  star(){const o=out(null,0.3);tone(o,'sawtooth',220,440,0.18,0.35);tone(o,'sawtooth',330,660,0.2,0.35,0.12);},
  pass(){const o=out(null,0.5);const n=[523,659,784,1047,784,1047,1319];n.forEach((f,i)=>{tone(o,'sawtooth',f,f,0.34,0.13,i*0.13);tone(o,'triangle',f/2,f/2,0.4,0.3,i*0.13);});},
  fail(){const o=out(null,0.5);[392,370,349,262].forEach((f,i)=>tone(o,'sawtooth',f,f*0.98,0.4,0.16,i*0.24));},
  thunder(){const o=out(null,0.8);nz(o,'lowpass',900,50,0.6,2.6,1.1,0.25,0.02);nz(o,'lowpass',300,40,0.6,3.2,0.9,0.7,0.1);},
  splash(p:P){const o=out(p,0.6);nz(o,'bandpass',1400,400,0.7,0.5,0.9);nz(o,'highpass',3000,5000,0.7,0.4,0.25,0.08);},
  bounce(p:P){tone(out(p,0.5),'sine',180,560,0.24,0.8);},
  power(){const o=out(null,0.4);tone(o,'sawtooth',200,900,0.35,0.25);tone(o,'triangle',400,1800,0.4,0.3,0.04);},
  note(f:number,v=0.3){const o=out(null,v);tone(o,'sawtooth',f,f,0.22,0.3);tone(o,'triangle',f*2,f*2,0.16,0.3);},
};
/* ---------- continuous loops ---------- */
const L:any={};
function loops(){
  const nl=(type:BiquadFilterType,f:number,q:number)=>{const s=C.createBufferSource(),b=C.createBiquadFilter(),g=C.createGain();s.buffer=noise;s.loop=true;b.type=type;b.frequency.value=f;b.Q.value=q;g.gain.value=0;s.connect(b).connect(g).connect(sfx);s.start(0,Math.random());return{g,b};};
  L.rain=nl('highpass',1700,0.4);L.wave=nl('lowpass',480,0.5);L.wind=nl('bandpass',330,0.7);L.city=nl('lowpass',210,0.6);L.skid=nl('bandpass',1050,3.5);L.fire=nl('bandpass',620,0.5);
  const e:any={g:C.createGain(),f:C.createBiquadFilter(),o:[]};e.g.gain.value=0;e.f.type='lowpass';e.f.frequency.value=500;[0.5,1,1.5,2.01].forEach((k,i)=>{const o=C.createOscillator(),g=C.createGain();o.type=i===3?'square':'sawtooth';g.gain.value=[0.55,0.45,0.2,0.09][i];o.connect(g).connect(e.f);o.start();e.o.push([o,k]);});const am=C.createOscillator(),ag=C.createGain();am.frequency.value=22;ag.gain.value=0.25;const mg=C.createGain();mg.gain.value=0.8;am.connect(ag).connect(mg.gain);am.start();e.f.connect(mg).connect(e.g).connect(sfx);e.am=am;L.eng=e;
  const pu=C.createGain(),po=C.createOscillator(),pf=C.createBiquadFilter(),pm=C.createOscillator(),pg=C.createGain();po.type='sawtooth';po.frequency.value=27;pf.type='lowpass';pf.frequency.value=190;pm.frequency.value=0.9;pg.gain.value=0.35;pu.gain.value=0;const pa=C.createGain();pa.gain.value=0.65;pm.connect(pg).connect(pa.gain);po.connect(pf).connect(pa).connect(pu).connect(sfx);po.start();pm.start();L.purr=pu;
  const cr=C.createOscillator(),cg=C.createGain(),cm=C.createOscillator(),cmg=C.createGain(),cx=C.createGain();cr.frequency.value=4300;cm.type='square';cm.frequency.value=17;cmg.gain.value=0.5;cx.gain.value=0.5;cm.connect(cmg).connect(cx.gain);cg.gain.value=0;cr.connect(cx).connect(cg).connect(sfx);cr.start();cm.start();L.crick=cg;
}
let rpm=0;
export function updateLoops(dt:number,s:{rain:number,sea:number,wind:number,city:number,night:number,inside:number,eng:any,skid:number,purr:number,speed:number,fire:number}){
  if(!C||C.state!=='running')return;const T=C.currentTime,k=0.12,set=(p:AudioParam,v:number)=>p.setTargetAtTime(v,T,k);const o=1-s.inside*0.75;
  set(L.rain.g.gain,s.rain*0.2*o);set(L.rain.b.frequency,s.inside>0.5?500:1500);set(L.wave.g.gain,s.sea*(0.14+0.08*Math.sin(T*0.55))*o);set(L.wind.g.gain,(s.wind*0.09+clamp01(s.speed/40)*0.2)*o);set(L.wind.b.frequency,300+s.speed*14);set(L.city.g.gain,s.city*0.16*o);set(L.crick.gain,s.night*0.014*o*(1-s.rain));set(L.skid.g.gain,s.skid*0.24);set(L.skid.b.frequency,850+s.skid*500);set(L.purr.gain,s.purr*0.75);set(L.fire.g.gain,s.fire*0.2);
  const e=L.eng;if(s.eng){const v=s.eng,f=Math.abs(v.f),top=v.d.top,g=Math.min(4,Math.floor(f/top*4.6)),fr=(f/top*4.6-g);const tr=v.boat?0.25+0.75*Math.abs(v.thr)*0.6+f/top*0.4:0.2+(f<0.6?Math.abs(v.thr)*0.35:0.22+0.62*fr)+(v.hb?0.2:0);rpm=damp(rpm,tr,9,dt);const hz=(38+rpm*120)*v.d.snd;for(const [os,m] of e.o)os.frequency.setTargetAtTime(hz*m,T,0.03);e.am.frequency.setTargetAtTime(hz*0.5,T,0.05);set(e.f.frequency,280+rpm*900+Math.max(0,v.thr)*750);set(e.g.gain,0.09+0.1*Math.max(0,v.thr)+rpm*0.05);}else{set(e.g.gain,0);rpm=0;}
}
/* ---------- music ---------- */
interface Sty{ name:string; dj:string; bpm:number; root:number; scale:number[]; prog:number[]; kick:string; snare:string; hat:string; bass:string; wave:OscillatorType; bw:OscillatorType; lead:number; pad:number; arp:number; swing:number; dist?:number; cut:number }
const MIN=[0,2,3,5,7,8,10],MAJ=[0,2,4,5,7,9,11],DOR=[0,2,3,5,7,9,10],PHR=[0,1,4,5,7,8,10];
export const STATIONS:Sty[]=[
 {name:'Neon Purr FM',dj:'DJ Velvet Paws',bpm:104,root:45,scale:MIN,prog:[0,5,2,6],kick:'x...x...x...x...',snare:'....x.......x...',hat:'..x...x...x...x.',bass:'x.xxx.xxx.xxx.xx',wave:'sawtooth',bw:'sawtooth',lead:0.35,pad:0.5,arp:0.8,swing:0,cut:2200},
 {name:'Catnip Club 99',dj:'MC Hammerhead',bpm:125,root:43,scale:DOR,prog:[0,0,3,4],kick:'x...x...x...x...',snare:'....x.......x..x',hat:'..x...x...x...xx',bass:'..xx..x...xx..x.',wave:'square',bw:'square',lead:0.2,pad:0.7,arp:0.35,swing:0.06,cut:2600},
 {name:'Litterbox Lo-Fi',dj:'Sleepy Pete',bpm:76,root:48,scale:MAJ,prog:[1,4,0,5],kick:'x.....x...x.....',snare:'....x.......x...',hat:'x.x.x.x.x.x.x.x.',bass:'x.....x...x...x.',wave:'triangle',bw:'triangle',lead:0.3,pad:0.9,arp:0.1,swing:0.2,cut:1100},
 {name:'Radio Gato Libre',dj:'Tia Bigotes',bpm:98,root:50,scale:PHR,prog:[0,1,0,6],kick:'x..x..x.x..x..x.',snare:'...x..x....x..x.',hat:'x.xxx.xxx.xxx.xx',bass:'x..x..x...x.x...',wave:'triangle',bw:'triangle',lead:0.55,pad:0.35,arp:0.45,swing:0.04,cut:3000},
 {name:'Hiss 666',dj:'Lord Furball',bpm:152,root:40,scale:PHR,prog:[0,0,1,0],kick:'x.xxx.xxx.xxx.xx',snare:'....x.......x...',hat:'x...x...x...x...',bass:'xxxxxxxxxxxxxxxx',wave:'sawtooth',bw:'sawtooth',lead:0.3,pad:0,arp:0,swing:0,dist:1,cut:3000},
];
const SCORE:Record<string,Sty>={
 explore:{name:'',dj:'',bpm:88,root:45,scale:DOR,prog:[0,3,5,4],kick:'x.........x.....',snare:'....x.......x...',hat:'..x...x...x...x.',bass:'x.....x...x.....',wave:'triangle',bw:'triangle',lead:0.18,pad:0.8,arp:0.3,swing:0.12,cut:1500},
 menu:{name:'',dj:'',bpm:96,root:45,scale:MIN,prog:[0,5,2,6],kick:'x.......x.......',snare:'....x.......x...',hat:'..x...x...x...x.',bass:'x..x..x.x..x..x.',wave:'sawtooth',bw:'sawtooth',lead:0.4,pad:0.8,arp:0.7,swing:0,cut:1800},
 chase:{name:'',dj:'',bpm:146,root:42,scale:MIN,prog:[0,0,5,6],kick:'x..x..x.x..x..x.',snare:'....x.......x.xx',hat:'xxxxxxxxxxxxxxxx',bass:'xxx.xxx.xxx.xxxx',wave:'sawtooth',bw:'sawtooth',lead:0.25,pad:0.3,arp:0.8,swing:0,cut:2600},
 combat:{name:'',dj:'',bpm:128,root:40,scale:PHR,prog:[0,1,0,4],kick:'x..xx...x..xx.x.',snare:'....x..x....x..x',hat:'x.xxx.xxx.xxx.xx',bass:'x..xx.x.x..xx.xx',wave:'square',bw:'sawtooth',lead:0.2,pad:0.35,arp:0.4,swing:0,cut:2200},
 stealth:{name:'',dj:'',bpm:92,root:43,scale:PHR,prog:[0,0,1,0],kick:'x...............',snare:'............x...',hat:'....x.......x..x',bass:'x..x....x.x.....',wave:'triangle',bw:'triangle',lead:0.14,pad:0.4,arp:0.15,swing:0.14,cut:900}};
export const radio={station:0,on:false};let cur:Sty=null,nextT=0,step=0,bar=0,mel:number[]=[],mg:GainNode=null,ds:WaveShaperNode=null,rr=rng(9),beatT:number[]=[];
export const music={mood:'menu',vol:1};
function mix(){return radio.on?OPT.radio:OPT.music;}
const hz=(n:number)=>440*Math.pow(2,(n-69)/12);
function note(f:number,t:number,d:number,v:number,w:OscillatorType,cut:number,dst:AudioNode,det=0,a=0.01){const o=C.createOscillator(),g=C.createGain(),l=C.createBiquadFilter();o.type=w;o.frequency.value=f;o.detune.value=det;l.type='lowpass';l.frequency.setValueAtTime(cut,t);l.frequency.exponentialRampToValueAtTime(Math.max(120,cut*0.35),t+d);env(g.gain,t,a,v,d);o.connect(l).connect(g).connect(dst);o.start(t);o.stop(t+d+a+0.03);}
function drum(k:string,t:number,v:number,dst:AudioNode){if(k==='k'){const o=C.createOscillator(),g=C.createGain();o.frequency.setValueAtTime(150,t);o.frequency.exponentialRampToValueAtTime(42,t+0.11);env(g.gain,t,0.002,v,0.2);o.connect(g).connect(dst);o.start(t);o.stop(t+0.25);return;}
  const s=C.createBufferSource(),f=C.createBiquadFilter(),g=C.createGain();s.buffer=noise;f.type=k==='h'?'highpass':'bandpass';f.frequency.value=k==='h'?7600:1900;f.Q.value=0.8;env(g.gain,t,0.002,v,k==='h'?0.045:0.15);s.connect(f).connect(g).connect(dst);s.start(t,Math.random());s.stop(t+0.22);}
export function updateMusic(dt:number){
  if(!C||C.state!=='running')return;const st=radio.on?STATIONS[radio.station]:SCORE[music.mood]||SCORE.explore;mus.gain.setTargetAtTime(mix()*music.vol,C.currentTime,0.25);
  if(st!==cur){cur=st;if(mg){const o=mg;o.gain.setTargetAtTime(0,C.currentTime,0.25);setTimeout(()=>o.disconnect(),1800);}mg=C.createGain();mg.gain.value=0;mg.gain.setTargetAtTime(1,C.currentTime,0.35);if(st.dist){ds=C.createWaveShaper();const c=new Float32Array(256);for(let i=0;i<256;i++){const x=i/128-1;c[i]=Math.tanh(x*7)*0.5;}ds.curve=c;mg.connect(ds).connect(mus);}else{mg.connect(mus);const sd=C.createGain();sd.gain.value=0.35;mg.connect(sd).connect(verb);}
    nextT=C.currentTime+0.1;step=0;bar=0;rr=rng(Math.floor(Math.random()*999));mel=[];}
  const sp=60/st.bpm/4;while(nextT<C.currentTime+0.16){
    if(step===0&&bar%4===0){mel=Array.from({length:16},(_,i)=>rr()<st.lead*(i%4===0?1.4:0.8)?rr.i(0,6)+(rr()<0.3?7:0):-1);}
    const t=nextT+(step%2?st.swing*sp:0),dg=st.prog[bar%st.prog.length],N=(k:number)=>st.root+st.scale[((k%7)+7)%7]+12*Math.floor(k/7),x=(p:string)=>p[step]==='x';const full=bar%16>=4||radio.on||music.mood==='chase'||music.mood==='combat';
    if(x(st.kick)&&(full||step===0)){drum('k',t,0.5,mg);beatT.push(t);}if(x(st.snare)&&full)drum('s',t,0.26,mg);if(x(st.hat))drum('h',t,step%4===2?0.1:0.055,mg);
    if(x(st.bass))note(hz(N(dg)-12+(rr()<0.12?12:0)),t,sp*1.6,0.24,st.bw,st.cut*0.35+160,mg);
    if(step===0&&st.pad){for(const k of [0,2,4,6])note(hz(N(dg+k)+12),t,sp*15,0.034*st.pad,st.wave,st.cut*0.6,mg,(k-3)*3,0.25);}
    if(st.arp&&rr()<st.arp&&bar%8>1)note(hz(N(dg+[0,2,4,7][step%4])+24),t,sp*1.3,0.036,st.wave,st.cut,mg,5);
    const m=mel[step];if(m>=0&&bar%8>=4)note(hz(N(m)+24),t,sp*2.6,0.07,st.wave,st.cut*1.3,mg,0,0.02);
    if(st.dist&&step%2===0)note(hz(N(dg)+(step%8===6?1:0)),t,sp*1.7,0.16,'sawtooth',1800,mg);
    nextT+=sp;step=(step+1)%16;if(step===0)bar++;}
  while(beatT.length&&beatT[0]<=C.currentTime){beatT.shift();U.uBeat.value=1;}U.uBeat.value=Math.max(0,U.uBeat.value-dt*3.4);
}
export const beatClock=()=>C?C.currentTime:performance.now()/1000;
export const setDuck=(v:number)=>{if(C)duck.gain.setTargetAtTime(v,C.currentTime,0.2);};
export const suspend=(b:boolean)=>{if(C)b?C.suspend():C.resume();};
bus.on('thunder',()=>snd.thunder());

/** Peak and RMS of what is reaching the speakers; used by the automated checks. */
let an:AnalyserNode=null;export function probe(){if(!C)return null;if(!an){an=C.createAnalyser();an.fftSize=8192;master.connect(an);}const b=new Float32Array(an.fftSize);an.getFloatTimeDomainData(b);let m=0,q=0;for(const v of b){m=Math.max(m,Math.abs(v));q+=v*v;}return{state:C.state,peak:+m.toFixed(3),rms:+Math.sqrt(q/b.length).toFixed(4)};}
