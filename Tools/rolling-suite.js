// Actual contact radians are checked with preset public mesh radii in metres.
(()=>{
const r=apex.race,errs=[],counts=[];
const frame=(dt,props={})=>JSON.parse(apexFrame(JSON.stringify({dt,...props})));
function test(title,f){try{f();counts.push(title)}catch(e){errs.push(title+' '+e.message)}}
function ok(t,m){if(!t)throw Error(m)}
function grid(vehicle='ferrari',sim=false){
 apex.init({mode:'time',options:{vehicle,manual:true,tuning:{sim,abs:false,tc:false}}});
 r.state='running';r.count=0;r.time=30;
 Object.assign(r.me,{s:1660,v:63,gear:6,gas:0,x:0,aim:0});return r.me;
}
for(const [car,a,b] of [['ferrari',.3525,.355],['s2000',.313,.313],['mustang',.358,.358],['499p',.35,.35]]){
 test(car+' precise radii in classic model',()=>{
   const c=grid(car);r.step({gas:0,steer:0,brake:0});
   for(let k=0;k<4;k++){const got=c.wheels[k].spin*(k<2?a:b);ok(Math.abs(got-63/120)<.00001,'travel '+got)}
 });
 test(car+' exact rolling radius including slip in sim',()=>{
   const c=grid(car,true);r.step({gas:.12,steer:0,brake:0});
   for(let k=0;k<4;k++){const t=c.wheels[k],ds=t.spin*(k<2?a:b)/(1+t.kappa);ok(Math.abs(ds-63/120)<.00001,'slip travel '+ds)}
 });
}
test('a constant straight does not pulse at 60, 90, 144 or 240 Hz',()=>{
 for(const hz of [60,90,144,240]){
   grid();let prev;
   for(let j=0;j<hz*1.4;j++){
     const f=frame(1/hz),m=f.cars[0],spin=m.wheels[0][0];
     if(j>5){
      const w=(spin-prev)*hz;
      ok(Math.abs(w*.3525-m.v)<.26,'angle discontinuity '+hz+' '+j+' '+w);
      ok(Math.abs(m.wheels[0][14]-w)<2,'bad measured rate');
     }prev=spin;
   }
 }
});
test('blocked wheel remains stationary and clear at speed',()=>{
 apex.init({mode:'time',options:{manual:true,weather:'rain',compound:'soft',tuning:{sim:true,abs:false,tc:false}}});
 r.state='running';r.count=0;r.time=30;Object.assign(r.me,{s:1660,v:63,gear:6,x:0});
 frame(.19,{brake:1});
 const a=frame(.1,{brake:1}),v=frame(.1,{brake:1});
 ok(v.cars[0].v>35&&a.cars[0].wheels[0][10]===1&&v.cars[0].wheels[0][10]===1,'wet braking did not lock');
 ok(v.cars[0].wheels[0][14]===0&&v.cars[0].wheels[0][0]===a.cars[0].wheels[0][0],'locked wheel rotated');
});
test('tyre failure has a finite collapse phase and survives pause and rewind',()=>{
 const c=grid();frame(.13);
 c.wheels[2].wear=1;
 const a=frame(.075),one=a.cars[0].wheels;
 ok(one[2][15]>0&&one[2][15]<.98&&one[0][15]===0,'instant collapse '+one[2][15]);
 const paused=frame(.05,{actions:['P']}),hold=frame(.1);
 ok(paused.cars[0].wheels[2][15]===hold.cars[0].wheels[2][15]&&hold.cars[0].wheels[2][14]===0,'motion under pause');
 const b=frame(.18,{actions:['P']});ok(b.cars[0].wheels[2][15]>.99,'did not settle');
 const back=frame(.12,{rewind:true});
 ok(!back.cars[0].wheels[2][8]&&back.cars[0].wheels[2][15]===0,'stale flat');
});
test('star lap inner and outer wheels use different path lengths through a turn',()=>{
 apex.init({mode:'time',options:{vehicle:'ferrari'}});apex.act('O');
 let a=r.me.wheels.map(t=>t.spin);
 for(let i=0;i<9*120;i++)r.step({});
 const w=r.me.wheels;ok(Math.abs(w[1].spin-w[0].spin)>1,'both fronts rotate together');
});
if(errs.length)throw Error(errs.length+' of '+(counts.length+errs.length)+' wheel checks\n'+errs.join('\n'));
return counts.length+' rolling checks passed';
})()
