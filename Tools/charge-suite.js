(()=>{
 const r=apex.race;
 function assert(x,msg){if(!x)throw Error(msg)}
 const frame=(keys={},dt=1/60)=>JSON.parse(apexFrame(JSON.stringify({dt,...keys})));
 function start(car='ferrari',v=61,power=.94){
   apex.init({mode:'time',cam:1,options:{vehicle:car,manual:false}});
   r.state='running';r.time=4;r.count=0;
   Object.assign(r.me,{s:1470,v,power,gear:4});
 }
 start();const coast=frame({gas:1});
 let on=frame({gas:1,boost:true}),saved=on.power;
 assert(on.cars[0].boost&&on.power<coast.power,'no power discharged');
 const pause=frame({actions:['P']}),fixed=frame({boost:true});
 assert(fixed.t===pause.t&&fixed.power===saved,'charge changed while paused');
 frame({actions:['P']});assert(!frame({gas:1,boost:false}).cars[0].boost,'effect remains after pedal released');
 for(const [vehicle,speed,power,gas] of [['gt3rs',60,.98,1],['499p',60,.98,1],['ferrari',0,.98,1],['ferrari',70,.5,0],['ferrari',70,0,1]]){
   start(vehicle,speed,power);
   assert(!frame({gas,boost:true}).cars[0].boost,'false discharge '+vehicle);
 }
 apex.init({options:{vehicle:'ferrari'}});apex.act('U');let stages=new Set(),coached=false;
 for(let j=0;j<1300&&r.state==='running';j++){
   const x=frame({},.1),c=x.tutorial;
   if(!c)continue;
   if(c.stage==='ers')coached=true;
   stages.add(c.stage);
   assert(c.cue&&c.cue.length<=31,'no brief action prompt '+c.stage);
 }
 assert(coached&&stages.size>=10,'missing chapter');
 return JSON.stringify({discharge:true,stages:stages.size,blocked:5})
})()
