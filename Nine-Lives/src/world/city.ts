/** Deterministic city generator. Produces draw lists per chunk, colliders, props, signs, lights and points of interest. */
import { rng, Rng, noise2, clamp } from '../core/util';
import { addBox, F, floorAt } from './collide';
import { X, Z, XE, ZE, vE, hE, D, districtAt, base, terrain, roadDist, QUAY, HALF, WATER, CURB, nodeExists, NG } from './terrain';

export interface Solid{ x0:number;y0:number;z0:number;x1:number;y1:number;z1:number; c:number; k:number; em:number; sh:number; seed:number; big:boolean }
export interface Sign{ text:string; c:string; x:number;y:number;z:number; ry:number; w:number;h:number; vert?:boolean }
export interface Prop{ t:string; x:number;y:number;z:number; ry:number; s:number; c:number; on:boolean; box?:any }
export interface Light{ x:number;y:number;z:number;c:number;i:number;r:number;inside?:boolean }
export interface POI{ id:string; type:string; name:string; x:number;y:number;z:number; r?:number; data?:any }
export interface Interior{ id:string; kind:string; name:string; x0:number;z0:number;x1:number;z1:number;y:number;h:number; side:Side; door:{x:number,z:number}; at:(a:number,b:number)=>{x:number,z:number}; W:number; L:number }
export type Side='n'|'s'|'e'|'w';
export interface Chunk{ i:number;j:number;solids:Solid[];glass:Solid[];signs:Sign[]; cx:number; cz:number }
export interface Park{ x:number;z:number;ry:number;type?:string }

export const NC=XE.length-1;
export const chunks:Chunk[]=[];
for(let i=0;i<NC;i++)for(let j=0;j<NC;j++)chunks.push({i,j,solids:[],glass:[],signs:[],cx:(XE[i]+XE[i+1])/2,cz:(ZE[j]+ZE[j+1])/2});
const seg=(A:number[],v:number)=>{for(let i=1;i<A.length;i++)if(v<A[i])return i-1;return A.length-2;};
export const chunkAt=(x:number,z:number)=>chunks[seg(XE,x)*NC+seg(ZE,z)];
export const props:Prop[]=[], lights:Light[]=[], pois:POI[]=[], interiors:Interior[]=[], parking:Park[]=[], sardines:{x:number,y:number,z:number}[]=[], roofs:{x:number,y:number,z:number,w:number,l:number}[]=[], guards:{x:number,y:number,z:number,kind:string}[]=[];
export const landmarks:Record<string,{x:number,y:number,z:number}>={};

type SO={k?:number,em?:number,sh?:number,col?:boolean,f?:number,big?:boolean,glass?:boolean,seed?:number};
let G:Rng=rng(77);
export function solid(x0:number,y0:number,z0:number,x1:number,y1:number,z1:number,c:number,o:SO={}){
  const s:Solid={x0:Math.min(x0,x1),y0,z0:Math.min(z0,z1),x1:Math.max(x0,x1),y1,z1:Math.max(z0,z1),c,k:o.k||0,em:o.em||0,sh:o.sh||0,seed:o.seed??G(),big:!!o.big};
  const ch=chunkAt((x0+x1)/2,(z0+z1)/2);(o.glass?ch.glass:ch.solids).push(s);
  if(o.col!==false)addBox(x0,y0,z0,x1,y1,z1,(o.f||0)|(o.glass?F.GLASS:0),(o.sh>=10?o.sh-9:0) as any);
  return s;
}
export function prop(t:string,x:number,z:number,o:{y?:number,ry?:number,s?:number,c?:number,box?:[number,number],f?:number}={}){
  const y=o.y??terrain(x,z),p:Prop={t,x,y,z,ry:o.ry??0,s:o.s??1,c:o.c??0xffffff,on:true};
  if(o.box)p.box=addBox(x-o.box[0],y,z-o.box[0],x+o.box[0],y+o.box[1],z+o.box[0],o.f||0);
  props.push(p);return p;
}
export const sign=(text:string,c:string,x:number,y:number,z:number,ry:number,w:number,h:number,vert=false)=>{chunkAt(x,z).signs.push({text,c,x,y,z,ry,w,h,vert});if(w*h>8)lights.push({x:x+Math.sin(ry)*2.2,y,z:z+Math.cos(ry)*2.2,c:parseInt(c.slice(1),16),i:26,r:17});};
const poi=(type:string,name:string,x:number,y:number,z:number,o:any={})=>{const p={id:o.id||type+pois.length,type,name,x,y,z,r:o.r||2,data:o.data};pois.push(p);return p;};

export const PAL={ coral:0xff7a66, teal:0x2fb8ac, pink:0xff5c9e, gold:0xffc45a, indigo:0x2c2a5e };
const PASTEL=[0xffb8a3,0xa8e0d4,0xffc9de,0xffe2ac,0xbfd9f2,0xf6efe2,0xd9c4ee,0xffa08c,0x8fd3cb];
const BRICK=[0xb8604a,0xa14f45,0xc98a5e,0xd9a06a,0x8d6a5d,0xb99a7c,0x6f8f8a,0xc46f55,0xcfb291];
const TOWER=[0x5e7f95,0x7a93a3,0xb8a58e,0x46657d,0x8c8fa3,0xc9b9a5,0x3e5a6b,0x9a7f86];
const NEONS=['#ff4f9a','#2ee6d6','#ffc145','#ff6f4f','#a36bff','#5ad1ff'];
const SHOPS_L=['CATNIP & CO','FISH N SIPS','PAWN SHOP','TUNA TOWN','LAUNDROCAT','NOODLE NIP','HAIRBALL BAIL','YARN BARN','MEOWCHANIC','FELINE FINE','CLAW & ORDER','THE LITTER BIT','SCRATCH POST','KIBBLE KING','MOUSE HOUSE'];
const SHOPS_N=['THE FLAMINGO','HOTEL PURRADISE','SEA KITTEN','NINE PALMS','PELICAN INN','THE CORAL PAW','OCEAN MEOW','MIRAGE MEWS','SUNSET CLAW','HISS & TELL','CABANA CAT','THE VELVET PAW'];
const SHOPS_D=['PURRSONAL FINANCE','MEWCHELL LEGAL','CLAWDIA TIMES','PAWSON & SONS','FURTUNE GROUP','WHISKER WIRELESS','COPYCAT PRINT','NEKO TOWER'];

/* ---------- specials: hollow, walk-in buildings ---------- */
interface Spec{ id:string;kind:string;name:string;x0:number;z0:number;x1:number;z1:number;side:Side;h?:number;up?:number;c:number;ic?:number;sign:string;sc:string;door?:number;y?:number }
const SPEC:Spec[]=[
 {id:'safehouse',kind:'home',name:'The Cardboard Penthouse',x0:41,z0:204,x1:55,z1:220,side:'w',up:7,c:0xd98a6a,sign:'PENTHOUSE',sc:'#ffc145'},
 {id:'guns',kind:'guns',name:'Paws & Claws Arms',x0:170,z0:161,x1:186,z1:175,side:'n',up:4,c:0x7a8f6a,sign:'PAWS & CLAWS ARMS',sc:'#ff6f4f'},
 {id:'garage',kind:'garage',name:'Nine Lives Auto Body',x0:60,z0:271,x1:80,z1:289,side:'n',up:0,h:5.4,c:0x3f8f8a,sign:'NINE LIVES AUTO BODY',sc:'#2ee6d6',door:6.4},
 {id:'diner',kind:'diner',name:'The Milk Bar',x0:200,z0:124,x1:220,z1:139,side:'s',up:0,c:0xffb8c9,sign:'THE MILK BAR',sc:'#ff4f9a'},
 {id:'bank',kind:'bank',name:'First Fidelity Fur',x0:58,z0:1,x1:94,z1:29,side:'s',h:7.5,up:26,c:0xd8cbb2,sign:'FIRST FIDELITY FUR',sc:'#ffc145',door:4},
 {id:'vet',kind:'vet',name:'St. Whiskers Veterinary',x0:-46,z0:8,x1:-22,z1:29,side:'s',up:14,c:0xe8f1f0,sign:'ST. WHISKERS VET',sc:'#ff6f6f'},
 {id:'police',kind:'police',name:'Port Clawdia PD',x0:172,z0:-213,x1:200,z1:-191,side:'s',up:12,c:0x6f86a6,sign:'PORT CLAWDIA PD',sc:'#5ad1ff',door:3.4},
 {id:'clothes',kind:'clothes',name:'Haute Cat-ure',x0:371,z0:-32,x1:387,z1:-14,side:'w',up:8,c:0xf7d7e4,sign:'HAUTE CAT-URE',sc:'#ff4f9a'},
 {id:'club',kind:'club',name:'Club Catatonia',x0:543,z0:-142,x1:569,z1:-112,side:'e',h:6.5,up:5,c:0x3c2d63,sign:'CLUB CATATONIA',sc:'#ff4f9a',door:3},
 {id:'arcade',kind:'arcade',name:'Nine Bit Arcade',x0:551,z0:80,x1:569,z1:98,side:'e',up:8,c:0x4b3f8a,sign:'NINE BIT ARCADE',sc:'#a36bff'},
 {id:'hotel',kind:'hotel',name:'Hotel Purradise',x0:543,z0:-254,x1:569,z1:-228,side:'e',h:5.5,up:34,c:0xffc9de,sign:'HOTEL PURRADISE',sc:'#2ee6d6',door:3.2},
 {id:'warehouse',kind:'warehouse',name:'Syndicate Warehouse',x0:160,z0:491,x1:192,z1:517,side:'n',h:9,up:0,c:0x8f7f6f,sign:'TOTALLY LEGAL STORAGE',sc:'#ffc145',door:6},
 {id:'mansion',kind:'mansion',name:'Villa Persiana',x0:-376,z0:-262,x1:-346,z1:-238,side:'s',h:5.5,up:4.5,c:0xf6efe2,sign:'',sc:'#ffc145',door:3},
 {id:'shack',kind:'shack',name:'The Drowned Rat',x0:-409,z0:276,x1:-397,z1:287,side:'n',h:3.6,up:0,c:0x8a6b4d,sign:'THE DROWNED RAT',sc:'#ff6f4f'},
];
const overlapsSpec=(x0:number,z0:number,x1:number,z1:number,m=2.5)=>SPEC.some(s=>x0<s.x1+m&&x1>s.x0-m&&z0<s.z1+m&&z1>s.z0-m);

