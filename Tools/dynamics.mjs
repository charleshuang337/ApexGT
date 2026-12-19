import {racingPatch,wheelPace,formulaRatio} from '../Simulation/formula.js';
import {installSuspension} from '../Simulation/chassis.js';
// Optional desktop tyre and driveline model. Units SI, forces normalized by sprung mass.
// No track coordinates or steering targets enter the driveline or the four contact patches.
const bound=(x,l=0,h=1)=>Math.max(l,Math.min(x,h));
export const tuneDefaults={sim:false,diffDrive:35,diffCoast:25,trim:0,balance:0,spring:0,frontP:0,rearP:0,stick:100,shift:false,bias:58,abs:true,tc:true,rumble:true};
export function tuneOptions(raw={}){
  const v={...tuneDefaults,...raw};
  const setup=(n,m)=>bound(Math.round(Number(v[n])||0),-m,m);
  const diff=k=>bound(Number.isFinite(v[k])?Math.round(v[k]/5)*5:tuneDefaults[k],0,100);
  return {sim:!!v.sim,diffDrive:diff('diffDrive'),diffCoast:diff('diffCoast'),trim:setup('trim',4),balance:setup('balance',3),spring:setup('spring',2),frontP:setup('frontP',20),rearP:setup('rearP',20),shift:!!v.shift,abs:v.abs!==false,tc:v.tc!==false,rumble:v.rumble!==false,
    bias:bound(Math.round(+v.bias||58),48,68),stick:bound(Math.round(+v.stick||100),55,140)};
}
// The classic chassis can use a driver-shifted transmission too. This box
// handles the gear and torque interruption without enabling the pro tire model.
export function selectShift(car,v,manual){
  if(car.rig){
    car.rig.shift=manual;
    if(!manual)car.rig.lockout=0;
    return;
  }
  if(manual&&!car.box)car.box={ratio:bound(+car.gear||1,1,v.gears.length),shift:true,
    cut:0,lockout:0,blip:0,rejected:0,rpm:Math.max(v.idle,car.rpm||0)};
  else if(!manual&&car.box)delete car.box;
}
export function equip(car,v,tune){
  if(!tune.sim){selectShift(car,v,tune.shift);return;}
  car.rig={...tune,ratio:1,cut:0,lockout:0,blip:0,rejected:0,torque:1,clutch:0,
    pedal:0,master:0,rpm:v.idle,disc:[65,65,58,58],absMod:0,tcMod:0};
  installSuspension(car.rig,v);
}
const redSpeed=(v,i)=>i===v.gears.length?(v.category==='f1'?390:v.max*1.052):v.gears[i-1];
// Shift overlap, transient launch torque and sustained wheel-power gain.
// Tuned for the simulated gearbox. Road speeds still come from the sum of
// each patch force, aero drag, gradient and wheel resistance.
const roadDrive={
  gt3rs:[.050,1.061,.976],'918':[.049,1.095,.957],
  m5:[.085,.997,.932],rs7:[.087,1.071,1.029],
  c63:[.098,1.048,1.005],p1:[.055,1.039,1.00],senna:[.055,1.039,1.00],
  laferrari:[.051,1.046,1.00],enzo:[.143,1.055,1.00]
};
function handoff(v){
  return roadDrive[v.key]?.[0]??(v.open?.051:v.body==='prototype'?.078:v.body==='stock'?.119:.162);
}
export function gearRequest(c,v,dir,manual=true){
  const b=c.rig||c.box;
  if(!b||b.shift!==manual||b.lockout>0||c.pit.stage||c.retired)return;
  const next=b.ratio+dir;
  if(next<1||next>v.gears.length)return;
  const expected=c.v*3.6/redSpeed(v,next);
  if(dir<0&&expected>1.019){b.rejected=.56;return}
  b.ratio=next;b.cut=c.rig&&v.category==='f1'?.038:handoff(v);
  b.lockout=b.cut+.068;
  if(dir<0)b.blip=.132;
}
export function powertrain(c,v,dt){
  const b=c.rig||c.box;
  if(!b)return 1;
  if(!c.rig){
    for(const k of ['cut','lockout','rejected','blip'])b[k]=Math.max(0,b[k]-dt);
    const speed=c.v*3.6/redSpeed(v,b.ratio);
    const match=b.ratio===1?1:.28+.72*bound(speed/.41);
    const goal=bound(Math.max(speed,v.idle/v.redline+.23*c.gas*bound(1-c.v/16)),0,1.01);
    b.rpm+=(goal*v.redline-b.rpm)*(1-Math.exp(-dt*27));
    return b.cut>0?.045:match*(1-bound((speed-.996)/.016));
  }
  for(const k of ['cut','lockout','rejected','blip'])b[k]=Math.max(0,b[k]-dt);
  b.absMod*=.89;b.tcMod*=.89;
  b.pedal+=(c.gas-b.pedal)*(1-Math.exp(-dt*(c.gas>b.pedal?15:26)));
  b.master+=(c.brake-b.master)*(1-Math.exp(-dt*(c.brake>b.master?31:34)));
  if(!b.shift){
    const upSpeed=v.category==='f1'?Math.max(c.v,Math.min(c.v*1.08,wheelPace(c))):c.v;
    const next=upSpeed*3.6>redSpeed(v,b.ratio)*(v.category==='f1'?.965:.985)?1:
      b.ratio>1&&c.v*3.6<redSpeed(v,b.ratio-1)*.862?-1:0;
    if(next)gearRequest(c,v,next,false);
  }
  if(c.v<.3&&!b.shift)b.ratio=1;
  const single=v.category==='f1';
  const shaft=single?Math.max(0,wheelPace(c))*3.6/formulaRatio(v,b.ratio):c.v*3.6/redSpeed(v,b.ratio);
  const low=v.idle/v.redline;
  const clutchSlip=(1-bound(c.v/(v.open?21:13)))*(v.open?.48:.3)*b.pedal;
  const wheelSlip=single?0:bound(c.wheelSlip||0);
  b.clutch=bound((shaft+.17)/(.29+clutchSlip));
  const rpmTarget=v.redline*bound(Math.max(shaft+.114*wheelSlip,low+clutchSlip),low,1.017);
  b.rpm+=(rpmTarget-b.rpm)*(1-Math.exp(-dt*(b.blip>0?43:22)));
  const limiter=1-bound((shaft-.992)/.016);
  if(single){
    b.torque=limiter*(b.cut>0?(b.blip>0?.045:.50):1);
    return b.torque;
  }
  const torque=bound(.82+.23*Math.sin(bound(shaft)*2.82),.72,1.02);
  const bog=bound((shaft-low)/.36);
  const match=b.ratio===1?1:.28+.72*bog;
  const curve=roadDrive[v.key];
  const pickup=bound((c.v-22)/13),u=pickup*pickup*(3-2*pickup);
  const gain=curve?curve[1]+(curve[2]-curve[1])*u:1;
  // Residual torque through the second clutch during an upshift.
  const transfer=b.cut>0?(curve&&b.blip<=0?(curve[0]<.07?.36:.17):.045):1;
  // Road profiles already specify peak wheel power, including drivetrain loss.
  // Blend to that peak in the last ratios. Drag still determines terminal speed.
  const load=curve?bound((c.v*3.6/v.max-.68)/.245):0;
  const net=torque*gain+(1-torque*gain)*load*load*(3-2*load);
  b.torque=limiter*match*net*transfer;
  return b.torque;
}
export function engineDisplay(c,v){
  if(!(c.rig||c.box)||c.retired)return;
  const b=c.rig||c.box;
  if(c.pit.stage){
    let i=1;while(i<v.gears.length&&c.v*3.6>v.gears[i-1])i++;
    b.ratio=i;b.rpm=c.rpm;
    if(b.disc)for(let j=0;j<4;j++)b.disc[j]+=(40-b.disc[j])*.00083;
    return;
  }
  c.gear=b.ratio;
  c.rpm=bound(b.rpm,v.idle,v.redline*1.018);
}
export function patch(c,t,v,alpha,cap,throttle,distribution,brakeForce,traction,offset,dt){
  if(v.category==='f1')return racingPatch(c,t,alpha,cap,throttle*distribution,brakeForce,offset,dt);
  const b=c.rig, index=(t.front?0:2)+(t.side>0?1:0),velocity=c.v;
  const speed=Math.max(0,velocity-c.rate*offset);
  const rolling=t.radius;
  // Force relaxation is defined in distance, with a low-speed limit so restarts remain stable.
  const distance=(v.open?.34:v.body==='prototype'?.41:.56)/(t.stiffness||1);
  const blend=1-Math.exp(-dt*Math.max(11,speed)/distance);
  t.relax=(t.relax||0)+(alpha-(t.relax||0))*blend;
  const angle=Math.abs(t.relax);
  const corner=Math.sign(t.relax)*Math.sin(1.47*Math.atan((t.front?12.7:13.6)*angle*(t.stiffness||1)))*(1-.12*bound((angle-.16)*2.8));
  const brakeShare=(t.front?b.bias:100-b.bias)*.005;
  const thermal=b.disc[index],carbon=v.open||v.body==='prototype';
  const fade=1-(carbon?.21:.36)*bound((thermal-(carbon?890:520))/(carbon?320:226));
  const torque=throttle*distribution;
  const engineBrake=distribution*(1-b.pedal)*(.65+1.77*b.rpm/v.redline)*bound(speed/9);
  const braked=brakeForce*brakeShare*fade;
  const demand=torque-braked-engineBrake;
  // Lateral demand already uses part of the friction ellipse. An unmodulated brake can
  // lock the tyre, and excess longitudinal slip reduces the lateral component as well.
  const load=Math.max(.05,cap);
  const available=load*Math.sqrt(Math.max(.11,1-.79*corner*corner));
  const driveRoom=available*traction;
  const ratio=demand<0?demand/available:demand/driveRoom;
  const rawExcess=Math.max(0,Math.abs(ratio)-1);
  const modulation=bound(speed/5)*bound(rawExcess*2.4);
  const brakeEvent=ratio< -1&&b.abs,spinEvent=ratio>1&&b.tc;
  if(brakeEvent)b.absMod=Math.max(b.absMod,modulation);
  if(spinEvent)b.tcMod=Math.max(b.tcMod,modulation);
  const excess=rawExcess*(brakeEvent?.04:spinEvent?.11:1);
  const slipTarget=Math.sign(ratio)*bound(.096*Math.min(1,Math.abs(ratio))+(ratio<0?1.52:.74)*excess,0,ratio<0?1:1.65);
  const relax=1-Math.exp(-dt*(Math.abs(slipTarget)<Math.abs(t.kappa||0)?29:17));
  t.kappa=(t.kappa||0)+(slipTarget-(t.kappa||0))*relax;
  const slip=Math.abs(t.kappa);
  const sideLoss=1-.83*bound((slip-.115)*1.3);
  const slide=1-.225*bound((slip-.115)*2.4);
  const x0=bound(t.kappa/.096,-1,1)*slide*(ratio>0?traction:1);
  const y0=corner*sideLoss;
  const norm=Math.hypot(x0/traction,y0);
  const scale=load/Math.max(1,norm);
  const x=x0*scale,y=y0*scale;
  t.usage=Math.min(1,norm);
  t.slip=bound(Math.max((angle-.091)*5.8,slip-.08)*1.34)*bound(speed/6);
  t.locked=t.kappa<-.68&&speed>7;
  if(!t.locked)t.spin+=speed*dt/rolling*Math.max(0,1+t.kappa);
  // Lumped brake heat capacity and airflow cooling. Rotor temperature survives tyre changes.
  const work=Math.max(0,Math.min(braked,-x))*speed;
  const heat=work*(carbon?.525:.431);
  const cooling=(thermal-32)*(.023+.00131*velocity);
  b.disc[index]=bound(thermal+dt*(heat-cooling),30,1350);
  return [x,y];
}
