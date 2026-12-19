// One fixed layout shared with ThirdParty/FormulaContact.h. All fields are
// double precision. Each call is synchronous and uses the same scratch space.
// Surface selection, grade, steering, history, and the clock remain in JS.
import {surfaces,placeContact,rolling} from './ground.js';
const header=56,stride=44;
const d=new Float64Array(header+4*stride);
export function nativePatches(c,b,m,tyre,hubs,armF,armR,throttle,brake,curve,cs,sn,field,dt,checkFailure){
  c.curb=false;
  d[0]=c.v; d[1]=c.angle; d[2]=c.rate;
  d[3]=c.lateral; d[4]=b.frontLoad; d[5]=b.rearLoad;
  d[6]=armF; d[7]=armR; d[8]=b.transferFront;
  d[9]=b.transferRear; d[10]=b.frontG; d[11]=b.rearG;
  d[12]=b.stiffness; d[13]=throttle; d[14]=brake;
  d[15]=b.bias; d[16]=b.frontP; d[17]=b.rearP;
  d[18]=b.tc?1:0; d[19]=b.abs?1:0; d[20]=b.tcHold||0;
  d[21]=b.tcMod; d[22]=b.absMod; d[23]=dt;
  d[24]=b.diffDrive??35; d[25]=b.diffCoast??25; d[26]=b.extra||0;
  d[27]=c.cloud??(c.weather==='clear'?0:1); d[28]=c.wearEnabled!==false?1:0; d[29]=m.grip;
  d[30]=m.wear; d[31]=b.span; d[32]=tyre.opt;
  d[33]=tyre.peak; d[34]=tyre.warm; d[35]=tyre.wear;
  d[36]=tyre.tread||0; d[37]=b.weight;
  for(let i=0;i<4;i++){
    const t=c.wheels[i],k=header+i*stride;
    checkFailure(c,t);
    placeContact(t,c,hubs[i],curve,cs,sn,field);
    const road=surfaces[t.surface];
    d[k+0]=t.side; d[k+1]=hubs[i][1];
    d[k+2]=t.radius; d[k+3]=t.onRoadS||0;
    d[k+4]=t.surface==='curb'?1:t.surface==='grass'?2:t.surface==='gravel'?3:0; d[k+5]=road.mu;
    d[k+6]=road.wet/.71; d[k+7]=rolling(road,c.v);
    d[k+8]=t.water||0; d[k+9]=t.flat?1:0;
    d[k+10]=t.damage; d[k+11]=b.disc[i];
    d[k+12]=t.temp; d[k+13]=t.wear;
    d[k+14]=t.core??(t.temp-5); d[k+15]=t.airTemp??(25+.479*(t.temp-5-25));
    d[k+16]=t.pressure??-1; d[k+17]=t.bump||0;
    d[k+18]=t.bumpV||0; d[k+19]=t.usage||0;
    d[k+20]=t.slip||0; d[k+21]=t.rollSpeed??-1;
    d[k+22]=t.relax||0; d[k+23]=t.kappa||0;
    d[k+24]=t.spin;
  }
  globalThis.apexFormula(d.buffer);
  b.tcHold=d[20]; b.tcMod=d[21]; b.absMod=d[22];
  b.axleNm=d[40]; b.leftNm=d[41]; b.rightNm=d[42];
  b.axleKW=d[43]; b.diff=d[44]; b.deploy=d[45];
  c.skid=d[46]; c.wheelSlip=d[47];
  for(let i=0;i<4;i++){
    const t=c.wheels[i],k=header+i*stride;
    b.disc[i]=d[k+11]; t.temp=d[k+12]; t.wear=d[k+13];
    t.core=d[k+14]; t.airTemp=d[k+15]; t.pressure=d[k+16];
    t.bump=d[k+17]; t.bumpV=d[k+18]; t.usage=d[k+19];
    t.slip=d[k+20]; t.rollSpeed=d[k+21]; t.relax=d[k+22];
    t.kappa=d[k+23]; t.spin=d[k+24]; t.targetPressure=d[k+25];
    t.inflation=d[k+26]; t.rollingLoss=d[k+27]; t.stiffness=d[k+28];
    t.coreFlux=d[k+29]; t.travel=d[k+30]; t.load=d[k+31];
    t.mu=d[k+32]; t.rolling=d[k+33]; t.contactAngle=d[k+34];
    t.locked=!!d[k+35]; t.fx=d[k+36]; t.fy=d[k+37];
    if(i>=2){t.drive=d[k+38];t.rotorWork=d[k+39];t.coastWork=d[k+40]}
    checkFailure(c,t);
  }
  return {fx:d[48],fy:d[49],moment:d[50],resist:d[51]};
}
