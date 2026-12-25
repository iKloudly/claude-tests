export interface WDef{ id:string;name:string;price:number;ammoPrice:number;ammoN:number;dmg:number;rate:number;speed:number;grav:number;spread:number;auto:boolean;range:number;color:number;desc:string;stun?:number;blast?:number;snd:string;icon:string }
export const WEAPONS:Record<string,WDef>={
 claws:{id:'claws',name:'Claws',price:0,ammoPrice:0,ammoN:0,dmg:14,rate:0.27,speed:0,grav:0,spread:0,auto:true,range:1.5,color:0xffffff,desc:'Never leaves home without them.',snd:'',icon:'🐾'},
 sling:{id:'sling',name:'Slingshot',price:250,ammoPrice:30,ammoN:30,dmg:18,rate:0.5,speed:42,grav:7,spread:0.006,auto:false,range:60,color:0xd8c8a8,desc:'Marbles. The neighbourhood classic.',snd:'sling',icon:'🎯'},
 dart:{id:'dart',name:'Dart Pistol',price:900,ammoPrice:60,ammoN:24,dmg:12,rate:0.42,speed:70,grav:1.5,spread:0.004,auto:false,range:70,color:0x6fe0ff,desc:'Vet-grade. Three darts and it is nap time.',stun:2.2,snd:'dart',icon:'💉'},
 hairball:{id:'hairball',name:'Hairball Launcher',price:2400,ammoPrice:80,ammoN:60,dmg:17,rate:0.13,speed:52,grav:5,spread:0.022,auto:true,range:60,color:0xa8876a,desc:'Fully automatic. Fully disgusting.',snd:'hairball',icon:'🧶'},
 yarn:{id:'yarn',name:'Yarn Grenade',price:1500,ammoPrice:150,ammoN:5,dmg:85,rate:0.9,speed:15,grav:17,spread:0,auto:false,range:26,color:0xff5c9e,desc:'Unravels violently after 2.2 seconds.',blast:5.5,snd:'yarn',icon:'💣'},
 laser:{id:'laser',name:'Laser Pointer',price:600,ammoPrice:0,ammoN:0,dmg:0,rate:0.1,speed:0,grav:0,spread:0,auto:true,range:45,color:0xff2030,desc:'Nobody can resist the dot. Nobody.',snd:'',icon:'🔴'},
 bazooka:{id:'bazooka',name:'Tuna Bazooka',price:9500,ammoPrice:350,ammoN:3,dmg:150,rate:1.4,speed:34,grav:1,spread:0,auto:false,range:110,color:0x7fb0d0,desc:'Line-caught. Line of sight.',blast:7,snd:'bazooka',icon:'🐟'},
};
export const WORDER=['claws','sling','dart','hairball','yarn','laser','bazooka'];
