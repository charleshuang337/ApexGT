// Unmodified driver entry points. The rivals and the player must have
// independent copies of the F1 suspension, wheel, gearbox and ERS states.
(()=>{
 const r=apex.race;
 const must=(value,reason)=>{if(!value)throw Error(reason)};
 const frame=(actions=[],dt=0,input={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...input})));
 function start(level,opponents=1,vehicle='ferrari',sim=true){
   apex.init({mode:'race',introVersion:1,options:{vehicle,track:'spa',opponents,level,manual:true,
    compound:'soft',tuning:{sim,tc:false,abs:false,shift:true,trim:4,diffDrive:85}}});
   return frame();
 }
 const laps=[];
 for(const level of ['easy','normal','pro','ace']){
   start(level,level==='ace'?11:1);
   must(r.cars.every(c=>c.rig?.sim),'missing physical rival in '+level);
   const other=r.cars[1],a=other.rig;
   must(a!==r.me.rig&&a.disc!==r.me.rig.disc&&a.trim===0&&a.diffDrive===35&&!a.shift,'player setup copied into rivals');
   must(r.me.rig.trim===4&&r.me.rig.diffDrive===85&&!r.me.rig.tc,'rival setup changed the player');
   r.state='running';r.time=25;r.count=0;
   for(const c of r.cars){
      c.s=1205+35*c.id;c.v=68;c.x=c.aim=0;c.rig.ratio=6;c.wheels.forEach(t=>t.temp=88);
   }
   for(let i=0;i<16;i++)frame([],.1,{gas:1});
   const o=r.cars[1];
   must(o.wheels.every(w=>Number.isFinite(w.rollSpeed+w.fx+w.fy+w.relax+w.pressure)&&w.load>.1),'unresolved rival contacts');
   must(o.rig.frontG>0&&o.rig.rearG>0&&o.rig.ratio>0,'missing downforce or gears');
   must(o.power<1&&o.power>=0&&o.rig.drawKW>=0&&o.rig.drawKW<=350.001,'rival power');
   const past=r.history.frames.at(-12).cars[1],stored=JSON.stringify([past.s,past.power,past.rig.disc,past.wheels[2].spin]);
   frame([],.2,{rewind:true});
   const q=r.cars[1];
   must(stored===JSON.stringify([q.s,q.power,q.rig.disc,q.wheels[2].spin]),'rival state did not rewind');
   laps.push([level,r.cars.length,q.rig.ratio,q.rig.frontG,q.power]);
 }
 for(const [vehicle,sim] of [['ferrari',false],['prema',true],['499p',true]]){
    start('ace',4,vehicle,sim);
    must(r.cars.slice(1).every(c=>!c.rig),'unexpected change to legacy class or model');
 }
 start('ace',3);
 frame(['O']);must(r.demo&&r.star&&r.cars.length===1&&!r.me.rig,'demonstration isolation');
 return JSON.stringify({grid:laps,classic:true,star:true});
})()
