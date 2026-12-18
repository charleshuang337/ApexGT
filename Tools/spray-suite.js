(()=>{
 const r=apex.race,assert=(ok,txt)=>{if(!ok)throw Error(txt)};
 const f=(dt=0,extra={})=>JSON.parse(apexFrame(JSON.stringify({dt,...extra})));
 function start(weather='rain',vehicle='499p',tyre='wet',off=0){
   apex.init({introVersion:1,cam:1,options:{track:'spa',vehicle,opponents:1,manual:false,weather,pattern:'clearing',compound:tyre}});
   r.state='running';r.count=0;r.time=12;
   for(const c of r.cars)Object.assign(c,{s:1580+19*c.id,v:61,x:off*c.id,aim:off*c.id});
   return r.cars;
 }
 function sample(n=24){
   let a;for(let k=0;k<n;k++)a=f(1/60,{gas:.86});
   return a;
 }
 start();const line=sample(),water=line.climate;
 assert(water.screen>0&&water.spray>0&&line.cars[0].film>0,'no independent water on glass and body');
 assert(water.spray>.18,'no following spray');
 start('rain','499p','wet',5.55);const side=sample();
 assert(water.spray>side.climate.spray*2+.04,'spray saturates entire wet track');
 start('clear');const clear=sample();
 assert(clear.climate.spray===0&&clear.climate.screen===0&&clear.cars.every(c=>c.film===0),'dry car wet');
 start('rain');for(const c of r.cars)c.v=0;
 const stopped=f(1/60);
 assert(stopped.climate.spray<.002&&stopped.climate.screen>0,'rain at rest confused with wake');
 start('dynamic');
 const history=new Map();
 for(let i=0;i<22;i++){
   const a=f(.05,{gas:.64});
   history.set(a.t.toFixed(3),[a.climate.screen,a.cars[0].film,a.climate.spray]);
 }
 const now=f(),b=f(.1,{actions:['P']}),p=f(.1);
 assert(p.t===now.t&&p.climate.screen===b.climate.screen&&p.cars[0].film===b.cars[0].film,'parked film drifts during pause');
 f(0,{actions:['P']});let rewound=0;
 for(let i=0;i<12;i++){
   const a=f(1/60,{rewind:true});
   const before=history.get(a.t.toFixed(3));
   if(before){assert(before.every((v,j)=>Math.abs(v-[a.climate.screen,a.cars[0].film,a.climate.spray][j])<1e-7),'lost water during rewind');rewound++;}
 }
 assert(rewound>=8,'too few matching flashback states');
 start('dynamic');sample(5);
 const climate=r.climate;
 r.time=.64*climate.duration;climate.tick=Math.floor(r.time*4);
 climate.grid.fill(0);climate.mean=0;climate.line=0;
 const wet=f(1/60),drying=sample(76);
 assert(!wet.climate.rain&&wet.climate.screen>.2&&wet.cars[0].film>.45,'water vanished as rain stopped');
 assert(drying.climate.screen<wet.climate.screen&&drying.cars[0].film<wet.cars[0].film,'water never drains');
 assert(drying.cars[0].film>drying.climate.screen,'glass retained more water than paint at speed');
 return JSON.stringify({aligned:water.spray,aside:side.climate.spray,screen:water.screen,rewound,after:[wet.cars[0].film,drying.cars[0].film]});
})()
