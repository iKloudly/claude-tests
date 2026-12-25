// GPU cost by feature: times full frames with a sync readback while toggling one thing at a time.
import {game} from './h.mjs';const t=await game({w:1600,h:900});const {ev,wait,log}=t;
await ev(()=>{Object.assign(g.OPT,g.PRESET.high,{preset:'high',adapt:false,res:1});g.apply();g.at(g.X[9]+9,g.Z[6]+30,Math.PI);g.env.hour=15;g.setWeather('clear',true);});await wait(3000);
const time=(n=14)=>ev(n=>{g.OPT.fps=0.0001;const gl=g.r.getContext(),b=new Uint8Array(4);for(let i=0;i<4;i++)g.render(0.016);gl.readPixels(0,0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,b);const s=performance.now();for(let i=0;i<n;i++){g.render(0.016);gl.readPixels(0,0,1,1,gl.RGBA,gl.UNSIGNED_BYTE,b);}return +((performance.now()-s)/n).toFixed(1);},n);
log('renderer',await ev(()=>{const gl=g.r.getContext(),e=gl.getExtension('WEBGL_debug_renderer_info');return gl.getParameter(e.UNMASKED_RENDERER_WEBGL)+' dt:'+!!gl.getExtension('EXT_disjoint_timer_query_webgl2');}));
log('base 1600x900',await time());
const T=async(n,on,off)=>{await ev(on);const a=await time();await ev(off);log(n,a);};
await T('no bloom',()=>{g.post.bloom=false;},()=>{g.post.bloom=true;});
await T('no ao',()=>{g.post.ao=false;},()=>{g.post.ao=true;});
await T('no grass',()=>{g.OPT.grass=0;g.apply();},()=>{g.OPT.grass=2;g.apply();});
await T('scale .7',()=>{g.OPT.scale=.7;},()=>{g.OPT.scale=1;});
await T('scale .1 (vertex cost)',()=>{g.OPT.scale=.1;},()=>{g.OPT.scale=1;});
const hide=async(n,f)=>{await ev(`window._h=[];(${f})().forEach(o=>{if(o&&o.visible){_h.push(o);o.layers.mask=0;}})`);const a=await time();await ev(()=>_h.forEach(o=>o.layers.mask=5));log('without '+n,a);};
await hide('player','()=>{const a=[];g.W.p.a.root.traverse(o=>o.isMesh&&a.push(o));return a;}');
await hide('fur shell','()=>[g.W.p.a.shell]');
await hide('npcs','()=>{const a=[];for(const n of g.W.npcs)n.a.root.traverse(o=>o.isMesh&&a.push(o));return a;}');
await hide('vehicles','()=>{const a=[];for(const n of g.vehicles)n.g.traverse(o=>o.isMesh&&a.push(o));return a;}');
const M=(await ev(()=>{const c={};g.scene.traverse(o=>{if(o.isMesh&&o.visible){let k=o.material.isMeshStandardMaterial?'std':o.material.type;const n=(o.geometry.index?o.geometry.index.count:o.geometry.attributes.position?.count||0)/3*(o.isInstancedMesh?o.count:o.geometry.instanceCount<1e9&&o.geometry.isInstancedBufferGeometry?o.geometry.instanceCount:1);const p=o.parent===g.scene?'scene':o.isSkinnedMesh?'skinned':'other';c[p+k]=(c[p+k]||0)+n|0;}});return c;}));log('tris',M,'calls',await ev(()=>[g.perf.calls,g.perf.tris,g.W.npcs.length,g.vehicles.length,g.W.p.a.mesh.geometry.index.count/3,g.W.npcs[0]?.a.mesh.geometry.index.count/3]));
await t.end();
