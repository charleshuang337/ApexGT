// Only the simulation F1 uses this advisory. It predicts what the contact
// patches can support, never writes steering, acceleration or vehicle state.
import {clamp,mod,circuit,route,gradeAt} from './track.js';
import {tyres,tyreGrip,waterGrip,frontEfficiency} from './physics.js';
import {lineCurvature,stretch,offset} from './sprint.js';
import {aeroSetting} from './chassis.js';
import {loadScale,cornerCoefficient,platform,brakeLimit} from './formula.js';
import {waterAt} from './conditions.js';
import {spec} from './vehicles.js';

const maximum=390/3.6,grid=[0,26,48,66,80,94,maximum],squared=grid.map(x=>x*x);
const trackCache=new Map(),forecasts=new WeakMap();
const quantize=x=>Math.round(x*200);
const pressure=(compound,t)=>tyreGrip(compound,t)*(t.flat?1:t.inflation??1);

function geometry(at){
 const i=mod(Math.round(at));
 let cache=trackCache.get(circuit.id);
 if(!cache){cache=[];trackCache.set(circuit.id,cache)}
 if(cache[i])return cache[i];
 // The car cannot follow a curvature spike one metre long. Average over
 // a shorter distance at a hairpin than at a fast change of direction.
 const span=clamp(Math.round(1.85/Math.sqrt(Math.max(.001,Math.abs(lineCurvature[i])))),7,26);
 const h=Math.round(span*.5);
 const k=(lineCurvature[mod(i-span)]+lineCurvature[mod(i-h)]+lineCurvature[i]+lineCurvature[mod(i+h)]+lineCurvature[mod(i+span)])*.2;
 const p=route[i],bend=Math.abs(k),bank=Math.sin(p.bank);
 return cache[i]={s:i,bend,demand:bend*Math.cos(p.bank),tilt:9.81*bank*Math.sign(k),
   crown:(gradeAt(i+17)-gradeAt(i-17))/(34*(1+p.grade**2)**1.5),
   bank:-k*bank,slope:p.grade,stretch:stretch[i]};
}
function reserve(front,axle,coefficient,shift,loadBias){
 const move=clamp(shift*loadBias,-.413*axle,.413*axle);
 const inboard=axle*.5-move,outboard=axle*.5+move;
 return coefficient*(loadScale(inboard,front)*inboard+loadScale(outboard,front)*outboard);
}
function capacity(c){
 const b=c.rig,m=spec(c),wing=aeroSetting(b,m);
 const effF=frontEfficiency(c),effR=(1-.47*c.damage.rear)*(1-.18*c.turbulence);
 const tyre=tyres[c.compound],w=c.wheels;
 const front=.5*m.grip*(pressure(tyre,w[0])+pressure(tyre,w[1]));
 const rear=.5*m.grip*(pressure(tyre,w[2])+pressure(tyre,w[3]));
 const fade=1-.21*clamp((Math.max(...b.disc)-890)/320);
 const key=[circuit.id,c.compound,quantize(front),quantize(rear),quantize(effF),quantize(effR),b.trim,b.balance,b.spring,b.bias,quantize(fade)].join('/');
 const last=forecasts.get(c);
 if(last&&last.key===key)return last;
 const dry=squared.map(z=>{
   const force=cornerCoefficient*m.aero*wing.volume*z;
   const squat=Math.min(27,force*.559/(.61*b.stiffness));
   // Plan for closed wings, because braking cancels straight mode.
   const aero=platform(force,wing,0,squat,0,0,0);
   const f=9.81*b.weight+aero.front*effF,r=9.81*(1-b.weight)+aero.rear*effR;
   const shift=(f+r)*1.67*b.cg/b.width;
   const fx=reserve(true,f,front,shift,b.weight+.044);
   const rx=reserve(false,r,rear,shift,1-b.weight-.044);
   const lateral=.963*Math.min(fx/b.weight,rx/(1-b.weight));
   const line=brakeLimit*m.brake*fade,bias=b.bias*.01;
   const shiftF=Math.min(line,fx+rx)*b.cg/b.span;
   const frontCap=reserve(true,f+shiftF,front,0,0);
   const rearCap=reserve(false,Math.max(.14,r-shiftF),rear,0,0);
   const brake=Math.min(frontCap,line*bias)+Math.min(rearCap,line*(1-bias));
   return {lateral,brake,drag:.00099*m.drag*.95*wing.drag*z};
 });
 const item={key,dry,wet:[],compound:c.compound,forecast:null};
 forecasts.set(c,item);return item;
}
function table(data,climate,road){
 const bucket=Math.round(100*waterAt(climate,road.s,offset[road.s]));
 if(!data.wet[bucket])data.wet[bucket]=data.dry.map(({lateral,brake,drag},j)=>{
   const grip=waterGrip(data.compound,bucket/100,grid[j]);
   return [lateral*grip,brake*grip,drag,1.58*grip];
 });
 return data.wet[bucket];
}
function allowable(road,tab){
 if(road.bend<.0008)return maximum;
 let prior=tab[0][0]-road.tilt;
 for(let j=1;j<grid.length;j++){
   const v2=squared[j],extra=clamp(road.crown*v2,-6.5,18.5)+road.bank*v2;
   const diff=tab[j][0]+tab[j][3]*extra-road.tilt-road.demand*v2;
   if(diff<=0){
     const t=clamp(prior/Math.max(.001,prior-diff));
     return Math.sqrt(squared[j-1]+(v2-squared[j-1])*t);
   }
   prior=diff;
 }
 return maximum;
}
function slowing(tab,speed,road){
 let i=1;
 while(i<grid.length-1&&speed>grid[i])i++;
 const a=tab[i-1],b=tab[i],u=clamp((speed-grid[i-1])/(grid[i]-grid[i-1]));
 const q=a[1]+(b[1]-a[1])*u,d=a[2]+(b[2]-a[2])*u;
 return Math.max(.9,.9*q+d+9.81*road.slope);
}
// A short rolling speed envelope. Cache only forecast data, so restoring
// a snapshot never reuses pedal history or lap state from the future.
export function advisory(c,climate,turn=null){
 const data=capacity(c),clock=climate.tick||0;
 if(turn){
    if(data.go===turn[1]&&data.tick===clock)return data.target;
    let limit=maximum;
    const centre=turn[0];
    for(let s=centre-55;s<=centre+55;s+=5){
       const lane=geometry(s);
       limit=Math.min(limit,allowable(lane,table(data,climate,lane)));
    }
    data.go=turn[1];data.tick=clock;
    return data.target=Math.min(spec(c).max,Math.floor(limit*3.6));
 }
 const start=Math.floor(c.s/12)*12;
 if(data.forecast&&data.origin===start&&data.phase===clock)return data.forecast;
 const dx=6,values=new Float64Array(128);
 let ahead=maximum;
 for(let j=values.length-1;j>=0;j--){
   const lane=geometry(start+j*dx),tab=table(data,climate,lane);
   const allowed=allowable(lane,tab);
   if(ahead<maximum){
     const used=allowed<maximum?(ahead/Math.max(1,allowed))**2:0;
     const room=Math.sqrt(Math.max(.14,1-used*used));
     const decel=slowing(tab,ahead,lane);
     ahead=Math.sqrt(ahead*ahead+2*dx*lane.stretch*room*decel);
   }
   values[j]=ahead=Math.min(allowed,ahead);
 }
 data.origin=start;data.phase=clock;
 const at=s=>{
    const u=clamp((s-start)/dx,0,values.length-1.01),i=Math.floor(u);
    return values[i]+(values[i+1]-values[i])*(u-i);
 };
 return data.forecast={key:data.key+'/'+start+'/'+clock,at,
   sample(s){
      const limit=at(s);
      return {offset:offset[mod(Math.floor(s))],braking:at(s+12)<limit-.33,limit};
   }};
}
