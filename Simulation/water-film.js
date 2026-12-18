// Optical water is separate from the racing surface. It follows the same fixed
// time steps and flashbacks. A car still carries water after leaving a wet cell.
import {clamp,mod} from './track.js';
const relax=(a,b,seconds,dt)=>a+(b-a)*(1-Math.exp(-dt/seconds));
export function primeWater(c){
  c.film=clamp(.78*c.rain+.22*c.water);
  c.screen=c.rain;
  c.spray=0;
  c.flow=0;
  c.streak=0;
}
function catchSpray(c,other){
  if(other===c||other.pit.stage||other.retired||other.finish||other.v<6||!other.water)return 0;
  const distance=mod(other.s-c.s);
  const span=Math.min(74,other.v*.89+4.3);
  if(distance>span||distance<1.4)return 0;
  const yaw=Math.sin(other.yaw)*Math.min(7,distance*.34);
  const lateral=c.x-other.x+yaw;
  const sigma=1.12+distance*.046;
  const inCloud=Math.exp(-.5*(lateral/sigma)**2);
  const grip=other.compound==='wet'?1:other.compound==='inter'?.91:.78;
  // A wider mist rolls out from both tracks. The floor gives a taller,
  // more central plume whose intensity does not depend on tread grooves.
  const tyreWet=((other.wheels[2].water??other.water)+(other.wheels[3].water??other.water))*.5;
  const tires=tyreWet*grip*inCloud;
  const diffuser=other.water*inCloud*inCloud*clamp((other.v-13)/42);
  return (.64*tires+.72*diffuser)*clamp((other.v-6)/39)*clamp((span-distance)/(span*.59));
}
export function carryWater(c,cars,dt){
  if(!c.water&&!c.rain&&!c.film&&!c.screen&&!c.spray&&(c.id||cars.length===1))return;
  let wake=0;
  if(!c.id&&!c.pit.stage)for(const other of cars)wake+=catchSpray(c,other);
  const v=clamp(c.v/83);
  c.spray=relax(c.spray||0,clamp(wake),wake>(c.spray||0)?.096:.31,dt);
  const surface=clamp(c.water*v*(c.compound==='wet'?1:c.compound==='inter'?.90:.74));
  const body=clamp(.82*c.rain+.31*surface+.37*c.spray);
  c.film=relax(c.film||0,body,body>(c.film||0)?.91:14.4-8.3*v,dt);
  const target=clamp(c.rain*(.83+.17*v)+.61*c.spray);
  c.screen=relax(c.screen||0,target,target>(c.screen||0)?.17:4.35-3.24*v,dt);
  if(c.film<.001&&!body)c.film=0;
  if(c.screen<.001&&!target)c.screen=0;
  if(c.spray<.0001&&!wake)c.spray=0;
  if(c.screen||c.film){
    c.flow+=dt*(.164+v*v*2.07);
    c.streak+=dt*(.295+.83*v+.46*c.spray);
  }
}
