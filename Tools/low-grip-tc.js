// Applied engine torque, not steering, should respond to a major loss of
// adhesion. These synthetic G920 inputs also cover the original doublet.
(()=>{
 const {init,race:r}=apex;
 const check=(ok,reason)=>{if(!ok)throw Error(reason)};
 function drive(speed,tc,tyre,weather,amp=2.3){
  init({introVersion:1,mode:'practice',quality:1,controls:{mode:'wheel',wheel:{manual:true,range:360,source:900,feedback:80}},options:{minutes:5,manual:true,track:'spa',weather,compound:tyre,tuning:{sim:true,tc}}});
  r.state='running';r.time=60;r.count=0;const c=r.me;
  Object.assign(c,{s:1640,v:speed,x:0,aim:0,gear:7});c.rig.ratio=7;
  const dt=[.0086,.0135,.0064,.0093,.0186,.0102,.0089,.0124];
  let peak=0,cut=0,slide=0,turn=0;
  const hands=[];
  for(let i=0;i<414;i++){
    const u=Math.max(0,Math.min(1,(i-80)/240));
    const wheel=amp/450*Math.sin(2*Math.PI*u)*Math.cos(4*Math.PI*u);
    const f=JSON.parse(apexFrame(JSON.stringify({dt:dt[i%8],wheelConnected:true,wheel,gas:1,boost:i>=89&&i<274})));
    hands.push(f.controls.applied);
    peak=Math.max(peak,Math.abs(f.cars[0].x));cut=Math.max(cut,c.rig.tcMod);
    slide=Math.max(slide,Math.abs(Math.atan2(c.lateral,c.v)*180/Math.PI));
    turn=Math.max(turn,Math.abs(c.angle));
    if(c.off||c.retired||c.blocked)break;
  }
  return {peak,cut,slide,turn,power:c.power,rate:c.rate,off:c.off,frames:hands.length,hands};
 }
 const risky=drive(86,true,'medium','rain'),unrestricted=drive(86,false,'medium','rain');
 check(risky.peak<5&&risky.cut>.1,'wet slick TC margin insufficient '+risky.peak+' / '+risky.cut);
 check(Math.abs(unrestricted.peak-6.13476)<.006&&!unrestricted.cut,'TC-off steering or motor torque changed');
 check(risky.power>unrestricted.power+.01,'intervention did not conserve energy');
 check(JSON.stringify(risky.hands)===JSON.stringify(unrestricted.hands),'steering input modified');
 const wet=drive(86,true,'wet','rain'),dry=drive(86,true,'medium','clear'),neutral=drive(86,true,'medium','rain',0);
 check(Math.abs(wet.peak-1.5204)<.02&&Math.abs(dry.peak-1.6479)<.02,'matched tyres changed');
 check(neutral.turn<1e-8&&Math.abs(neutral.rate)<1e-8,'TC steered the car');
 let worst=0;
 for(const speed of [48,57,66,74,80,86,94])for(const amp of [2.3,-2.3]){
   const a=drive(speed,true,'medium','rain',amp);
   check(a.frames===414&&!a.off&&a.slide<1.5&&a.peak<5,'low grip instability '+[speed,amp,a.peak,a.slide]);
   worst=Math.max(worst,a.peak);
 }
 return JSON.stringify({wet:wet.peak,medium:risky.peak,unassisted:unrestricted.peak,dry:dry.peak,worst,intervention:risky.cut});
})()