function hollow(s:Spec){
  const y=(s.y??terrain((s.x0+s.x1)/2,(s.z0+s.z1)/2))+0.04, H=s.h||4.4, T=0.3, top=y+H;
  const horiz=s.side==='n'||s.side==='s', W=horiz?s.x1-s.x0:s.z1-s.z0, L=horiz?s.z1-s.z0:s.x1-s.x0;
  const at=(a:number,b:number)=>s.side==='s'?{x:(s.x0+s.x1)/2+a,z:s.z1-b}:s.side==='n'?{x:(s.x0+s.x1)/2-a,z:s.z0+b}:s.side==='e'?{x:s.x1-b,z:(s.z0+s.z1)/2-a}:{x:s.x0+b,z:(s.z0+s.z1)/2+a};
  const fb=(a0:number,y0:number,b0:number,a1:number,y1:number,b1:number,c:number,o:SO={})=>{const p=at(a0,b0),q=at(a1,b1);return solid(p.x,y+y0,p.z,q.x,y+y1,q.z,c,o);};
  const door=s.door||2.4, dh=Math.min(3.4,H-0.8), I=F.INTERIOR, ic=s.ic||s.c;
  const it:Interior={id:s.id,kind:s.kind,name:s.name,x0:s.x0,z0:s.z0,x1:s.x1,z1:s.z1,y,h:H,side:s.side,door:at(0,-1.5),at,W,L};
  interiors.push(it);landmarks[s.id]={...at(0,-2),y} as any;
  solid(s.x0,y-3,s.z0,s.x1,y,s.z1,FLOOR[s.kind]||0xb08a62,{k:s.kind==='club'?9:8});
  fb(-W/2,0,L-T,W/2,H,L,ic); fb(-W/2,0,0,-W/2+T,H,L,ic); fb(W/2-T,0,0,W/2,H,L,ic);
  // Front: door gap with glazed shopfront either side
  fb(-door/2,dh,0,door/2,H,T,s.c);
  for(const g of [-1,1]){const a0=g<0?-W/2:door/2,a1=g<0?-door/2:W/2;
    if(s.kind==='warehouse'||s.kind==='bank'&&false){fb(a0,0,0,a1,H,T,s.c);continue;}
    fb(a0,0,0,a1,0.8,T,s.c); fb(a0,3,0,a1,H,T,s.c); fb(g<0?a0:a1-0.6,0.8,0,g<0?a0+0.6:a1,3,T,s.c); fb(g<0?a1-0.35:a0,0.8,0,g<0?a1:a0+0.35,3,T,s.c);
    fb(g<0?a0+0.6:a0+0.35,0.8,0.1,g<0?a1-0.35:a1-0.6,3,0.18,0x9fd8e0,{glass:true});}
  solid(s.x0,top,s.z0,s.x1,top+0.3,s.z1,s.c,{big:true});
  if(s.up){const uy=top+0.3;solid(s.x0,uy,s.z0,s.x1,uy+s.up,s.z1,s.c,{k:s.kind==='bank'?2:s.kind==='hotel'?3:1,big:true});roofTrim(s.x0,s.z0,s.x1,s.z1,uy+s.up,s.c);}
  else roofTrim(s.x0,s.z0,s.x1,s.z1,top+0.3,s.c);
  // Awning / marquee and sign
  const f=at(0,-0.15),ry=s.side==='s'?0:s.side==='n'?Math.PI:s.side==='e'?Math.PI/2:-Math.PI/2;
  if(s.kind!=='mansion'){fb(-door/2-0.8,dh+0.15,-1.7,door/2+0.8,dh+0.35,0,parseInt(s.sc.slice(1),16),{em:0.25,f:F.BOUNCE});
    sign(s.sign,s.sc,f.x,top+(s.up?1.1:0.55)+0.1,f.z,ry,Math.min(W-1,Math.max(6,s.sign.length*0.62)),1.5);}
  // Ceiling light panels
  const nl=s.kind==='club'?0:Math.max(1,Math.round(L/9));
  for(let k=0;k<nl;k++){const b=(k+0.5)*L/nl;fb(-1.6,H-0.08,b-0.35,1.6,H-0.01,b+0.35,0xfff1d6,{em:1.3,col:false});const p=at(0,b);lights.push({x:p.x,y:y+H-0.9,z:p.z,c:s.kind==='mansion'||s.kind==='home'||s.kind==='shack'?0xffd9a0:0xfff0dc,i:40,r:Math.max(W,L)*1.1,inside:true});}
  furnish(it,fb);
}
const FLOOR:Record<string,number>={garage:0x6f7680,warehouse:0x77736c,bank:0xd9cfc0,vet:0xcfe0df,police:0x8c97a6,club:0x2a2347,arcade:0x35306b,diner:0xf0e6e0,hotel:0xe9d8c6,mansion:0xc9a67a,home:0xa9794f,clothes:0xf0e0e6,guns:0x7d6a55,shack:0x6f543b};

