(()=>{
 apex.init({mode:'qualifying',introVersion:1,options:{track:'daytona',opponents:11,qualFormat:'short',manual:false,vehicle:'mustang',wear:true,damage:true,compound:'soft',level:'normal',tuning:{sim:true}}});
 const r=apex.race;
 const feed=a=>JSON.parse(apexFrame(JSON.stringify({actions:a})));
 feed(['prepare','modes','start']);
 let peak=0,cooling=false,gave=false,edge=0;
 for(let i=0;i<120*72;i++){
   const c=r.me;
   const prior=c.aim;
   r.options.level='pro';
   const keys=r.state==='running'?r.robot(c,apex.step):{gas:0,brake:0};
   r.options.level='normal';
   r.step({...keys,steer:0});
   if(c.q.phase==='cool'){
     cooling=true;gave||=c.q.giveTo>0;
     edge=Math.max(edge,c.x);
     if(c.v>50)peak=Math.max(peak,120*Math.abs(prior-c.aim));
   }
   if(c.contact>0||c.retired)throw Error('high-speed traffic impact at '+[i,c.q.phase,c.x,c.q.yieldSide,peak,c.v]);
 }
 if(!cooling||!gave||peak>5||edge>5.35)throw Error('oval yield test '+[cooling,gave,peak,edge]);
 // A new flyer started just before the flag still has a whole lap to
 // complete. A worn tyre must be assessed to that next line.
 apex.init({mode:'qualifying',introVersion:1,options:{track:'daytona',opponents:5,vehicle:'mustang',wear:true,compound:'soft'}});
 feed(['prepare','modes','start']);
 while(r.state==='countdown')r.step({gas:0,steer:0,brake:0});
 r.time=r.qual.end-46;
 Object.assign(r.me,{s:5*4023+3018,v:62,angle:0,x:0,yaw:0});
 Object.assign(r.me.q,{line:6,phase:'hot',began:r.time-44,best:53});
 r.me.wheels.forEach(w=>w.wear=.81);
 r.step({gas:.9,steer:0,brake:0});
 if(!r.me.pit.planned||r.me.pit.advised!==5)throw Error('last flyer still needs a wear forecast '+[r.strategyLength,r.me.s,r.remaining]);
 // The previous cool laps understate wear at qualifying pace.
 r.me.pit.planned=false;r.me.pit.advised=-1;r.me.pit.cancelled=-1;
 const v=r.me;
 v.q.flyStart=5*4023;v.wheels.forEach(t=>{t.flyWear=.59;t.wear=.738});
 r.step({gas:.7,steer:0,brake:0});
 if(!v.pit.planned)throw Error('cooldown diluted flying-lap wear');
 return JSON.stringify({oval:true,peak,cooling,edge,finalFlyer:true});
})()
