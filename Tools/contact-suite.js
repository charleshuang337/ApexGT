// Exercise the car that is actually stepped by the PC game. No test-only entry points.
(()=>{
const r=apex.race,failures=[],values=[];
function test(label,fn){try{fn();values.push(label)}catch(e){failures.push(label+' '+String(e))}}
function check(pass,msg){if(!pass)throw Error(msg)}
const none={brake:0,gas:0,steer:0};
function start(track='spa',s=1530,x=0,v=45,sim=false,wet=false,vehicle='ferrari'){
  apex.init({mode:'time',options:{manual:true,track,vehicle,weather:wet?'rain':'clear',tuning:{sim}}});
  r.state='running';r.count=0;r.time=19;
  Object.assign(r.me,{s,v,x,aim:x,gear:4,rpm:7600});
  return r.me;
}
function contact(s,x,track='spa',sim=false,wet=false,vehicle='ferrari'){
 const c=start(track,s,x,23,sim,wet,vehicle);
 r.step(none);return c.wheels;
}
function expect(tyres,codes){
 const got=tyres.map(t=>t.surface).join(' ');check(got===codes,got+' expected '+codes)
}
for(const sim of [false,true]){
 const model=sim?'advanced':'classic';
 test(model+' Spa inside tyre tracks a painted kerb',()=>expect(contact(1530,7.33,'spa',sim),'track curb track curb'));
 test(model+' Spa four on grass',()=>expect(contact(1650,9.3,'spa',sim),'grass grass grass grass'));
 test(model+' La Source sand trap',()=>expect(contact(223,-17.5,'spa',sim),'gravel gravel gravel gravel'));
 test(model+' Kerb outer edge is hard runoff',()=>expect(contact(1530,-9.65,'spa',sim),'concrete concrete concrete concrete'));
 test(model+' Spa merge has no phantom kerb or stripe',()=>expect(contact(347,8,'spa',sim),'track apron track apron'));
 test(model+' Sarthe main straight left grass beside pit',()=>expect(contact(33,-8.3,'sarthe',sim),'grass grass grass grass'));
 test(model+' Sarthe Dunlop non-pit side still has a kerb',()=>expect(contact(453,-6.2,'sarthe',sim),'curb track curb track'));
 test(model+' Daytona two yellow stripes are separated by asphalt',()=>expect(contact(332,-5.1,'daytona',sim),'track track track track'));
 test(model+' Daytona lower apron',()=>expect(contact(540,-7.5,'daytona',sim),'apron apron apron apron'));
 test(model+' Spa tyre contact follows actual F1 front and rear hub centres',()=>expect(contact(1530,6.8,'spa',sim),'track curb track track'));
 test(model+' wheelbase moves front and rear across a 2 m surface boundary',()=>expect(contact(1590,7.6,'spa',sim),'track grass track curb'));
 test(model+' split rolling resistance pulls toward grass',()=>{
   const c=start('spa',1650,7.57,27,sim);for(let i=0;i<12;i++)r.step(none);
   check(c.rate>.001,'coasting yaw '+c.rate);
 });
 test(model+' loose ground changes grip and energy loss',()=>{
   const res=[[1650,0],[1530,-9.65],[1650,-9.65],[347,-17]].map(([s,x])=>{
      const c=start('spa',s,x,23,sim);r.step(none);return [c.wheels[0].mu,(23-c.v)*120]
   });
   const [road,runoff,grass,gravel]=res;
   check(road[0]>runoff[0]&&runoff[0]>grass[0]&&runoff[0]>gravel[0]&&gravel[1]>grass[1]&&grass[1]>runoff[1]&&runoff[1]>road[1],JSON.stringify(res));
 });
 test(model+' wet concrete lower peak grip than dry',()=>{
   check(contact(1530,-9.65,'spa',sim,true)[0].mu<contact(1530,-9.65,'spa',sim,false)[0].mu*.75,'wet grip');
 });
}
test('fully lost front wing costs most of the front aerodynamic load only',()=>{
  const load=front=>{const c=start('spa',1660,0,75);c.damage.front=front;r.step(none);return c.wheels.map(t=>t.load)};
  const a=load(0),b=load(1);
  check(b[0]/a[0]<.53&&Math.abs(a[2]-b[2])<.001&&!r.me.retired,'front/rear load '+JSON.stringify([a,b]));
});
test('nose damage and wing damage are independently tracked',()=>{
 const c=start();check(c.damage.nose===0,'missing nose');c.damage.front=1;
 r.step(none);check(!c.retired&&c.damage.nose===0,'wing falsely retired car');
 c.damage.nose=.91;r.step(none);check(c.retired?.part==='车头','no structural retirement '+JSON.stringify(c.retired));
});
test('pit replaces a wing and tyre without restoring nose, chassis or rear wing',()=>{
 const c=start();Object.assign(c.damage,{front:1,nose:.46,rear:.13,body:.28});c.wheels[1].flat=true;
 Object.assign(c.pit,{stage:'box',replacingWing:true,duration:7,remain:.001,next:'hard'});r.step(none);
 check(c.damage.front===0&&c.damage.nose===.46&&c.damage.rear===.13&&c.damage.body===.28&&!c.wheels[1].flat&&c.compound==='hard',JSON.stringify(c.damage));
});
test('hard frontal impact fails the nose rather than retiring for a broken wing',()=>{
 const c=start('spa',104,1,50);
 for(let n=0;n<445&&!c.retired;n++)r.step({...none,gas:1});
 check(c.damage.front===1&&c.damage.nose>=.9&&c.retired?.part==='车头','frontal crash '+JSON.stringify([c.damage,c.retired?.part]));
});
if(failures.length)throw Error(failures.length+' failures from '+(values.length+failures.length)+' checks\n'+failures.join('\n'));
return values.length+' tyre, surface and independent damage checks passed';
})()