function furnish(it:Interior,fb:(a0:number,y0:number,b0:number,a1:number,y1:number,b1:number,c:number,o?:SO)=>Solid){
  const {W,L,y,at,kind}=it, w=W/2-0.35;
  const P=(t:string,a:number,b:number,h=0,o:any={})=>{const p=at(a,b);return prop(t,p.x,p.z,{y:y+h,ry:G()*6,...o});};
  const I=(type:string,name:string,a:number,b:number,o:any={})=>{const p=at(a,b);return poi(type,name,p.x,y,p.z,{id:it.id+'_'+type,...o});};
  const counter=(a0:number,b0:number,a1:number,b1:number,c=0x8a5a3c,h=1.05)=>{fb(a0,0,b0,a1,h-0.08,b1,c);fb(a0-0.08,h-0.08,b0-0.08,a1+0.08,h,b1+0.08,0xf2e6d2);};
  const sofa=(a:number,b:number,l:number,c:number,back=1)=>{fb(a-l/2,0,b-0.5,a+l/2,0.5,b+0.5,c,{f:F.SOFT});fb(a-l/2,0.5,b+0.3*back,a+l/2,1.05,b+0.5*back,c,{f:F.SOFT});I('scratch','Scratch sofa',a,b-0.9*back,{id:'scr'+pois.length,data:{v:350}});};
  const shelf=(a0:number,b0:number,a1:number,b1:number,n:number,items:string,c=0x6b4a34)=>{for(let k=0;k<n;k++){const yy=0.5+k*0.62;fb(a0,yy,b0,a1,yy+0.07,b1,c,{f:F.THIN});const len=Math.max(Math.abs(a1-a0),Math.abs(b1-b0)),m=Math.floor(len/0.62),al=Math.abs(a1-a0)>Math.abs(b1-b0);for(let q=0;q<m;q++)if(G()<0.72)P(items,al?a0+0.35+q*0.62:(a0+a1)/2,al?(b0+b1)/2:b0+0.35+q*0.62,yy+0.07);}};
  const rug=(a0:number,b0:number,a1:number,b1:number,c:number)=>fb(a0,0.0,b0,a1,0.03,b1,c,{col:false});
  switch(kind){
  case 'home':
    rug(-2.5,5,2.5,10,0xc75b6a);
    fb(-w,0,L-4,-w+3.4,0.55,L-0.4,0xc9b08a,{f:F.SOFT});fb(-w+0.2,0.55,L-3.8,-w+3.2,0.75,L-0.6,0x4fa3a0,{f:F.SOFT});I('bed','Nap (save)',-w+3.9,L-2.2,{r:2.4});
    counter(w-1.2,3,w,9);P('mug',w-0.6,4);P('plant',w-0.6,5.4,1.05);P('vase',w-0.6,7,1.05);P('bottle',w-0.5,8.3,1.05);P('mug',w-0.6,4.6,1.05);
    sofa(0,9.4,3.2,0xd1603d);fb(-1,0,6.6,1,0.5,7.6,0x7a5338);P('laptop',0,7.1,0.5);P('mug',0.7,7.2,0.5);
    P('box',-w+1,4);P('box',-w+1.4,5.5,0,{s:1.3});P('box',w-0.8,L-1.5,0,{s:1.4});I('wardrobe','Wardrobe',w-0.9,L-3.4);fb(w-0.6,0,L-4.4,w,2.4,L-2.4,0x5e3b28);
    shelf(-w,1.6,-w+0.4,3.6,3,'book');break;
  case 'guns':
    counter(-w+1.5,8.2,w-1.5,9.2,0x4d3b2c);I('shop','Buy weapons',0,7.4,{data:'guns',r:2.6});P('keeper',0,10.6,0,{c:1});
    shelf(-w,3,-w+0.45,11,4,'ammo');shelf(w-0.45,3,w,11,4,'ammo');P('laptop',2.6,8.7,1.05);P('mug',-2.4,8.6,1.05);
    fb(-3,1.8,L-0.5,3,3.4,L-0.35,0x3a2d22);for(let k=0;k<4;k++)fb(-2.5+k*1.4,2.1+0.3*(k%2),L-0.6,-1.5+k*1.4,2.3+0.3*(k%2),L-0.45,0xd8a13a,{col:false,em:0.15});break;
  case 'garage':
    I('garage','Repair & respray ($150)',0,8,{r:4.5});fb(-3.4,0,5,-3,0.12,12,0xffc145,{col:false,em:.2});fb(3,0,5,3.4,0.12,12,0xffc145,{col:false,em:.2});
    shelf(-w,3,-w+0.5,14,4,'can');fb(w-1.4,0,3,w,1,10,0xb23a3a);P('can',w-0.7,4,1);P('can',w-0.7,5.2,1);P('bottle',w-0.7,6.6,1);P('tire',-w+2,L-2);P('tire',-w+3.2,L-1.6);P('tire',w-2,L-2);P('barrel',w-1,L-4);P('barrel',w-1.2,L-5.4);
    I('dealer','Buy a vehicle',w-2.2,11,{r:2.4});P('keeper',w-0.8,11.6,0,{c:2});break;
  case 'diner':
    counter(-w+1,9.6,w-3,10.6,0x2fb8ac);I('eat','Order a milkshake ($12)',0,8.8,{r:2.6});P('keeper',0,12,0,{c:0});
    for(let k=0;k<7;k++)fb(-6+k*1.7-0.25,0,8.4,-6+k*1.7+0.25,0.7,8.9,0xff5c7a);
    for(let k=-1;k<=1;k++){const a=k*5.6;fb(a-1.1,0.7,2.6,a+1.1,0.8,4,0xf6efe2);fb(a-0.1,0,3.2,a+0.1,0.7,3.4,0x999999);fb(a-1.1,0,1.6,a+1.1,0.5,2.2,0xe0455e,{f:F.SOFT});fb(a-1.1,0,4.4,a+1.1,0.5,5,0xe0455e,{f:F.SOFT});P('mug',a-0.5,3.2,0.8);P('mug',a+0.4,3.5,0.8);P('plate',a,3,0.8);}
    for(let k=0;k<6;k++)P('mug',-6+k*1.9,10.1,1.05);P('bottle',4,10.1,1.05);fb(w-1.8,0,L-3,w-0.2,2,L-1.6,0xff9a3d,{em:0.5});break;
  case 'bank':
    rug(-2,1,2,16,0xa33a4a);
    for(const s of [-1,1])for(let k=0;k<3;k++)fb(s*11-0.5,0,4+k*6-0.5,s*11+0.5,it.h,4+k*6+0.5,0xefe6d4);
    counter(-13,16.4,13,17.6,0x6d4630,1.15);for(let k=0;k<5;k++){fb(-11+k*5.2,1.15,16.9,-8+k*5.2,2.3,17,0x9fd8e0,{glass:true});P('laptop',-12+k*5.2,17.1,1.15);P('keeper',-9.5+k*5.2,18.8,0,{c:3+k%3});}
    I('rob','Rob the tellers',0,15.4,{r:3,data:{v:1800,cd:600}});
    fb(-w,0,21.2,-3,it.h,21.6,0xcfc2a8);fb(3,0,21.2,w,it.h,21.6,0xcfc2a8);fb(-3,3.4,21.2,3,it.h,21.6,0xcfc2a8);
    { const d=fb(-3,0,21.2,3,3.4,21.6,0x9aa4ad,{k:4});landmarks['vaultdoor']={...at(0,20.6),y} as any;(it as any).vault={solid:d,p:at(0,21.4)}; }
    for(let k=0;k<6;k++)for(let q=0;q<3;q++)P('goldbar',-6+k*2.4,L-1.6,0.6+q*0.0,{y:y+0.62+q*0.16});fb(-7.5,0,L-2.2,7.5,0.6,L-1,0x555b66);
    // Vent crawl from the side wall into the vault
    P('plant',-14,2,0,{s:1.8});P('plant',14,2,0,{s:1.8});sofa(-14.5,9,3,0x355a6b);sofa(14.5,9,3,0x355a6b);break;
  case 'vet':
    counter(-4,9,4,10,0x5aa9a4);I('heal','Check-up ($50)',0,8.2,{r:2.6});P('keeper',0,11,0,{c:6});P('laptop',2,9.5,1.05);P('plant',-3.4,9.5,1.05);
    for(let k=0;k<4;k++){fb(-w,0,2+k*2.2,-w+0.9,0.5,3.6+k*2.2,0x7fd0c9,{f:F.SOFT});fb(w-2.4,0,2+k*3.8,w,0.7,3.6+k*3.8,0xf4f8f8,{f:F.SOFT});}P('box',4.5,L-2);P('bottle',-1,9.5,1.05);break;
  case 'police':
    counter(-6,10,6,11,0x3d5273);P('keeper',0,12.4,0,{c:7});for(let k=0;k<4;k++){fb(-10+k*5.8,0,14,-8+k*5.8,0.8,15.4,0x7a5338);P('laptop',-9+k*5.8,14.7,0.8);P('mug',-8.4+k*5.8,14.4,0.8);}
    I('bribe','Bribe the desk sergeant',0,9.2,{r:2.6});P('box',11,2.4);break;
  case 'clothes':
    counter(-3,L-4,3,L-3,0xc7739a);I('shop','Try on outfits',0,L-5,{data:'clothes',r:2.6});P('keeper',0,L-1.8,0,{c:8});
    for(const s of [-1,1])for(let k=0;k<3;k++){fb(s*4.6-1,1.35,3+k*3.2,s*4.6+1,1.42,3.1+k*3.2,0xc0c4cc,{col:false});for(let q=0;q<5;q++)fb(s*4.6-0.85+q*0.38,0.5,2.85+k*3.2,s*4.6-0.62+q*0.38,1.36,3.25+k*3.2,G.pick(PASTEL),{col:false});}
    fb(-w,0.2,L-3,-w+0.1,2.8,L-1,0xbfe6ee,{em:0.1});P('vase',2.4,L-3.5,1.05);P('plant',-2.4,L-3.5,1.05);break;
  case 'club':{
    fb(-7,0,L-6,7,0.7,L-0.6,0x1d1836);counter(-3,L-4.4,3,L-3.4,0xff4f9a,1.75);P('laptop',0,L-3.9,1.75);P('keeper',0,L-2.2,0.7,{c:9});
    I('rhythm','Take the decks (rhythm game)',0,L-7,{r:3,data:'club'});I('dance','Dance floor',0,L/2-1,{r:5});
    fb(-5,0,6,5,0.06,18,0x3b2f7a,{k:9,em:0.6,col:false});
    counter(-w,8,-w+1.2,20,0x7a3cff);for(let k=0;k<6;k++)P('bottle',-w+0.6,9+k*1.8,1.05);P('keeper',-w-0.0+2.4,14,0,{c:5});
    for(const s of [-1,1]){fb(s*6.2-0.6,0.7,L-3,s*6.2+0.6,3.6,L-1.4,0x14121f);fb(s*6.2-0.4,1,L-3.05,s*6.2+0.4,2,L-3,0x443a66,{col:false});}
    for(let k=0;k<3;k++)sofa(w-1.6,8+k*4.4,2.4,0xff4f9a);
    for(let k=0;k<4;k++){const p=at((k%2?1:-1)*3.4,8+Math.floor(k/2)*8);lights.push({x:p.x,y:y+5,z:p.z,c:[0xff2f8f,0x22e6ff,0xa04bff,0xffc145][k],i:70,r:16,inside:true});}
    fb(-w,5.2,2,w,5.3,2.2,0xff4f9a,{em:3,col:false});fb(-w,5.2,L-7,w,5.3,L-6.8,0x2ee6d6,{em:3,col:false});break;}
  case 'arcade':
    for(let k=0;k<5;k++)for(const s of [-1,1]){fb(s*w-(s>0?1:0),0,2.4+k*2.6,s*w+(s>0?0:1),2.1,3.9+k*2.6,G.pick([0xff4f9a,0x2fb8ac,0xffc145,0x7a4bff]));const a=s*(w-1.02);fb(a-0.03,1.1,2.6+k*2.6,a+0.03,1.8,3.7+k*2.6,G.pick([0x5affea,0xff8ac0,0xffe08a]),{em:1.4,col:false});}
    I('rhythm','Play Purr Hero',0,6,{r:3,data:'arcade'});counter(-2.5,L-3,2.5,L-2,0xa36bff);P('keeper',0,L-1.2,0,{c:4});P('mug',1,L-2.5,1.05);break;
  case 'hotel':
    counter(-4,L-6,4,L-5,0x2fb8ac);P('keeper',0,L-3.6,0,{c:3});P('vase',-2,L-5.5,1.05);P('laptop',1,L-5.5,1.05);P('vase',3,L-5.5,1.05);rug(-2,1,2,L-7,0xff8f80);
    sofa(-8,7,3,0xffc145);sofa(8,7,3,0xffc145);sofa(-8,14,3,0x2fb8ac);sofa(8,14,3,0x2fb8ac);for(const s of [-1,1])for(let k=0;k<3;k++)P('plant',s*4,3+k*6,0,{s:2});
    I('property','Suite 9 (safehouse)',5.5,L-6.8,{r:2.4,data:'suite'});break;
  case 'warehouse':
    for(let k=0;k<4;k++)for(let q=0;q<2;q++){if(k===1&&q===0)continue;const a=-11+k*7,b=6+q*10;fb(a-1.6,0,b-1.6,a+1.6,2.4,b+1.6,G.pick(BRICK),{k:4});if(G()<0.6)fb(a-1.2,2.4,b-1.2,a+1,4.2,b+1,G.pick(PASTEL),{k:4});}
    for(let k=0;k<9;k++)P('crate',G.r(-13,13),G.r(3,L-3));P('barrel',-13,3);P('barrel',-12,4);for(let k=0;k<3;k++)P('box',6+k*1.3,3);
    fb(-w,4.4,L-3,w,4.6,L-0.4,0x565b63,{f:F.THIN});fb(w-3.6,0,L-9,w-0.8,4.6,L-3,0x565b63,{sh:sideRamp(it.side)});break;
  case 'mansion':
    rug(-4,3,4,13,0x7a2f52);sofa(-6,8,3.6,0xf6efe2);sofa(6,8,3.6,0xf6efe2);fb(-1.5,0,7,1.5,0.5,9,0x5e3b28);P('vase',0,8,0.5);P('laptop',1,8,0.5);
    counter(-4,L-3,4,L-2,0x3b2f2a);for(let k=0;k<5;k++)P('vase',-3.4+k*1.7,L-2.5,1.05);for(const s of [-1,1])for(let k=0;k<4;k++){fb(s*(w-1)-0.4,0,3+k*5-0.4,s*(w-1)+0.4,1.1,3+k*5+0.4,0xefe6d4);P('vase',s*(w-1),3+k*5,1.1,{s:1.4});}
    P('bust',-9,L-3,0,{s:1.4});P('bust',9,L-3,0,{s:1.4});I('safe','Crack the safe',0,L-3.6,{data:{v:2500,cd:1200}});break;
  case 'shack':
    counter(-3,7.5,3,8.4,0x5e452f);P('keeper',0,9.4,0,{c:10});for(let k=0;k<4;k++)P('bottle',-2.2+k*1.4,8,1.05);P('barrel',-w+0.6,4);P('crate',w-0.8,4);P('box',w-1,6);I('eat','Swamp gumbo ($8)',0,6.7);break;
  }
}
const sideRamp=(s:Side)=>s==='n'?12:s==='s'?13:s==='w'?10:11; // rise away from the door

