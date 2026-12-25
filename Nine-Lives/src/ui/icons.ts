/** One small icon set for the whole interface: 24x24 filled shapes, usable in HTML and on the map canvas. */
const e=(x:number,y:number,rx:number,ry:number)=>`M${x-rx} ${y}a${rx} ${ry} 0 1 0 ${2*rx} 0a${rx} ${ry} 0 1 0 ${-2*rx} 0z`;
const c=(x:number,y:number,r:number)=>e(x,y,r,r);
const ring=(x:number,y:number,r:number,w:number)=>c(x,y,r)+c(x,y,r-w);
const b=(x:number,y:number,w:number,h:number)=>`M${x} ${y}h${w}v${h}h${-w}z`;
const cloud='a4.5 4.5 0 0 1 0-9 5.5 5.5 0 0 1 10.5 1a4 4 0 0 1 0 8z';
const shield='M12 1.5l8 3v7c0 5-3.5 8.5-8 11-4.5-2.5-8-6-8-11v-7z';
export const ICON:Record<string,string>={
  paw:e(12,16,5.4,4.6)+e(4.8,11,2.1,2.8)+e(9.2,6.2,2.2,3)+e(14.8,6.2,2.2,3)+e(19.2,11,2.1,2.8),
  claw:'M5 3c2 6 2 11 0 18 4-5 5-12 3-18zM11 2c2 7 2 13 0 20 4-6 5-14 3-20zM17 3c2 6 2 11 0 18 4-5 5-12 3-18z',
  star:'M12 2l3 6.6 7.2.8-5.4 4.8 1.6 7-6.4-3.6-6.4 3.6 1.6-7L1.8 9.4 9 8.6z',
  heart:'M12 21C5 16 2 12.5 2 8.5a5.100 5.100 0 0 1 10-2 5.100 5.100 0 0 1 10 2C22 12.5 19 16 12 21z',
  wave:'M2 12c3-6 5-6 7 0s4 6 6 0 4-6 7 0l-2 1.5c-2-4-3-4-5 0-2.5 5-5.5 5-8 0-2-4-3-4-3.5 0zM3 19h18v2H3z',
  run:c(16,4,2.2)+'M13 8l-5 1-3 4 1.8 1.2L9 11h2l-2.5 5L4 18l.8 2 5.7-2 1.8-3.2 2.7 2.2-1 5h2.2l1.4-6-3.3-3.4 1.2-3 1.5 2H21V9.6h-3L16 7.5z',
  wind:'M2 8h11a2.5 2.5 0 1 0-2.5-2.5h-2a4.500 4.500 0 1 1 4.500 4.500H2zM2 12h15a3.5 3.5 0 1 1-3.5 3.5h2a1.500 1.500 0 1 0 1.500-1.500H2zM2 16h7a3 3 0 0 1 0 6 3 3 0 0 1-3-3h2a1 1 0 1 0 1-1H2z',
  glide:'M2 11C3 5 7 3 12 3s9 2 10 8l-4-1.5L15 11l-3-1.5L9 11 6 9.500zM4.500 11.500l1.500-.5 5 7h2l5-7 1.500.5-5.500 8h-4z'+c(12,20.5,1.8),
  jump:'M12 2l6 7h-4v6h-4V9H6zM4 18h16v3H4z',
  eye:'M12 5C6 5 2.500 10 1.500 12 2.500 14 6 19 12 19s9.500-5 10.500-7C21.500 10 18 5 12 5z'+c(12,12,3.6),
  chest:'M4 5h16l2 5H2zM2 11.500h8V14h4v-2.500h8V20H2z',
  coin:ring(12,12,10,2)+'M12 7l3.500 5-3.500 5-3.500-5z',
  badge:shield+'M12 7l-1.400 3-3.200.4 2.400 2.200-.6 3.200 2.800-1.600 2.800 1.600-.6-3.200 2.400-2.200-3.200-.4z',
  shield,
  tag:'M3 3h9l10 10-9 9L3 12z'+c(7.5,7.5,1.7),
  crown:'M2 7l5 4 5-7 5 7 5-4-2 11H4zM4 19.500h16v2H4z',
  collar:ring(12,10,8.5,2.8)+c(12,20,2.4),
  bell:'M12 2a2 2 0 0 1 2 2c3 1 4.500 3.500 4.500 7 0 4 1 5 2.500 6.500H3C4.500 16 5.500 15 5.500 11c0-3.500 1.500-6 4.500-7a2 2 0 0 1 2-2zM9 19h6a3 3 0 0 1-6 0z',
  tagi:'M10 2h4v4h-4zM5 6h14v13a3 3 0 0 1-3 3H8a3 3 0 0 1-3-3z'+b(8,11,8,1.8)+b(8,15,6,1.8),
  boot:'M7 2h7l1 9c4 .5 6 2 6 6v3H4c0-6 3-9 3-18z',
  flag:'M5 2h2v20H5zM8 3c4-1.500 7 2 12 0v9c-5 2-8-1.500-12 0z',
  skull:'M12 2c5.500 0 9 3.500 9 8 0 3-1.500 5-3.500 6.200V20h-11v-3.800C4.500 15 3 13 3 10c0-4.500 3.500-8 9-8z'+c(8.5,11,2)+c(15.5,11,2)+'M12 13.500l-1.300 2.500h2.600z',
  target:ring(12,12,8.5,2)+c(12,12,2)+b(11,1,2,4)+b(11,19,2,4)+b(1,11,4,2)+b(19,11,4,2),
  wrench:'M21 6.500a5.500 5.500 0 0 1-7.500 5.200L7 18.500a2.500 2.500 0 1 1-3.500-3.500l6.800-6.500a5.500 5.500 0 0 1 7.200-7l-3 3 1 3.500 3.500 1z',
  cup:'M4 6h13v3h2a3.500 3.500 0 0 1 0 7h-2.500a6 6 0 0 1-5.500 4h-1a6 6 0 0 1-6-6zM17 11v3h2a1.500 1.500 0 0 0 0-3z'+b(7,1.5,1.6,2.8)+b(11,1.5,1.6,2.8),
  bank:'M12 2l10 5.500V10H2V7.500z'+b(4,11.5,3,6.5)+b(10.5,11.5,3,6.5)+b(17,11.5,3,6.5)+b(2,19.5,20,2.5),
  cross:'M9 3h6v6h6v6h-6v6H9v-6H3V9h6z',
  shirt:'M8 3c1 2 7 2 8 0l6 4-2.500 4.500L17 10v11H7V10l-2.500 1.500L2 7z',
  music:'M9 4l11-2v14.500a3 3 0 1 1-2-2.800V7l-7 1.300v10.200a3 3 0 1 1-2-2.800z',
  pad:'M7 6h10a5.500 5.500 0 0 1 5.500 6.500c-.6 4-2 5.500-3.500 5.500-2 0-2.500-3-4.500-3h-5c-2 0-2.500 3-4.500 3-1.500 0-2.900-1.500-3.500-5.500a5.500 5.500 0 0 1 5.500-6.500z'+c(7.5,10.8,1.4)+c(16.5,10.8,1.4),
  bed:'M2 5h2v8h18v7h-2v-3H4v3H2zM6 8h5a2 2 0 0 1 2 2v1.500H6z',
  home:'M12 2.500l10 8.500h-3v10h-5v-6h-4v6H5V11H2z',
  crate:'M3 4h18v16H3zM5.500 6.500v11h13v-11zM7 8h3l7 8h-3z',
  fish:'M2 6c2 1 4 3 5 4 2-3 5-5 8.500-5C19 5 22 9 23 12c-1 3-4 7-7.500 7-3.500 0-6.500-2-8.500-5-1 1-3 3-5 4 1-4 1-8 0-12z'+c(17.5,10.3,1.3),
  dollar:b(11,1.5,2,21)+'M16.500 8.500l2-1.200C17.200 5 15 4 12 4 8.500 4 6 5.800 6 8.500c0 6 10.500 3 10.500 7 0 1.500-1.700 2.300-4 2.300-2.500 0-4-1-4.700-2.800l-2.300 1c1 2.800 3.500 4 7 4 3.800 0 6.500-1.600 6.500-4.600 0-6.300-10.500-3.400-10.500-6.900 0-1.300 1.300-2.200 3.500-2.200 2 0 3.500.8 4.500 2.200z',
  car:'M5 5h14l2.500 6.500V19H18v-2H6v2H2.500v-7.500zM6.500 7L5 11h14l-1.500-4z'+c(6,14.4,1.4)+c(18,14.4,1.4),
  pin:'M12 1.500a7.500 7.500 0 0 1 7.500 7.500c0 5-7.500 13.500-7.500 13.500S4.500 14 4.500 9a7.500 7.500 0 0 1 7.500-7.500z'+c(12,9,3),
  sun:c(12,12,4.6)+b(11.1,1,1.8,4)+b(11.1,19,1.8,4)+b(1,11.1,4,1.8)+b(19,11.1,4,1.8)+c(4.6,4.6,1.2)+c(19.4,4.6,1.2)+c(4.6,19.4,1.2)+c(19.4,19.4,1.2),
  moon:'M20.500 15a9.500 9.500 0 0 1-11.500-11.500 9.500 9.500 0 1 0 11.500 11.500z',
  rain:'M7 14'+cloud+'M7 16h2l-1.500 5h-2zM12 16h2l-1.500 5h-2zM17 16h2l-1.500 5h-2z',
  storm:'M7 13'+cloud+'M12 14l-4 5h3l-1 4 5-6h-3z',
  fog:b(3,6,18,2)+b(6,10,15,2)+b(3,14,16,2)+b(7,18,13,2),
  phone:'M7 1.500h10a2 2 0 0 1 2 2v17a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2v-17a2 2 0 0 1 2-2zM7.500 5v12.500h9V5z',
  people:c(8,7,3.5)+c(16.5,8,2.8)+'M1.500 20c0-5 2.500-8 6.500-8s6.500 3 6.500 8zM16 20c0-3-.7-5.300-2-7 4.500-1.500 8.500 1 8.500 7z',
  camera:'M8 4h8l1.500 3H22v13H2V7h4.500z'+c(12,13.5,4),
  map:'M2 5l6-2.500v17L2 22zM9.500 2.500l5 2.500v17l-5-2.500zM16 5l6-2.500v17L16 22z',
  chat:'M2 3h20v14H11l-5 5v-5H2z',
  chart:b(3,12,4,9)+b(10,6,4,15)+b(17,2,4,19),
  trophy:'M6 2h12v2h4c0 5-2 7.500-5 8-1 1.500-2.500 2.500-4 3v3h4v3H7v-3h4v-3c-1.500-.5-3-1.500-4-3-3-.5-5-3-5-8h4z',
  save:'M3 3h14l4 4v14H3zM7 5v5h9V5z'+c(12,15.5,3),
  sling:'M4 2h3c0 5 2 7 5 8 3-1 5-3 5-8h3c0 6-3 9-6.500 10.500V22h-3v-9.500C7 11 4 8 4 2z',
  dart:'M3 9h3V7h9v2h6v2h1v2h-1v2h-6v2H6v-2H3z',
  yarn:c(11,11,9)+'M17 18c2 1 3 2 5 2v2c-3 0-5-1-7-3z',
  laser:b(2,9,11,6)+b(14.5,11,8,2)+'M15 7.500l5-3 1 1.700-5 3zM15 16.500l5 3 1-1.700-5-3z',
  lock:'M7 10V7a5 5 0 0 1 10 0v3h2v11H5V10zM9.500 10h5V7a2.500 2.500 0 0 0-5 0z',
  job:'M8 3h8v3h6v14H2V6h6zM10 5v1h4V5z',
};
/** Some GPU drivers drop arc segments when a browser rasterises small paths, so every relative arc becomes cubic curves. */
const NUM='([-+]?(?:\\d*\\.\\d+|\\d+))[\\s,]*',ARC=new RegExp('^'+NUM+NUM+NUM+'([01])[\\s,]*([01])[\\s,]*'+NUM+NUM);
const noArcs=(d:string)=>d.replace(/a([^a-zA-Z]+)/g,(_,q:string)=>{let out='';q=q.trim();for(let m=ARC.exec(q);m;m=ARC.exec(q)){q=q.slice(m[0].length);out+=arc(+m[1],+m[2],+m[4],+m[5],+m[6],+m[7]);}return out;});
function arc(rx:number,ry:number,large:number,sweep:number,x:number,y:number){ // unrotated ellipses only, which is all the icons use
  const hx=x/2/rx,hy=y/2/ry,h=hx*hx+hy*hy;if(h>1){const k=Math.sqrt(h);rx*=k;ry*=k;}const ux=x/2/rx,uy=y/2/ry,l=Math.max(1e-9,ux*ux+uy*uy),t=Math.sqrt(Math.max(0,1/l-1))*(large===sweep?-1:1),cx=ux-uy*t,cy=uy+ux*t;
  const a0=Math.atan2(-cy,-cx);let da=Math.atan2(2*uy-cy,2*ux-cx)-a0;if(sweep&&da<0)da+=Math.PI*2;if(!sweep&&da>0)da-=Math.PI*2;const n=Math.max(1,Math.ceil(Math.abs(da)/1.6)),s=da/n,k=4/3*Math.tan(s/4),f=(v:number)=>v.toFixed(3)+' ';let o='';
  for(let i=0;i<n;i++){const a=a0+s*i,b=a+s,c0=Math.cos(a),s0=Math.sin(a),c1=Math.cos(b),s1=Math.sin(b);o+='c'+f((-s0*k)*rx)+f(c0*k*ry)+f((c1+s1*k-c0)*rx)+f((s1-c1*k-s0)*ry)+f((c1-c0)*rx)+f((s1-s0)*ry);}return o;}
for(const k in ICON)ICON[k]=noArcs(ICON[k]);
export const svg=(k:string,s=18,col='currentColor')=>`<svg viewBox="0 0 24 24" width="${s}" height="${s}" aria-hidden="true"><path fill="${col}" fill-rule="evenodd" d="${ICON[k]||ICON.paw}"/></svg>`;
const P:Record<string,Path2D>={};
export const path=(k:string)=>P[k]||(P[k]=new Path2D(ICON[k]||ICON.paw));
export const WICON:Record<string,string>={claws:'claw',sling:'sling',dart:'dart',hairball:'yarn',yarn:'yarn',laser:'laser',bazooka:'fish'};
