import {drizzleStart,drizzlePlan} from './conditions.js';
import {locateWheels,coastWheel,wheelHubs} from './ground.js';
import {route,corners,mod,LEN,clamp,lerp,circuit,onCircuit,point,ramp} from './track.js';
import {paceBand,waterGrip,filmAt,waterDrag,roadGrip,tyreGrip,tyres,conditionTyre,surfaceAt,AERO,propulsion,dragForce} from './physics.js';
import {CUTSCENE} from './retirement.js';
import {spec} from './vehicles.js';

// A continuous outside-apex-outside line. Measure distances and curvature along
// that line, rather than using centreline metres or teleporting to the next turn.
export let offset;
let path,curves,stretch;
export {curves as lineCurvature,stretch};
const plans=new Map();
onCircuit(()=>{
offset=new Float32Array(LEN);path=[];curves=[];stretch=[];plans.clear();
for(const [s,id,,sign] of corners){
  if(circuit.id==='daytona')continue;
  const hairpin=circuit.id==='spa'?id===1||id>=18:Math.abs(route[s].k)>.026||id>=18;
  const width=hairpin?19:Math.abs(route[s].k)>.011?31:51;
  const high=circuit.id==='spa'&&id>=2&&id<=4;
  for(let j=-4*width;j<=4*width;j++){
    const u=j/width;
    offset[mod(s+j)]+=sign*(high?1.22:hairpin?1.45:2.35)*
      (1.47*Math.exp(-u*u*.5)-.74*Math.exp(-((u+2)**2)*.52)-.59*Math.exp(-((u-2)**2)*.6));
  }
}
for(let i=0;i<LEN;i++){
  if(circuit.id==='daytona')offset[i]=-2.1-1.44*Math.sin(2*Math.PI*i/LEN*2-1.76);
  const [x,,z]=point(i,offset[i]);
  path.push([x,z]);
}
const tangent=i=>{
  const a=path[mod(i-3)],b=path[mod(i+3)];
  return Math.atan2(b[0]-a[0],a[1]-b[1]);
};
for(let i=0;i<LEN;i++){
  const a=path[i],b=path[mod(i+1)];
  stretch.push(Math.hypot(a[0]-b[0],a[1]-b[1]));
}
for(let i=0;i<LEN;i++){
  const delta=tangent(i+7)-tangent(i-7);
  curves.push(Math.atan2(Math.sin(delta),Math.cos(delta))/(14*stretch[i]));
}
});
function deployment(v,s){
  if(circuit.id==='sarthe')return v.hybrid&&((s>1910&&s<3150)||(s>4210&&s<4900)||(s>7700&&s<8680)||(s>10120&&s<10900));
  if(circuit.id==='daytona')return v.hybrid&&s>1420&&s<2530;
  return v.hybrid&&(s<160||s>1200&&s<2175||s>3220&&s<3570||s>5070&&s<6450||s>6695);
}
function buildPlan(v,weather){
  const traction=roadGrip(weather),a=traction*1.96*v.grip*(v.attack??1);
  const top=v.max/3.6;
  const film=traction===drizzlePlan?drizzleStart:1;
  const grip=curves.map((k,i)=>{
    const bank=-Math.sign(k)*route[i].bank;
    const recovery=traction*(1.96*v.grip+4.05*v.aero);
    const forceLimit=9.81*(recovery+Math.sin(bank))/Math.max(.0001,Math.abs(k)*(Math.cos(bank)-.74*a*Math.max(0,Math.sin(bank))));
    const oval=circuit.id==='daytona';
    const lateral=9.81*(a*Math.cos(bank)+Math.sin(bank))/Math.max(.0001,Math.abs(k)*(Math.cos(bank)-a*Math.sin(bank)*(oval?.72:1))-AERO*v.aero*a*(oval?.695:.884));
    return Math.min(top,Math.sqrt(circuit.id==='daytona'?Math.min(forceLimit,lateral):lateral));
  });
  const speeds=grip.slice();
  for(let i=LEN*2-1;i>=0;i--){
    const j=i%LEN,s=speeds[(j+1)%LEN];
    const brake=traction*(18.8*v.brake+.0048*v.aero*s*s)*.975+dragForce(v,s,0)+(traction<1?film*waterDrag(s):0)+route[j].grade*9.81;
    const room=Math.sqrt(Math.max(.12,1-(s/grip[j])**4));
    speeds[j]=Math.min(speeds[j],Math.sqrt(s*s+2*brake*stretch[j]*(grip[j]===top?1:room)));
  }
  const brakingEnvelope=speeds.slice();
  for(let i=0;i<LEN*2;i++){
    const j=i%LEN,k=mod(j-1),s=speeds[k];
    const engine=propulsion(v,s,deployment(v,k));
    const resistance=dragForce(v,s,0)+(traction<1?film*waterDrag(s):0)+.2*(1+s*s*.00022)+route[k].grade*9.81;
    const force=Math.min(engine,a*(6.2+.53*AERO*v.aero*s*s));
    speeds[j]=Math.min(speeds[j],Math.sqrt(Math.max(5,s*s+2*(force-resistance)*stretch[k])));
  }
  const time=speeds.reduce((sum,s,i)=>sum+stretch[i]/s,0);
  return {speeds,time,brakingEnvelope};
}
export function planForModel(model,weather){
  const key=model.key+':'+roadGrip(weather);
  if(!plans.has(key))plans.set(key,globalThis.apexPace?.(circuit.id,model.key,roadGrip(weather),LEN,'ace')||buildPlan(model,weather));
  return plans.get(key);
}
export function racingLine(model,s,weather){
  const i=mod(Math.floor(s)),{speeds,brakingEnvelope}=planForModel(model,weather);
  return {offset:offset[i],braking:speeds[mod(i+4)]<speeds[i]-.34,limit:brakingEnvelope[i]};
}