/* ---------- generic building pieces ---------- */
function roofTrim(x0:number,z0:number,x1:number,z1:number,y:number,c:number){
  const t=0.35,h=0.5,o={col:false} as SO;
  solid(x0-0.1,y,z0-0.1,x1+0.1,y+h,z0+t,c,o);solid(x0-0.1,y,z1-t,x1+0.1,y+h,z1+0.1,c,o);solid(x0-0.1,y,z0,x0+t,y+h,z1,c,o);solid(x1-t,y,z0,x1+0.1,y+h,z1,c,o);
  roofs.push({x:(x0+x1)/2,y,z:(z0+z1)/2,w:x1-x0,l:z1-z0});
}
function roofClutter(x0:number,z0:number,x1:number,z1:number,y:number,n:number){
  for(let k=0;k<n;k++){const x=G.r(x0+2,x1-2),z=G.r(z0+2,z1-2),t=G();
    if(t<0.5){const w=G.r(0.7,1.4);solid(x-w,y,z-w*0.7,x+w,y+G.r(0.8,1.5),z+w*0.7,0xa9b0b5,{k:4});}
    else if(t<0.7)prop('tank',x,z,{y,box:[1.1,3.4]});
    else if(t<0.85)solid(x-0.05,y,z-0.05,x+0.05,y+G.r(3,7),z+0.05,0x55595f,{col:false});
    else prop('dish',x,z,{y,ry:G()*6});}
}
function pipe(x:number,z:number,y0:number,y1:number,nx:number,nz:number){const r=0.11;solid(x+nx*0.02-r,y0,z+nz*0.02-r,x+nx*0.2+r*Math.abs(nz),y1,z+nz*0.2+r*Math.abs(nx),0x4c5a5e,{f:F.PIPE});}
function tower(x0:number,z0:number,x1:number,z1:number,h:number,c:number,k:number,name=''){
  const y=terrain((x0+x1)/2,(z0+z1)/2),pod=G.r(5,9);
  solid(x0,y-0.5,z0,x1,y+pod,z1,G.pick([0xcfc4b4,0x8f9aa0,0xb9a792]),{k:5,big:true});
  solid(x0-0.3,y+pod-0.5,z0-0.3,x1+0.3,y+pod,z1+0.3,0xe8dfd0,{col:false});
  let a=x0+1.5,b=z0+1.5,cc=x1-1.5,d=z1-1.5,yy=y+pod;const n=h>60?3:h>32?2:1;const fr=n===3?[0.6,0.28,0.12]:n===2?[0.72,0.28]:[1];
  for(let q=0;q<n;q++){const hh=(h-pod)*fr[q];solid(a,yy,b,cc,yy+hh,d,c,{k,big:true});yy+=hh;
    solid(a-0.25,yy-0.6,b-0.25,cc+0.25,yy+0.3,d+0.25,0xdcd2c4,{col:false});
    if(q===n-1){roofs.push({x:(a+cc)/2,y:yy,z:(b+d)/2,w:cc-a,l:d-b});roofClutter(a,b,cc,d,yy,3);if(h>70){const mx=(a+cc)/2,mz=(b+d)/2;solid(mx-0.25,yy,mz-0.25,mx+0.25,yy+16,mz+0.25,0xcccccc,{big:true,col:false});solid(mx-0.4,yy+16,mz-0.4,mx+0.4,yy+16.8,mz+0.4,0xff3030,{em:4,col:false});}}
    const s=Math.min(cc-a,d-b)*0.14;a+=s;b+=s;cc-=s;d-=s;}
  if(name){const south=G()<0.5;sign(name,G.pick(NEONS),(x0+x1)/2,y+pod-1.7,south?z1+0.2:z0-0.2,south?0:Math.PI,Math.min(x1-x0-2,name.length*0.62),1.4);}
}
function lowrise(x0:number,z0:number,x1:number,z1:number,h:number,c:number,face:Side[],shop:string){
  const y=terrain((x0+x1)/2,(z0+z1)/2);
  solid(x0,y-0.5,z0,x1,y+3.6,z1,c,{k:face.length?5:1,big:true});solid(x0,y+3.6,z0,x1,y+h,z1,c,{k:1,big:true});
  solid(x0-0.15,y+3.5,z0-0.15,x1+0.15,y+3.75,z1+0.15,0xe9dcc6,{col:false});
  roofTrim(x0,z0,x1,z1,y+h,G.pick([0xe9dcc6,c,0x8a7a6a]));roofClutter(x0,z0,x1,z1,y+h,G.i(1,3));
  const cx=(x0+x1)/2,cz=(z0+z1)/2;
  // Fire escape on one side, drainpipe on another, AC units as stepping stones
  const s=G.pick(['n','s','e','w'] as Side[]);
  if(h>8)for(let yy=y+3.8;yy<y+h-1.5;yy+=3.3){const l=2.2,d=1.15,m=0x3d3f46;
    if(s==='n')solid(cx-l,yy,z0-d,cx+l,yy+0.1,z0,m,{f:F.THIN});else if(s==='s')solid(cx-l,yy,z1,cx+l,yy+0.1,z1+d,m,{f:F.THIN});else if(s==='e')solid(x1,yy,cz-l,x1+d,yy+0.1,cz+l,m,{f:F.THIN});else solid(x0-d,yy,cz-l,x0,yy+0.1,cz+l,m,{f:F.THIN});
    const R=(a:number,b:number,cc:number,dd:number)=>solid(a,yy+0.1,b,cc,yy+0.95,dd,m,{col:false,k:7});
    if(s==='n')R(cx-l,z0-d,cx+l,z0-d+0.05);else if(s==='s')R(cx-l,z1+d-0.05,cx+l,z1+d);else if(s==='e')R(x1+d-0.05,cz-l,x1+d,cz+l);else R(x0-d,cz-l,x0-d+0.05,cz+l);}
  pipe(x0+0.4,z0,y,y+h,0,-1);pipe(x1-0.4,z1,y,y+h,0,1);if(G()<0.6)pipe(x1,z0+0.4,y,y+h,1,0);
  for(let k=0;k<3;k++){const yy=y+4.4+G.i(0,Math.max(0,Math.floor((h-5)/3.2)))*3.2,q=G(),zz=G.r(z0+1,z1-1),xx=G.r(x0+1,x1-1);if(yy>y+h-1)continue;
    if(q<0.25)solid(x1,yy,zz-0.45,x1+0.6,yy+0.6,zz+0.45,0xc9cfd2);else if(q<0.5)solid(x0-0.6,yy,zz-0.45,x0,yy+0.6,zz+0.45,0xc9cfd2);else if(q<0.75)solid(xx-0.45,yy,z1,xx+0.45,yy+0.6,z1+0.6,0xc9cfd2);else solid(xx-0.45,yy,z0-0.6,xx+0.45,yy+0.6,z0,0xc9cfd2);}
  for(const f of face){const ac=G.pick([0xff7a66,0x2fb8ac,0xffc45a,0xff5c9e]),nc=G.pick(NEONS),w=Math.min(8,(f==='n'||f==='s'?x1-x0:z1-z0)-1.5);
    if(f==='n'){solid(cx-w/2,y+2.95,z0-1.5,cx+w/2,y+3.1,z0,ac,{f:F.BOUNCE});sign(shop,nc,cx,y+4.4,z0-0.2,Math.PI,w,1.15);}
    else if(f==='s'){solid(cx-w/2,y+2.95,z1,cx+w/2,y+3.1,z1+1.5,ac,{f:F.BOUNCE});sign(shop,nc,cx,y+4.4,z1+0.2,0,w,1.15);}
    else if(f==='e'){solid(x1,y+2.95,cz-w/2,x1+1.5,y+3.1,cz+w/2,ac,{f:F.BOUNCE});sign(shop,nc,x1+0.2,y+4.4,cz,Math.PI/2,w,1.15);}
    else{solid(x0-1.5,y+2.95,cz-w/2,x0,y+3.1,cz+w/2,ac,{f:F.BOUNCE});sign(shop,nc,x0-0.2,y+4.4,cz,-Math.PI/2,w,1.15);}}
}
function deco(x0:number,z0:number,x1:number,z1:number,h:number,c:number,side:Side,name:string){
  const y=terrain((x0+x1)/2,(z0+z1)/2),nc=G.pick(NEONS),cx=(x0+x1)/2,cz=(z0+z1)/2,nn=parseInt(nc.slice(1),16);
  solid(x0,y-0.5,z0,x1,y+4.2,z1,0xfaf1e4,{k:5,big:true});solid(x0,y+4.2,z0,x1,y+h,z1,c,{k:3,big:true});
  // Neon edge bands
  for(let yy=y+4.2;yy<=y+h;yy+=h-4.2)solid(x0-0.18,yy-0.14,z0-0.18,x1+0.18,yy+0.1,z1+0.18,nn,{em:2.2,col:false});
  // Stepped deco crown and vertical fin with sign
  const w=(side==='e'||side==='w')?[1.2,3.2]:[3.2,1.2];const fx=side==='e'?x1:side==='w'?x0:cx,fz=side==='s'?z1:side==='n'?z0:cz;
  solid(fx-w[0],y+4.2,fz-w[1],fx+w[0],y+h+3.2,fz+w[1],0xfff6ea,{big:true});solid(fx-w[0]*0.7,y+h+3.2,fz-w[1]*0.65,fx+w[0]*0.7,y+h+4.6,fz+w[1]*0.65,c,{});
  const ry=side==='s'?0:side==='n'?Math.PI:side==='e'?Math.PI/2:-Math.PI/2,ox=Math.sin(ry),oz=Math.cos(ry);
  const vh=Math.min(h-3,name.length*1.05);sign(name,nc,fx+ox*(1.2+0.12),y+4.6+vh/2,fz+oz*(1.2+0.12),ry,1.5,vh,true);
  // Balconies on the street side (hop-able) and a canopy
  for(let yy=y+4.6;yy<y+h-2.5;yy+=3.4)for(const s of [-1,1]){const l=Math.min(3.2,((side==='e'||side==='w'?z1-z0:x1-x0)/2-3.8)/2);if(l<1)continue;const o=s*(3.6+l);
    if(side==='e'||side==='w'){const a=fx,b=fx+ox*1.3;solid(a,yy,cz+o-l,b,yy+0.15,cz+o+l,0xffffff,{f:F.THIN});solid(b-ox*0.06,yy+0.15,cz+o-l,b,yy+0.9,cz+o+l,0xeafcff,{k:7,col:false});}
    else{const a=fz,b=fz+oz*1.3;solid(cx+o-l,yy,a,cx+o+l,yy+0.15,b,0xffffff,{f:F.THIN});solid(cx+o-l,yy+0.15,b-oz*0.06,cx+o+l,yy+0.9,b,0xeafcff,{k:7,col:false});}}
  solid(fx-(ox?0:4)+(ox>0?0:ox<0?-2.4:0),y+3.4,fz-(oz?0:4)+(oz>0?0:oz<0?-2.4:0),fx+(ox?(ox>0?2.4:0):4),y+3.6,fz+(oz?(oz>0?2.4:0):4),nn,{em:0.5,f:F.BOUNCE});
  roofTrim(x0,z0,x1,z1,y+h,0xfff6ea);roofClutter(x0,z0,x1,z1,y+h,2);pipe(x0+0.4,z0,y,y+h,0,-1);pipe(x1-0.4,z1,y,y+h,0,1);
}
function gable(x0:number,z0:number,x1:number,z1:number,y:number,h:number,c:number,o=0.8){solid(x0-o,y,z0-o,x1+o,y+h,z1+o,c,{sh:x1-x0>z1-z0?1:2,col:false,big:true});addBox(x0,y,z0,x1,y+h*0.45,z1);const a=(x1-x0>z1-z0);addBox(a?x0:x0+(x1-x0)*.3,y,a?z0+(z1-z0)*.3:z0,a?x1:x1-(x1-x0)*.3,y+h*0.85,a?z1-(z1-z0)*.3:z1);}

