import {mod,clamp,frame,LEN,halfRoad,hasCurb,wallAt,isPit,onCircuit,circuit,gravelStart,ramp} from './track.js';
import {edgeSection} from './shoulder.js';
import hubs from './hubs.json' with {type:'json'};
import {waterAt} from './conditions.js';

export const surfaces={
 track:{name:'赛道沥青',mu:1.96,resistance:.20,wet:.71},
 paint:{name:'标线',mu:1.59,resistance:.22,wet:.49},
 curb:{name:'路肩',mu:1.38,resistance:.88,wet:.55},
 concrete:{name:'混凝土',mu:1.27,resistance:.78,wet:.59},
 apron:{name:'维修区边道',mu:1.47,resistance:.50,wet:.67},
 grass:{name:'草地',mu:.53,resistance:4.9,wet:.61},
 gravel:{name:'砂石',mu:.71,resistance:7.4,wet:.86}
};
// Cache geometry per track. A classification should not traverse the circuit's corners per contact.
const cache=new Map();
let edge;
onCircuit(()=>{
 if(!cache.has(circuit.id)){
   const rows=[];
   for(let s=0;s<LEN;s+=2){
     const curb=hasCurb(s),pits=isPit(s);
     for(const side of [-1,1])rows.push(edgeSection(circuit,s,side,curb,pits,wallAt(s,side),gravelStart));
   }
   cache.set(circuit.id,rows);
 }
 edge=cache.get(circuit.id);
});
export function surfaceAt(s,x){
 const r=Math.abs(x);
 if(r<halfRoad-.48)return 'track';
 if(circuit.id==='daytona'){
    if(x< -halfRoad)return 'apron';
    const y=x+halfRoad;
    return Math.abs(y-.074)<=.071||Math.abs(y-.376)<=.071||Math.abs(x-halfRoad+.095)<=.05?'paint':'track';
 }
 const row=edge[2*Math.floor(mod(s)*.5)+(x>0?1:0)];
 if(row.paint&&Math.abs(r-halfRoad+.25)<=.09)return 'paint';
 if(r<=halfRoad)return 'track';
 if(row.curb&&r<=halfRoad+1.04)return 'curb';
 return row.base==='concrete'&&r>gravelStart?'gravel':row.base;
}
export function rolling(road,v){
  // Loose surfaces offer less ploughing resistance at walking pace, so a driver can rejoin.
  return road.resistance*((road===surfaces.gravel||road===surfaces.grass)?
    (.12+.88*ramp(0,22,v))/(1+.00014*v*v):1);
}
export const wheelHubs=model=>hubs[model.key||model.vehicle]||hubs.ferrari;
export function advanceCasing(c,dt){
 const hubs=wheelHubs(c);
 for(let j=0;j<4;j++){
   const t=c.wheels[j];
   // A rapidly vented tyre settles on the rim over several physics steps.
   const elapsed=t.airLoss=t.flat?Math.min(.21,(t.airLoss||0)+dt):0;
   const u=elapsed/.21;
   t.collapse=u*u*(3-2*u);
   t.radius=hubs[j][2]*(1-.267*t.collapse);
   t.lastSpin=t.spin;
 }
}
// Advance passive wheels along different inside and outside arc lengths.
export function coastWheel(t,step,turn=0,offset=0){
 t.spin+=(step-turn*offset)/t.radius;
}
export function placeContact(t,c,hub,k,cs,sn,field){
   const ax=hub[0],off=hub[1];
   const fore=ax*cs-off*sn,side=ax*sn+off*cs;
   const along=fore/Math.max(.45,1-k*(c.x+side));
   const x=c.x+side-.5*k*along*fore,s=c.s+along;
   t.onRoadX=x;t.onRoadS=s;
   t.surface=surfaceAt(s,x);
   t.water=field?waterAt(field,s,x):c.water??0;
   if(t.surface==='curb')c.curb=true;
}
export function locateWheels(c,model,field){
   const row=wheelHubs(model),cs=Math.cos(c.yaw),sn=Math.sin(c.yaw),k=frame(c.s).k;
   c.curb=false;
   for(let i=0;i<4;i++)placeContact(c.wheels[i],c,row[i],k,cs,sn,field);
}
