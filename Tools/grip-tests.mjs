// Behavior gates, evaluated on the actual contact solver. No car position
// correction is allowed in the on-circuit tests. Pass --baseline for v2.2.
import assert from 'node:assert/strict';
import {mkdirSync,writeFileSync} from 'node:fs';
import {steady,contact,run,study} from './grip-bench.mjs';
const old=process.argv.includes('--baseline');
const results=[],extra={};
function guard(name,f){
 try{f();results.push({name,ok:true})}catch(e){results.push({name,ok:false,error:e.message})}
}
const check=(v,msg)=>assert.ok(v,msg);
const stats=study();
guard('rear drive cannot grow when only lateral demand increases',()=>{
 for(const q of stats.samples){
  check(q.fx>=0&&q.fx<=2.006,'delivered '+q.fx.toFixed(3)+' for demand 2.0 at '+q.steer+' deg');
  if(q.steer<=3)check(q.fx>=1.97,'lost torque before saturation');
 }
});
guard('a turned wheel cannot create extra brake torque',()=>{
 for(const q of stats.stops)check(q.fx>=-2.006&&q.fx<=0,'brake '+q.fx.toFixed(3)+' on command -2.0 at '+q.steer);
});
guard('combined forces stay inside the contact circle',()=>{
 for(const f of [0,1.4,3,6,8,14])for(const brake of [false,true])for(const a of [-11,-5,0,5,11]){
   const v=contact(a,f,brake);
   check(Number.isFinite(v.fx+v.fy+v.slip)&&Math.hypot(v.fx,v.fy)<8.0001,'combined force above tyre limit');
   check((a===0||Math.sign(v.fy)===Math.sign(a)||Math.abs(v.fy)<.02),'uncommanded reversal');
 }
});
guard('slow corner grip is mechanical and has a progressive limit',()=>{
 const light=steady(80,4,.28),tight=steady(80,8,.28),extra=steady(80,12,.28);
 check(!tight.spin&&light.holdG>.7&&tight.holdG>1.33&&tight.holdG<2.3,'unrealistic 80 km/h load');
 check(!extra.spin&&extra.holdG>tight.holdG*.92&&extra.holdG<tight.holdG*1.42,'no usable plateau');
});
for(const [V,angle,gas,min,max] of [[150,5,.57,2.1,3.5],[240,3,.59,3.45,5.05],[300,2.5,.66,4,5.85]]){
 guard('load and release at '+V+' km/h',()=>{
  const a=steady(V,angle,gas);
  check(!a.spin&&a.maxBeta<7.5,'sideslip exceeded limit at '+a.maxBeta.toFixed(2)+' deg');
  check(a.holdG>min&&a.holdG<max,'sustained acceleration '+a.holdG.toFixed(2)+' g');
  check(Math.abs(a.residual)<.07&&Math.abs(a.after)<.74,'car does not settle after unwinding');
 });
}
guard('high-speed tyre saturation cannot produce unbounded flat-road lateral acceleration',()=>{
 const a=stats.rows.filter(q=>q.V===300);
 check(a.every(q=>q.maxG<6.05),'peak '+Math.max(...a.map(q=>q.maxG)).toFixed(2)+' g');
});
guard('rear torque still matters at the T1 exit with and without TC',()=>{
 const drive=(tc,hard)=>run(150,520,65,(c)=>({gas:c.s<239?.184:Math.min(1,.184+(c.s-239)*(hard?.034:.009)),boost:c.s>238}),{tc});
 const assisted=drive(true,true),full=drive(false,true),patient=drive(false,false);
 extra.hairpin={assisted,full,patient};
 check(assisted.passed&&assisted.maxV>215&&assisted.beta<9,'assisted exit sideslip '+assisted.beta.toFixed(2)+' at '+assisted.at.toFixed(1));
 check(patient.passed&&patient.beta<10&&patient.maxV>207,'progressive input failed '+patient.beta.toFixed(2));
 check(assisted.tc>.05&&full.tc===0&&full.peakSlip>assisted.peakSlip+.015,'no independent traction control');
 check(full.peakSlip>patient.peakSlip+.005||full.beta>patient.beta+.22,'early application has no downside');
});
guard('full-throttle Spa valley, crest and acceleration without magic speed clamps',()=>{
 const a=stats.straight,b=stats.plain;
 check(a.passed&&a.mx<5&&b.passed,'unable to negotiate elevation changes');
 check(a.bands.valley.max>=307&&a.bands.valley.max<=339,'valley '+a.bands.valley.max.toFixed(1));
 check(a.bands.crest.min>=283&&a.bands.crest.min<=316&&a.bands.valley.max-a.bands.crest.min>9,'crest '+a.bands.crest.min.toFixed(1));
 check(a.bands.kemmel.max>311&&a.bands.kemmel.max<351,'Kemmel top '+a.bands.kemmel.max);
 const t200=a.gates[200]-a.gates[100],t300=a.gates[300]-a.gates[100];
 check(t200>1.72&&t200<2.43&&t300>4.82&&t300<6.08,'exit times '+t200.toFixed(2)+' / '+t300.toFixed(2));
 check(a.gates[250]+.30<b.gates[250]&&a.maxV>b.maxV+2,'boost has no acceleration advantage');
});
guard('the fast double left has a limit, with stable runs below it',()=>{
 const good=stats.pouhon.filter(p=>p.v<=250);
 check(good.every(p=>p.passed&&p.mx<4.6&&p.beta<7.5),'failed to hold fast left');
 const fast=stats.pouhon.find(p=>p.v===290);
 check(!fast.passed||fast.mx>5||fast.minV<267,'no loss of line near 290 km/h');
});
guard('front loss, dirty air and wrong wet tyre reduce cornering reserve',()=>{
 const a=stats.clean,b=stats.dirty,c=stats.missing;
 check(!a.spin&&!b.spin&&!c.spin,'insufficient stability on corner entry');
 check(a.holdG>b.holdG&&b.holdG>c.holdG&&c.holdG<a.holdG*.72,'unresponsive front wing');
 check(!stats.wet.spin&&stats.wet.holdG<a.holdG&&
 (stats.wrong.spin||stats.wrong.holdG<.80*stats.wet.holdG),'no weather response');
});
guard('tyre loads respond to the moving aero platform and trim',()=>{
 const l=steady(240,0,.54),a=stats.clean,high=stats.trim,low=stats.low;
 check(high.loadFront>a.loadFront&&a.loadFront>low.loadFront&&a.holdG>low.holdG,'aero setting not working');
 check(Math.abs((l.loadFront+l.loadRear)-(a.loadFront+a.loadRear))>.005,'ride and slip have zero aerodynamic effect');
 check(stats.drag.loadFront<a.loadFront*.86&&stats.drag.loadRear<a.loadRear*.86,'active mode not visible at both axles');
});
guard('the steering response remains left/right symmetric on identical surfaces',()=>{
 for(const v of [75,135,250,300]){
  const a=steady(v,1.27,.4),b=steady(v,-1.27,.4);
  check(!a.spin&&!b.spin&&Math.abs(a.holdG+b.holdG)<.001,'asymmetric response at '+v);
 }
});
for(const t of results)console.log(t.ok?'PASS':'FAIL',t.name,t.error||'');
const failures=results.filter(t=>!t.ok);
mkdirSync('Checks',{recursive:true});
writeFileSync('Checks/grip-'+(old?'220':'230')+'-test.json',JSON.stringify({results,extra},null,1));
console.log(results.length-failures.length+'/'+results.length+' physics checks');
if(failures.length)process.exitCode=1;