/* ---------- districts ---------- */
interface Cell{i:number;j:number;x0:number;z0:number;x1:number;z1:number;n:boolean;s:boolean;e:boolean;w:boolean}
function genDowntown(c:Cell){
  const {x0,z0,x1,z1}=c,W=x1-x0,L=z1-z0,k=G();
  const mid=1-Math.min(1,Math.hypot((x0+x1)/2-60,(z0+z1)/2+230)/330);
  const H=()=>18+G.r(10,40)+mid*G.r(30,95);
  const T=(a:number,b:number,cc:number,d:number,h=H())=>{if(!overlapsSpec(a,b,cc,d))tower(a,b,cc,d,h,G.pick(TOWER),G()<0.6?2:1,G()<0.45?G.pick(SHOPS_D):'');};
  if(SPEC.some(s=>s.x0>=x0-1&&s.x1<=x1+1&&s.z0>=z0-1&&s.z1<=z1+1)){const g=7,w=(W-g*2)/3,l=(L-g*2)/3;for(let a=0;a<3;a++)for(let b=0;b<3;b++)if(!(a===1&&b===1))T(x0+a*(w+g),z0+b*(l+g),x0+a*(w+g)+w,z0+b*(l+g)+l,H()*0.7);}
  else if(k<0.35){const m=14;T(x0+m,z0+m,x1-m,z1-m,H()*1.35);for(let q=0;q<10;q++)prop('planter',G()<0.5?x0+5:x1-5,G.r(z0+4,z1-4),{box:[0.9,0.8]});prop('fountain',x0+7,z0+7,{box:[2.2,0.7]});}
  else if(k<0.75){const g=8;for(const a of [0,1])for(const b of [0,1])T(x0+a*(W+g)/2,z0+b*(L+g)/2,x0+a*(W+g)/2+(W-g)/2,z0+b*(L+g)/2+(L-g)/2);}
  else{const g=7,w=(W-2*g)/3;for(let a=0;a<3;a++)T(x0+a*(w+g),z0+(a%2)*12,x0+a*(w+g)+w,z1-((a+1)%2)*12);}
}
function genLitter(c:Cell){
  const {x0,z0,x1,z1}=c,al=4.2;const nx=G.i(4,5),nz=G.i(3,4);const w=(x1-x0-al*(nx-1))/nx,l=(z1-z0-al*(nz-1))/nz;
  const market=G()<0.3;
  for(let a=0;a<nx;a++)for(let b=0;b<nz;b++){
    const bx=x0+a*(w+al),bz=z0+b*(l+al);const inner=a>0&&a<nx-1&&b>0&&b<nz-1;
    if(overlapsSpec(bx,bz,bx+w,bz+l))continue;
    if(inner&&(market||G()<0.35)){for(let q=0;q<5;q++){const x=G.r(bx+2,bx+w-2),z=G.r(bz+2,bz+l-2);prop('stall',x,z,{ry:G.i(0,3)*Math.PI/2,c:G.pick([0xff7a66,0x2fb8ac,0xffc45a,0xff5c9e]),box:[1.0,2.3],f:F.BOUNCE});}
      for(let q=0;q<4;q++)prop('crate',G.r(bx+1,bx+w-1),G.r(bz+1,bz+l-1),{ry:G()*3});continue;}
    const f:Side[]=[];if(b===0&&c.n)f.push('n');if(b===nz-1&&c.s)f.push('s');if(a===0&&c.w)f.push('w');if(a===nx-1&&c.e)f.push('e');
    lowrise(bx,bz,bx+w,bz+l,G.r(6.5,17),G.pick(BRICK),f.slice(0,1),G.pick(SHOPS_L));
  }
  // Alley dressing: fences you can squeeze under, dumpsters, boxes, laundry lines
  for(let a=1;a<nx;a++){const ax=x0+a*(w+al)-al/2;
    for(let q=0;q<3;q++){const z=G.r(z0+3,z1-3),t=G();if(overlapsSpec(ax-2,z-1,ax+2,z+1,0))continue;const y=terrain(ax,z);
      if(t<0.3)solid(ax-al/2,y+0.42,z-0.05,ax+al/2,y+2.6,z+0.05,0x7d8a8a,{k:7,f:F.THIN});
      else if(t<0.6)prop('dumpster',ax-0.9,z,{ry:Math.PI/2,box:[0.8,1.3]});
      else if(t<0.85)prop('box',ax+G.r(-1.2,1.2),z,{s:G.r(1,1.4),ry:G()*3});
      else prop('trash',ax+G.r(-1,1),z);}
    const ly=G.r(5,7);for(let q=0;q<2;q++){const z=G.r(z0+6,z1-6);if(overlapsSpec(ax-2,z-1,ax+2,z+1,0))continue;prop('laundry',ax,z,{y:ly,c:G.pick(PASTEL)});}
  }
  for(let b=1;b<nz;b++){const az=z0+b*(l+al)-al/2;for(let q=0;q<3;q++){const x=G.r(x0+3,x1-3);if(!overlapsSpec(x-1,az-1,x+1,az+1,0))prop(G.pick(['crate','trash','box','barrel']),x,az+G.r(-1,1),{ry:G()*3});}}
}
function genNeon(c:Cell){
  const {x0,z0,x1,z1}=c,side:Side=c.i>=10?'e':G()<0.5?'e':'w',g=6,n=3,l=(z1-z0-g*(n-1))/n;
  for(let b=0;b<n;b++)for(let a=0;a<2;a++){const w=(x1-x0-16)/2,bx=x0+a*(w+16),bz=z0+b*(l+g),s:Side=a?'e':'w';
    if(overlapsSpec(bx,bz,bx+w,bz+l))continue;
    if(G()<0.12){solid(bx+4,CURB,bz+4,bx+w-4,CURB+0.25,bz+l-4,0xf3e6d3);solid(bx+6,CURB+0.25,bz+7,bx+w-6,CURB+0.3,bz+l-7,0x37cfe0,{k:6,em:0.25,col:false});for(let q=0;q<5;q++){prop('lounger',bx+7+q*4,bz+5,{ry:0});prop('palm',bx+6+q*5,bz+l-3,{s:G.r(0.8,1.1),box:[0.2,7],f:F.PIPE});}continue;}
    deco(bx,bz,bx+w,bz+l,G.r(11,c.i>=10?34:22),G.pick(PASTEL),s,G.pick(SHOPS_N));}
  for(let q=0;q<4;q++){const z=z0+8+q*(z1-z0-16)/3;prop('palm',(x0+x1)/2+G.r(-2,2),z,{s:G.r(0.8,1.15),box:[0.2,7],f:F.PIPE});prop('planter',(x0+x1)/2+5,z,{box:[0.9,0.8]});}
}
function estate(cx:number,cz:number,w:number,l:number,gate:'n'|'s',main?:Spec){
  const cs=[[-1,-1],[1,-1],[-1,1],[1,1],[0,0]].map(q=>base(cx+q[0]*w/2,cz+q[1]*l/2)),y=Math.max(...cs)+0.3,lo=Math.min(...cs);
  const x0=cx-w/2,x1=cx+w/2,z0=cz-l/2,z1=cz+l/2,g=gate==='s'?1:-1,zg=g>0?z1:z0;
  solid(x0,lo-3,z0,x1,y,z1,0x86b86a,{k:10,big:true});
  // Entry ramp down to the road
  const gy=terrain(cx,zg+g*9);solid(cx-3,gy-0.1,zg,cx+3,y,zg+g*9,0xd8c6a8,{sh:g>0?13:12});
  // Hedge walls with a gate gap
  const hd=(a:number,b:number,c:number,d:number)=>solid(a,y,b,c,y+1.7,d,0x3f8a4f,{k:10});
  hd(x0,z0,x0+0.9,z1);hd(x1-0.9,z0,x1,z1);hd(x0,g>0?z0:z1-0.9,x1,g>0?z0+0.9:z1);hd(x0,g>0?z1-0.9:z0,cx-4,g>0?z1:z0+0.9);hd(cx+4,g>0?z1-0.9:z0,x1,g>0?z1:z0+0.9);
  for(const s of [-1,1]){solid(cx+s*4-0.5,y,zg-g*0.9-0.1,cx+s*4+0.5,y+2.4,zg+0.1,0xf6efe2);solid(cx+s*4-0.25,y+2.4,zg-g*0.65,cx+s*4+0.25,y+2.9,zg-g*0.15,0xffe2a0,{em:2.5,col:false});}
  const wc=G.pick([0xf6efe2,0xffe0cf,0xf3d9c0,0xe7eef2]),rc=G.pick([0xc9603f,0xb5523c,0x4f7f86,0xd9774f]);
  if(main){main.y=y;hollow(main);const m=main,u=y+(m.h||5.5)+0.3+m.up+0.04;gable(m.x0+1,m.z0+1,m.x1-1,m.z1-1,u,4,rc,1.6);}
  else{const mw=w*0.5,ml=l*0.32,mz=cz-g*l*0.24,h=G.r(6,8);
    solid(cx-mw/2,y,mz-ml/2,cx+mw/2,y+h,mz+ml/2,wc,{k:1,big:true});gable(cx-mw/2,mz-ml/2,cx+mw/2,mz+ml/2,y+h,3.4,rc);
    const wx=G()<0.5?-1:1;solid(cx+wx*mw/2,y,mz-ml/2+g*1,cx+wx*(mw/2+8),y+4,mz+ml/2+g*4,wc,{k:1,big:true});gable(Math.min(cx+wx*mw/2,cx+wx*(mw/2+8)),mz-ml/2+g*1,Math.max(cx+wx*mw/2,cx+wx*(mw/2+8)),mz+ml/2+g*4,y+4,2.2,rc);
    solid(cx-2.5,y+3.2,mz+g*ml/2,cx+2.5,y+3.45,mz+g*(ml/2+2.5),0xffffff);for(const s of [-1,1])solid(cx+s*2.2-0.15,y,mz+g*(ml/2+2.1),cx+s*2.2+0.15,y+3.2,mz+g*(ml/2+2.4),0xffffff);
    pipe(cx-mw/2+0.4,mz+g*ml/2,y,y+h,0,g);}
  const px=cx+(G()<0.5?-1:1)*w*0.28,pz=cz+g*l*0.24;
  solid(px-5.4,y,pz-3.9,px+5.4,y+0.18,pz+3.9,0xf2e6d6);solid(px-4.6,y+0.18,pz-3.1,px+4.6,y+0.22,pz+3.1,0x35cfe2,{k:6,em:0.35,col:false});lights.push({x:px,y:y+1,z:pz,c:0x40dfff,i:14,r:11});
  for(let q=0;q<3;q++)prop('lounger',px-3+q*3,pz-g*4.8,{y,ry:g>0?0:Math.PI});prop('umbrella',px+4.6,pz-g*4.6,{y,c:G.pick([0xff7a66,0x2fb8ac,0xffc45a])});
  for(let q=0;q<6;q++){const x=G.r(x0+3,x1-3),z=G()<0.5?z0+2.5:z1-2.5;if(Math.abs(x-cx)>6)prop(G()<0.5?'palm':'tree',x,z,{y,s:G.r(0.7,1),box:[0.22,5],f:F.PIPE});}
  for(let q=0;q<8;q++)prop('bush',G.r(x0+2,x1-2),G()<0.5?z0+1.8:z1-1.8,{y,s:G.r(0.7,1.2)});
  prop('doghouse',cx-w*0.38,cz+g*l*0.3,{y,box:[0.8,1.3]});guards.push({x:cx+4,y,z:cz+g*l*0.32,kind:'guard'});parking.push({x:cx+(px>cx?-1:1)*w*0.27,z:cz+g*l*0.3,ry:0,type:'sports'});
}
function genHeights(c:Cell){
  const W=c.x1-c.x0,L=c.z1-c.z0,gate=c.s?'s':'n';const m=SPEC.find(s=>s.id==='mansion');
  const cx=(c.x0+c.x1)/2;
  if(m.x0>c.x0&&m.x1<c.x1&&m.z0>c.z0&&m.z1<c.z1){estate((m.x0+m.x1)/2,(m.z0+m.z1)/2+9,Math.min(W-16,74),64,'s',m);}
  else if(L>70&&W>60){estate(cx,(c.z0+c.z1)/2+(gate==='s'?L/2-34:-L/2+34),Math.min(W-14,G.r(56,72)),46,gate);}
  for(let q=0;q<26;q++){const x=G.r(c.x0+2,c.x1-2),z=G.r(c.z0+2,c.z1-2);if(floorAt(x,z,999)>terrain(x,z)+0.1||roadDist(x,z)<12)continue;prop(G()<0.7?'tree':'palm',x,z,{s:G.r(0.8,1.4),ry:G()*6,box:[0.25,5],f:F.PIPE});}
  for(let q=0;q<20;q++){const x=G.r(c.x0+2,c.x1-2),z=G.r(c.z0+2,c.z1-2);if(floorAt(x,z,999)<=terrain(x,z)+0.1&&roadDist(x,z)>12)prop('bush',x,z,{s:G.r(0.8,1.5),ry:G()*6});}
}
const CONT=[0xd9583f,0x2f8f9a,0xe0a03a,0x4f6fa8,0x9a4f7a,0x5f9a6a];
function containers(x:number,z:number,n:number,m:number){for(let a=0;a<n;a++)for(let b=0;b<m;b++){const h=G.i(0,3),bx=x+a*13,bz=z+b*3.4;if(overlapsSpec(bx,bz,bx+12,bz+2.6))continue;const y=terrain(bx+6,bz+1);
  for(let q=0;q<h;q++)solid(bx+(q?G.r(-0.4,0.4):0),y+q*2.7,bz,bx+12,y+q*2.7+2.65,bz+2.6,G.pick(CONT),{k:4,big:true});}}