// Compare with the brake-limited entry speed, not the AI's acceleration out of a turn.
export function guideScale(c){
  const compound=tyres[c.compound];
  const grip=c.wheels.reduce((sum,t)=>sum+tyreGrip(compound,t)*(c.rig&&!t.flat?t.inflation??1:1),0)/(4*1.96);
  const aero=1-.265*c.damage.front-.1*(c.damage.nose||0)-.12*c.damage.rear-.07*c.turbulence;
  const trim=c.rig?(1.+.013*c.rig.trim*clamp(spec(c).aero*1.2,.14,1.)*clamp(c.v/60))*(1.-.004*Math.abs(c.rig.balance)):1.;
  return Math.sqrt(clamp(grip,.25,1.072))*aero*trim;
}
export function guideColor(speed,limit,top,scale=1,star=false){
  const clear=star?[.075,.67,1]:[.015,1,.36];
  // A top speed on a straight is not a braking instruction, even while drafting.
  if(limit>=top-.01||speed<1)return clear;
  const target=limit*scale;
  const margin=clamp(target*.105,2.8,8);
  const urgency=clamp(1+(speed-target)/margin,0,2);
  const yellow=[1,.72,.012],red=[1,.006,.018];
  const from=urgency<.85?clear:yellow,to=urgency<.85?yellow:red;
  const f=urgency<.85?ramp(.08,.85,urgency):ramp(.85,1.38,urgency);
  return from.map((v,i)=>lerp(v,to[i],f));
}
export function qualifyingLine(c,cars,dt,demo=false,field=null){
  const model=spec(c),{speeds:plan,brakingEnvelope}=planForModel(model,paceBand(c));
  const pos=mod(c.s),i=Math.floor(pos),j=mod(i+1),p=route[i],f=pos-i;
  const skill=demo?1:.957+.043*c.id/(cars.length-1);
  const mu=c.wheels.reduce((n,t)=>n+tyreGrip(tyres[c.compound],t),0)/4;
  const limit=Math.sqrt(clamp(mu/1.96,.51,1.03))*(1-c.damage.front*.265-.1*(c.damage.nose||0)-c.damage.rear*.12-c.turbulence*.07);
  let goal=lerp(plan[i],plan[j],f)*skill*lerp(1,limit,clamp(Math.abs(curves[i])*108));
  const flats=c.wheels.filter(t=>t.flat).length;
  if(flats)goal=Math.min(goal,25/Math.sqrt(flats));
  if(c.blue)goal=Math.min(goal,Math.max(8,c.blue.speed*.78));
  let near=!!c.blue,roomLeft=-7,roomRight=7;
  for(const other of cars){
    if(other===c||other.finish||other.retired?.elapsed>=CUTSCENE||other.pit.stage)continue;
    const gap=mod(other.s-c.s);
    if(gap<34||other.blue?.id===c.id)near=true;
    if(gap<10||gap>LEN-8){
      if(other.x>=c.x)roomRight=Math.min(roomRight,other.x-2.42);
      else roomLeft=Math.max(roomLeft,other.x+2.42);
    }
    if(gap<Math.max(12,(c.v-other.v)*.9)&&Math.abs(other.x-c.x)<2.34)
      goal=Math.min(goal,other.v+Math.max(0,gap-7));
  }
  const v=c.v;
  c.contact=Math.max(0,c.contact-dt);
  const turn=lerp(curves[i],curves[j],f);
  const resistance=(c.water||0)*waterDrag(v)+flats*(1.1+.003*v*v)+dragForce(model,v,c.tow)+.2*(1+v*v*.00022)+p.grade*9.81;
  const slope=(plan[j]-plan[i])*v/stretch[i]*skill;
  const desired=(goal-v)*(c.blue||flats?1:5)+(c.blue||flats?0:slope);
  const deploy=deployment(model,i)&&desired+resistance>propulsion(model,v,false)+.12&&v>22&&c.power>.002;
  c.boost=model.manualERS&&deploy;
  const engine=propulsion(model,v,deploy)*(1-.43*c.damage.body);
  const traction=waterGrip(c.compound,c.water,v);
  const motor=traction<1?Math.min(engine,mu*model.grip*traction*(6.2+.53*AERO*model.aero*v*v)):engine;
  const brakes=traction*(18.8*model.brake+.0048*model.aero*v*v)*limit;
  c.gas=clamp((desired+resistance)/Math.max(.1,motor));
  c.brake=clamp(-(desired+resistance)/brakes);
  // Stay flat when the speed is power-limited, with room to brake for
  // the next bend. Allow for traffic, tyre condition and reduced downforce.
  if(!near&&!flats&&v<brakingEnvelope[i]*skill*limit-.28&&plan[i]<brakingEnvelope[i]-.1){
    c.gas=1;c.brake=0;
  }
  if(c.brake>.08&&!c.braking)c.brakeStart=c.s;
  c.braking=c.brake>.08;
  c.acc=c.gas*motor*(1-(c.mechanical?.reduction||0))-c.brake*brakes-resistance;
  c.v=clamp(v+dt*c.acc,0,model.max/3.6*1.052);
  c.power=model.hybrid?clamp(c.power+dt*(deploy?-.04:c.brake*.14+.005)):0;
  const target=lerp(offset[i],offset[j],f);
  const derivative=(offset[j]-offset[i])*c.v/stretch[i];
  let correction=near?clamp((c.aim-c.x)*3.7,-6,6):derivative+(target-c.x)*4.7;
  if(roomLeft>-7||roomRight<7)correction=clamp(correction,(roomLeft-c.x)*4,(roomRight-c.x)*4);
  c.shunt*=Math.exp(-dt*6);
  c.side=lerp(c.side,correction+c.shunt,1-Math.exp(-dt*(near?9:23)));
  c.x=clamp(c.x+dt*c.side,-6.38,6.38);
  c.yaw=Math.asin(clamp(c.side/Math.max(12,c.v),-.46,.46));
  c.angle=Math.atan((model.open?3.55:2.7)*turn)+turn*v*v*.00022;
  c.latAcc=c.v*c.v*turn;c.steer=clamp(c.angle*6,-1,1);
  const forward=c.v*Math.cos(c.yaw);
  c.s+=dt*forward/Math.max(.72,1-c.x*p.k*Math.cos(p.bank));
  c.distance+=c.v*dt;
  locateWheels(c,model,field);
  const hubs=wheelHubs(model);
  for(let i=0;i<4;i++){
    const t=c.wheels[i];
    t.mu=tyreGrip(tyres[c.compound],t)*model.grip*waterGrip(c.compound,t.water,v,t.surface);
    t.load=(9.81+AERO*model.aero*v*v)*.25;
    coastWheel(t,v*dt,v*turn*dt,hubs[i][1]);
    t.usage=clamp(Math.hypot(c.latAcc,c.acc)/(4*t.load*t.mu));
    t.slip=clamp(t.usage-.9)*1.5;
    conditionTyre(c,t,v,tyres[c.compound],dt);
  }
  return 0;
}