function genDocks(c:Cell){
  const {x0,z0,x1,z1}=c,W=x1-x0,L=z1-z0;
  if(G()<0.5||L<70){const h=G.r(8,12),a=x0+4,b=z0+4,cc=x0+W*0.52,d=z1-6;
    if(!overlapsSpec(a,b,cc,d)){solid(a,CURB-0.5,b,cc,CURB+h,d,G.pick([0x8a9aa0,0xa8806a,0x6f8a86,0xb99a6c]),{k:4,big:true});gable(a,b,cc,d,CURB+h,2.6,0x7d6a60,0.3);sign(G.pick(['FISHBONE FREIGHT','BIG TUNA LINES','DOCKSIDE COLD','GILL & SONS']),G.pick(NEONS),cc+0.2,CURB+h*0.65,(b+d)/2,Math.PI/2,12,2);pipe(cc-0.4,d,CURB,CURB+h,0,1);}
    containers(x0+W*0.6,z0+4,Math.floor(W*0.4/13),Math.floor((L-8)/3.6));}
  else containers(x0+4,z0+4,Math.floor((W-6)/13),Math.floor((L-8)/5.2)*1);
  for(let q=0;q<8;q++)prop(G.pick(['crate','barrel','pallet','cone']),G.r(x0+2,x1-2),G()<0.5?z0+1.5:z1-1.5,{ry:G()*3});
}

/* ---------- streets ---------- */
function streets(){
  const lamp=(x:number,z:number,ry:number)=>{prop('lamp',x,z,{ry,box:[0.12,6.5],f:F.PIPE});const y=terrain(x,z);lights.push({x:x+Math.sin(ry)*1.9,y:y+5.8,z:z+Math.cos(ry)*1.9,c:0xffc58a,i:42,r:20});};
  const strip=(x:number,z:number,ax:0|1,d:D,len:number)=>{ // ax 0: along z, 1: along x
    for(let s=-1;s<=1;s+=2){const o=s*8.1;
      for(let t=15;t<len-14;t+=27){const px=ax?x+t:x+o,pz=ax?z+o:z+t;if(d===D.MANGROVE){if(G()<0.4)lamp(px,pz,ax?(s>0?Math.PI:0):-s*Math.PI/2);continue;}lamp(px,pz,ax?(s>0?Math.PI:0):-s*Math.PI/2);}
      if(d===D.MANGROVE)continue;
      for(let t=20;t<len-16;t+=6.75){const q=G(),px=ax?x+t:x+o,pz=ax?z+o:z+t;if(Math.abs((t-15)%27)<2.2)continue;const face=ax?(s>0?0:Math.PI):s*Math.PI/2;
        if(q<(d===D.NEON?0.42:d===D.LITTER?0.12:0.3))prop(d===D.NEON||G()<0.35?'palm':'tree',px,pz,{s:G.r(0.75,1.1),ry:G()*6,box:[0.2,5.5],f:F.PIPE});
        else if(q<0.5)prop('trash',px,pz);else if(q<0.56)prop('hydrant',px,pz);else if(q<0.64)prop('bench',px,pz,{ry:face});else if(q<0.68)prop('mailbox',px,pz,{ry:face});else if(q<0.71)prop('newsbox',px,pz,{ry:face,c:G.pick([0xff7a66,0x2fb8ac,0xffc45a])});else if(q<0.735)prop('cone',px,pz);else if(q<0.76)prop('box',px,pz,{s:1.1,ry:G()*3});}
      for(let t=18;t<len-18;t+=7){if(G()<(d===D.DOWNTOWN?0.4:0.3)){const pp=ax?{x:x+t,z:z+s*5.6,ry:s>0?-Math.PI/2:Math.PI/2}:{x:x+s*5.6,z:z+t,ry:s>0?Math.PI:0};parking.push(pp);}}
    }};
  for(let i=0;i<NG;i++)for(let j=0;j<NG;j++){
    if(vE[i][j]&&j<NG-1){strip(X[i],Z[j],0,districtAt(X[i]+(i===NG-1?-9:9),(Z[j]+Z[j+1])/2),Z[j+1]-Z[j]);}
    if(hE[i][j]&&i<NG-1){strip(X[i],Z[j],1,districtAt((X[i]+X[i+1])/2,Z[j]+(j===NG-1?-9:9)),X[i+1]-X[i]);}
    if(!nodeExists(i,j))continue;
    const deg=+(vE[i][j]&&j<NG-1)+ +(j>0&&vE[i][j-1])+ +(hE[i][j]&&i<NG-1)+ +(i>0&&hE[i-1][j]);
    if(deg>2&&districtAt(X[i],Z[j]+1)!==D.MANGROVE){signals.add(i*NG+j);
      prop('signal',X[i]+7.7,Z[j]+7.7,{ry:0,c:i*NG+j,box:[0.12,5],f:F.PIPE});prop('signal',X[i]-7.7,Z[j]-7.7,{ry:Math.PI,c:i*NG+j,box:[0.12,5],f:F.PIPE});
      prop('signal',X[i]+7.7,Z[j]-7.7,{ry:Math.PI/2,c:i*NG+j,box:[0.12,5],f:F.PIPE});prop('signal',X[i]-7.7,Z[j]+7.7,{ry:-Math.PI/2,c:i*NG+j,box:[0.12,5],f:F.PIPE});}
  }
}
export const signals=new Set<number>();
export const FERRIS={x:722,y:1.6,z:-125,r:14};
function beach(){
  // Boardwalk furniture and sand
  for(let z=-640;z<560;z+=11){if(Math.abs(z+125)<12)continue;prop('palm',599+G.r(-1,1),z+G.r(-2,2),{s:G.r(0.9,1.25),ry:G()*6,box:[0.2,7],f:F.PIPE});
    if(G()<0.75){const x=G.r(612,640),zz=z+G.r(-3,3);prop('umbrella',x,zz,{c:G.pick([0xff7a66,0x2fb8ac,0xffc45a,0xff5c9e,0xffffff])});prop('lounger',x+1.3,zz,{ry:Math.PI/2});prop('lounger',x+1.3,zz+1.6,{ry:Math.PI/2});}}
  for(let k=0;k<5;k++){const z=-560+k*240,x=628,y=terrain(x,z);solid(x-1.6,y+2,z-1.6,x+1.6,y+2.2,z+1.6,0xffffff);solid(x-1.3,y+2.2,z-1.3,x+1.3,y+4.2,z+1.3,G.pick([0xff7a66,0x2fb8ac,0xffc45a]),{k:1});gable(x-1.3,z-1.3,x+1.3,z+1.3,y+4.2,0.9,0xfff6ea,0.5);for(const a of [-1,1])for(const b of [-1,1])solid(x+a*1.4-0.1,y-1,z+b*1.4-0.1,x+a*1.4+0.1,y+2,z+b*1.4+0.1,0xffffff);solid(x-5,y-0.1,z-0.6,x-1.6,y+2.2,z+0.6,0xe0c9a0,{sh:10});}
  // Pier with ferris wheel
  const y=1.6;solid(607,y-0.3,-133,745,y,-117,0xb98d63,{k:8,big:true});solid(598,0,-131,607,y,-119,0xb98d63,{sh:10,k:8});
  for(let x=615;x<745;x+=11)for(const z of [-131.5,-118.5])solid(x-0.3,-8,z-0.3,x+0.3,y-0.3,z+0.3,0x7a5a3f);
  for(const z of [-133,-117.1])for(let x=612;x<740;x+=4)solid(x,y+0.1,z,x+3.7,y+1,z+0.1,0xffffff,{k:7,f:F.THIN,col:x%3===0});
  for(let x=622;x<742;x+=16)for(const z of [-132.4,-117.6]){prop('lamp',x,z,{y,ry:z<-125?0:Math.PI,s:0.8});lights.push({x,y:y+4.6,z:-125,c:0xff9ad0,i:22,r:15});}
  for(const [x,z,t,c] of [[640,-130,'CHURRO CAT','#ffc145'],[660,-120,'RING TOSS','#2ee6d6'],[680,-130,'WHACK-A-DOG','#ff4f9a']] as any){solid(x-3,y,z-1.8,x+3,y+2.8,z+1.8,G.pick(PASTEL),{k:0});solid(x-3.4,y+2.8,z-2.4,x+3.4,y+3,z+2.4,0xff7a66,{f:F.BOUNCE});sign(t,c,x,y+3.8,z<-125?z+1.8:z-1.8,z<-125?0:Math.PI,5.5,1.2);}
  solid(FERRIS.x-3,y,-126.6,FERRIS.x+3,y+0.4,-123.4,0xff5c9e);landmarks['pier']={x:606,y:1.6,z:-125};
  poi('fish','Fish off the pier',738,y,-120,{r:3});poi('fish','Fish off the pier',738,y,-130,{r:3});
}
function dockside(){
  for(let k=0;k<4;k++){const x=-110+k*170,z=QUAY-9,y=CURB,c=0xe8803a;
    for(const a of [-5,5])for(const b of [-5,5])solid(x+a-0.4,y,z+b-0.4,x+a+0.4,y+20,z+b+0.4,c,{f:F.PIPE,k:4,big:true});
    solid(x-5.6,y+20,z-5.6,x+5.6,y+22,z+5.6,c,{k:4,big:true});solid(x-1.4,y+22,z-16,x+1.4,y+23.4,z+34,c,{k:7,big:true});solid(x-1.6,y+17,z+4,x+1.6,y+20,z+8,0xf6efe2,{k:1});solid(x-0.7,y+23.4,z-0.7,x+0.7,y+34,z+0.7,c,{k:4,big:true});
    solid(x-0.06,y+9,z+26,x+0.06,y+22,z+26.12,0x333333,{col:false});solid(x-3,y+6.4,z+23,x+3,y+9,z+29,G.pick(CONT),{k:4});solid(x-0.3,y+34,z-0.3,x+0.3,y+34.5,z+0.3,0xff3030,{em:4,col:false});}
  // Moored freighter
  const x0=190,x1=330,z0=QUAY+3,z1=QUAY+25;solid(x0,-4,z0,x1,2.6,z1,0x9c3f3a,{big:true});solid(x0,2.6,z0,x1,3.6,z1,0x2d3550,{big:true});solid(x0+2,3.55,z0+1.5,x1-2,3.7,z1-1.5,0x8f8a80,{});
  solid(x0+4,3.7,z0+3,x0+22,17,z1-3,0xf4efe6,{k:1,big:true});solid(x0+8,17,z0+6,x0+16,23,z1-6,0xff7a66,{k:4});solid(x0+30,0.15,QUAY-6,x0+33,3.6,z0,0x8a8f95,{sh:12});
  for(let a=0;a<7;a++)for(let b=0;b<5;b++){const h=G.i(1,3);for(let q=0;q<h;q++)solid(x0+38+a*13,3.7+q*2.7,z0+3+b*3.3,x0+50+a*13,3.7+q*2.7+2.65,z0+5.8+b*3.3,G.pick(CONT),{k:4,big:true});}
  landmarks['ship']={x:x0+31,y:0.15,z:QUAY-7};
  for(let x=-180;x<600;x+=9){solid(x-0.25,CURB,QUAY-0.9,x+0.25,CURB+0.6,QUAY-0.4,0xffc145,{});if(G()<0.25)prop(G.pick(['crate','barrel','pallet']),x+4,QUAY-G.r(3,30),{ry:G()*3});}
  for(let k=0;k<6;k++)containers(-170+k*125,593,2,3);
  poi('fish','Fish off the docks',-40,CURB,QUAY-1.5,{r:3});landmarks['quay']={x:60,y:CURB,z:QUAY-6};
  // Boat jetties
  solid(400,-0.6,QUAY,404,0,QUAY+22,0x8a6b4d,{k:8});solid(400,-0.6,QUAY-0.1,404,0.05,QUAY+1.5,0x8a6b4d);landmarks['boat']={x:402,y:0,z:QUAY+18};
}
function mangroves(){
  for(let k=0;k<1500;k++){const x=G.r(-745,-215),z=G.r(62,745),h=base(x,z);if(roadDist(x,z)<11||overlapsSpec(x-1,z-1,x+1,z+1,2))continue;
    if(h>-1.35&&h<0.2&&noise2(x*0.03,z*0.03)>0.36){if(G()<0.6)prop('mangrove',x,z,{y:h,s:G.r(0.8,1.5),ry:G()*6,box:[0.3,4],f:F.PIPE});else prop('reed',x,z,{y:h,s:G.r(0.8,1.6),ry:G()*6});}}
  const shacks=[[-520,180],[-330,150],[-600,330],[-300,380],[-500,430],[-640,520],[-380,560]];
  shacks.forEach(([x,z],k)=>{const y=0.6;for(const a of [-3.4,3.4])for(const b of [-2.8,2.8])solid(x+a-0.15,-5,z+b-0.15,x+a+0.15,y,z+b+0.15,0x5e452f);solid(x-5,y-0.2,z-4.4,x+5,y,z+4.4,0x9a7450,{k:8});solid(x-3,y,z-3,x+3,y+3,z+2,G.pick([0x7a9a8a,0xa9795a,0x8f8a6a]),{k:4,big:true});gable(x-3,z-3,x+3,z+2,y+3,1.5,0x6b4a3a,0.7);solid(x+3,y+1.9,z-0.7,x+3.1,y+2.6,z+0.7,0xffd08a,{em:2,col:false});lights.push({x:x+4,y:y+2.4,z,c:0xffb060,i:26,r:14});prop('barrel',x+4,z+3.4,{y});prop('crate',x-4.2,z+3.4,{y});landmarks['shack'+k]={x:x+4,y,z:z+3};});
  landmarks['airboat']={x:-438,y:0,z:240};solid(-443,-1,232,-428,0.1,236,0x8a6b4d,{k:8});poi('fish','Fish in the swamp',-441,0.1,234,{r:3});
}
function park(){
  const cx=140,cz=-125,y=CURB;solid(cx-16,y-0.3,cz-9,cx+16,y+0.02,cz+9,0x3fb9c9,{k:6,col:false});solid(cx-1.6,y,cz-1.6,cx+1.6,y+2,cz+1.6,0xe9dcc6);solid(cx-1.1,y+2,cz-1.1,cx+1.1,y+2.3,cz+1.1,0xffc145,{em:0.2});prop('statue',cx,cz,{y:y+2.3,s:2.4});
  for(let k=0;k<60;k++){const x=G.r(45,235),z=G.r(-165,-84);if(Math.hypot(x-cx,(z-cz)*1.5)<22||Math.abs(z-cz)<3)continue;prop(G()<0.75?'tree':'bush',x,z,{s:G.r(0.8,1.4),ry:G()*6,box:G()<2?[0.25,4]:undefined,f:F.PIPE});}
  solid(43,y,cz-1.6,cx-17,y+0.02,cz+1.6,0xe6d3ae,{col:false});solid(cx+17,y,cz-1.6,237,y+0.02,cz+1.6,0xe6d3ae,{col:false});for(let k=0;k<8;k++)prop('bench',55+k*22+(k>3?14:0),cz+2.6,{ry:Math.PI});
  landmarks['park']={x:cx-22,y,z:cz};
}
function edges(){ // Invisible walls at the map limits
  const H=HALF-3;addBox(-H-5,-20,-H-5,-H,200,H+5,F.NOCLIMB);addBox(H,-20,-H-5,H+5,200,H+5,F.NOCLIMB);addBox(-H,-20,-H-5,H,200,-H,F.NOCLIMB);addBox(-H,-20,H,H,200,H+5,F.NOCLIMB);
}
export function generate(){
  G=rng(4242);
  for(const s of SPEC)if(s.id!=='mansion')hollow(s);
  for(let i=0;i<NG-1;i++)for(let j=0;j<NG-1;j++){
    const m=11.05,c:Cell={i,j,w:vE[i][j],e:vE[i+1][j],n:hE[i][j],s:hE[i][j+1],x0:0,z0:0,x1:0,z1:0};
    c.x0=X[i]+(c.w?m:0);c.x1=X[i+1]-(c.e?m:0);c.z0=Z[j]+(c.n?m:0);c.z1=Z[j+1]-(c.s?m:0);
    const d=districtAt((X[i]+X[i+1])/2,(Z[j]+Z[j+1])/2);
    if(j===4&&(i===6||i===7))continue; // Whisker Park
    if(d===D.DOWNTOWN)genDowntown(c);else if(d===D.LITTER)genLitter(c);else if(d===D.NEON)genNeon(c);else if(d===D.HEIGHTS)genHeights(c);else if(d===D.DOCKS)genDocks(c);
  }
  park();beach();dockside();mangroves();streets();edges();
  for(let k=0;k<260;k++){const x=G.r(-740,560),z=G()<0.6?G.r(-745,-674):0;if(z)prop('tree',x,z,{s:G.r(1,1.7),ry:G()*6});}
  // 50 golden sardines: rooftops first, then odd corners
  const rs=roofs.filter(r=>r.w>5&&r.l>5&&r.y<46);for(let k=0;k<38;k++){const r=rs.splice(Math.floor(G()*rs.length),1)[0];const x=r.x+G.r(-1,1),z=r.z+G.r(-1,1);sardines.push({x,z,y:floorAt(x,z,r.y+6,0.3)+0.6});}
  for(const k of ['shack0','shack2','shack3','shack5','shack6','quay','pier','park','ship','airboat'])sardines.push({x:landmarks[k].x+1,z:landmarks[k].z+1,y:floorAt(landmarks[k].x+1,landmarks[k].z+1,5,0.3)+0.6});
  sardines.push({x:738,y:2.2,z:-125},{x:254,y:14,z:QUAY+14});sardines[49].y=floorAt(254,QUAY+14,40,0.3)+0.6;
  // Owned businesses
  poi('business','The Milk Bar',214,terrain(214,142),142,{id:'biz_diner',data:{cost:4000,pay:220}});poi('business','Nine Bit Arcade',572,terrain(572,101),101,{id:'biz_arcade',data:{cost:9000,pay:480}});poi('business','Lucky Laundrocat',245,terrain(243,200),215,{id:'biz_laundry',data:{cost:15000,pay:850}});poi('business','Fishbone Freight',150,terrain(152,482),489.5,{id:'biz_freight',data:{cost:28000,pay:1700}});poi('business','Club Catatonia',571,terrain(571,-108),-108,{id:'biz_club',data:{cost:50000,pay:3200}});
  poi('property','Villa Persiana guest house',-361,terrain(-361,-187),-191,{id:'prop_villa',data:'villa',r:3});
}
