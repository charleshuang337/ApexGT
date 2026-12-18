import {coastWheel,wheelHubs} from './ground.js';
import {LEN,halfRoad,circuit,mod,clamp,lerp,frame,route,point,corners} from './track.js';
import {tyres,paceGrip,waterGrip,waterDrag,AERO,propulsion,dragForce} from './physics.js';
import {wetStart,drizzleStart} from './conditions.js';
import {offset} from './sprint.js';
import {spec} from './vehicles.js';
import baked from './star-lines.json' with {type:'json'};

// A timed flying lap in clean air, on a warm set of soft tyres. Plan the
// velocity in squared-speed space with a friction ellipse and a periodic seam.
const gridCache=new Map(),solutionCache=new Map();
const safeLimit=()=>halfRoad-1.62;
function grid(){
  if(gridCache.has(circuit.id))return gridCache.get(circuit.id);
  const n=Math.ceil(LEN/4),ds=LEN/n;
  const nodes=Array.from({length:n},(_,i)=>{
    const s=i*ds,p=frame(s),cos=Math.cos(p.bank);
    return {x:p.x,z:p.z,y:p.y,nx:-p.dz*cos,nz:p.dx*cos,
      a:Math.sin(p.bank),b:cos,grade:p.grade,offset:offset[Math.round(s)%LEN]};
  });
  const g={n,ds,nodes};gridCache.set(circuit.id,g);return g;
}
function workspace(n){
  const out={};
  for(const k of ['x','y','z','step','curvature','grade','vertical','cap','speed2','bound',
    'yaw','time','throttle','brake','battery','boost'])out[k]=new Float64Array(n+1);
  return out;
}
function solveVelocity(v,g,line,w,policy=0,output=false,tractionFactor=1,film=1){
  const {n,ds,nodes}=g;
  const {x,y,z,step,curvature,grade,vertical,cap,speed2,bound}=w;
  // Full-temperature soft tyre. As vertical load grows, load sensitivity
  // reduces the usable gain. Sustained lateral force also has an axle limit.
  const mu=tractionFactor*1.96*1.072*v.grip*(v.attack??1)*.963,down=AERO*v.aero,top=(v.category==='f1'?390:v.max*1.052)/3.6;
  const sustained=tractionFactor*9.81*(v.grip*1.96+4.05*v.aero);
  for(let i=0;i<n;i++){
    const p=nodes[i],u=line[i];
    x[i]=p.x+u*p.nx;z[i]=p.z+u*p.nz;y[i]=p.y+u*p.a;
  }
  x[n]=x[0];y[n]=y[0];z[n]=z[0];
  for(let i=0;i<n;i++){
    const dx=x[i+1]-x[i],dz=z[i+1]-z[i],dy=y[i+1]-y[i];
    step[i]=Math.sqrt(dx*dx+dy*dy+dz*dz);grade[i]=dy/step[i];
    if(step[i]<ds*.42)return Infinity;
  }
  for(let i=0;i<n;i++){
    const a=(i+n-2)%n,b=(i+2)%n,p=nodes[i];
    const ax=x[i]-x[a],az=z[i]-z[a],bx=x[b]-x[i],bz=z[b]-z[i];
    const k=2*(ax*bz-az*bx)/Math.sqrt((ax*ax+az*az)*(bx*bx+bz*bz)*((ax+bx)**2+(az+bz)**2));
    const rise=(grade[(i+3)%n]-grade[(i+n-4)%n])/(7*ds);
    vertical[i]=clamp(rise,-.0013,.0022);
    curvature[i]=k;
    const side=Math.sign(k)||1;
    const load=.695*down+.72*(vertical[i]-k*p.a);
    // g*sin(bank) is an opposing demand on a right bend with an adverse bank.
    const denom=Math.abs(k)*p.b-mu*load;
    const support=.76*mu*Math.max(0,-k*p.a);
    const limit=(sustained-9.81*side*p.a)/Math.max(.00001,Math.abs(k)*p.b-support);
    cap[i]=Math.min(top*top,limit,9.81*(mu*p.b-side*p.a)/Math.max(.00001,denom));
    speed2[i]=cap[i];
    if(output)w.yaw[i]=Math.atan2((ax+bx)*p.nx+(az+bz)*p.nz,((ax+bx)*p.nz-(az+bz)*p.nx)*p.b);
  }
  const available=(i,sq)=>{
    const p=nodes[i],k=curvature[i];
    const normal=Math.max(2.8,9.81*p.b+sq*(.695*down-.72*k*p.a)+clamp(.72*vertical[i]*sq,-6.5,18.5));
    const lateral=k*sq*p.b+9.81*p.a;
    const combined=Math.min(mu*normal,sustained+.76*mu*Math.max(0,-k*p.a*sq));
    return Math.sqrt(Math.max(0,combined*combined-lateral*lateral));
  };
  const drag=(i,sq)=>dragForce(v,Math.sqrt(sq),0)+(tractionFactor<1?film*waterDrag(Math.sqrt(sq)):0)+.2*(1+sq*.00022)+9.81*grade[i];
  // Start each trial with a full battery. The last four passes converge the
  // boundary speed from the preceding lap as well as both ends of each straight.
  let charge=1;
  for(let pass=0;pass<4;pass++){
    for(let i=n-1;i>=0;i--){
      const j=(i+1)%n,next=speed2[j];
      let a=Math.min(tractionFactor*(18.8*v.brake+.0048*v.aero*next),available(i,next))+drag(i,next);
      const possible=Math.max(1,next+2*step[i]*a);
      speed2[i]=Math.min(speed2[i],possible);
      if(pass===0)bound[i]=speed2[i];
    }
    charge=1;
    for(let i=0;i<n;i++){
      const j=(i+1)%n,sq=speed2[i],speed=Math.sqrt(sq),dt=step[i]/Math.max(speed,3);
      const loss=drag(i,sq),grip=available(i,sq);
      const motor=propulsion(v,speed,false);
      const need=(speed2[j]-sq)/(2*step[i])+loss;
      const boost=v.hybrid&&charge>=.04*dt&&need>motor+.02&&grip>motor&&
        speed>Math.max(13,policy)&&speed<98;
      const engine=propulsion(v,speed,boost);
      const accel=Math.min(engine,grip,v.awd?grip:mu*(6.15+.52*down*sq))-loss;
      const canReach=Math.max(1,sq+2*step[i]*accel);
      speed2[j]=Math.min(speed2[j],canReach);
      const traction=(speed2[j]-sq)/(2*step[i])+loss;
      charge=clamp(charge+dt*(boost?-.04:traction<-.3?.14:traction<.1?.038:.005));
      if(output&&pass===3){
        w.throttle[i]=clamp(traction/engine);w.brake[i]=clamp(-traction/(tractionFactor*(18.8*v.brake+.0048*v.aero*sq)));
        w.battery[i]=v.hybrid?charge:0;w.boost[i]=+boost;
      }
    }
  }
  let elapsed=0;
  for(let i=0;i<n;i++){
    const j=(i+1)%n;
    elapsed+=2*step[i]/(Math.sqrt(speed2[i])+Math.sqrt(speed2[j]));
    if(output)w.time[i+1]=elapsed;
  }
  return elapsed;
}
function reducedLine(g,iterations,weight){
  const {n,nodes}=g,limit=safeLimit();
  const line=new Float64Array(n);
  const sample=(i,j)=>{
    const a=nodes[i],b=nodes[j];
    return (b.x-a.x+line[j]*b.nx)*a.nx+(b.z-a.z+line[j]*b.nz)*a.nz;
  };
  for(let k=0;k<iterations;k++){
    const h=k<25?5:k<60?3:k<108?2:1;
    for(let index=0;index<n;index++){
      const i=k%2===0?index:n-1-index;
      const near=sample(i,(i+h)%n)+sample(i,(i+n-h)%n);
      const far=sample(i,(i+h*2)%n)+sample(i,(i+n-h*2)%n);
      line[i]=clamp(lerp(line[i],lerp((4*near-far)/6,near*.5,weight),.81),-limit,limit);
    }
  }
  return line;
}
function smooth(line,passes=4){
  const n=line.length,tmp=new Float64Array(n);
  for(let k=0;k<passes;k++){
    for(let i=0;i<n;i++)tmp[i]=(line[(i+n-1)%n]+line[(i+1)%n]+2*line[i])*.25;
    line.set(tmp);
  }
  return line;
}
function valid(line,g){
  const bound=halfRoad-1.11,n=g.n;
  for(let i=0;i<n;i++){
    const s=Math.abs(line[(i+1)%n]-line[(i+n-1)%n])/(2*g.ds);
    if(Math.abs(line[i])+s*2.96>bound||s>.34)return false;
  }
  return true;
}
// Deterministic multi-start search. Score every candidate over the whole lap.
// Changes to one apex can alter the braking point hundreds of metres upstream.
export function optimise(v,fast=false){
  const g=grid(),{n,nodes,ds}=g,w=workspace(n);
  let best=Infinity,path=new Float64Array(n),trials=0,policy=15;
  const score=candidate=>{
    trials++;
    if(!valid(candidate,g))return;
    const time=solveVelocity(v,g,candidate,w,policy);
    if(time<best-.00001){path=candidate;best=time}
  };
  score(new Float64Array(n));
  score(smooth(Float64Array.from(nodes,p=>p.offset),2));
  if(!g.seeds){
    g.seeds=[0,.08,.32,.75].map(a=>smooth(reducedLine(g,174,a),6));
  }
  for(const seed of g.seeds)for(const factor of [.48,.77,.96])score(Float64Array.from(seed,v=>v*factor));
  if(circuit.id==='daytona'){
    for(const x of [-4.43,-3.5,-2,-1,1.8,3.7])score(new Float64Array(n).fill(x));
  }
  const at=circuit.id==='daytona'?Array.from({length:12},(_,i)=>LEN*i/12):corners.flatMap(([s])=>[s-45,s,s+51]);
  for(const size of (fast?[1.45]:[1.65,.78,.32])){
    for(const s of at){
      const center=Math.round(mod(s)/ds),original=path;
      const width=circuit.id==='daytona'?175:size>1?44:27;
      for(const sign of [-1,1]){
        const next=original.slice();
        for(let j=-Math.floor(3*width/ds);j<=Math.floor(3*width/ds);j++){
          const i=(center+j+n)%n;
          next[i]=clamp(original[i]+sign*size*Math.exp(-.5*(j*ds/width)**2),-safeLimit(),safeLimit());
        }
        score(next);
      }
    }
  }
  if(v.hybrid)for(const threshold of [22,34,45,53,62,70,77,84]){
    const t=solveVelocity(v,g,path,w,threshold);trials++;
    if(t<best){best=t;policy=threshold}
  }
  const encoded=Array.from(path,x=>Math.round(x*1000));
  return {policy,trials,line:encoded};
}
export function starPlan(model,weather){
  const pathKey=circuit.id+'/'+model.key,key=pathKey+(weather==='drizzle'?'/drizzle':weather==='rain'?'/rain':'');
  if(solutionCache.has(key))return solutionCache.get(key);
  const record=baked[pathKey]||optimise(model,true);
  const g=grid(),line=Float64Array.from(record.line,x=>x/1000);
  if(line.length!==g.n||!valid(line,g))throw Error('Invalid star path '+key);
  const w=workspace(g.n),duration=solveVelocity(model,g,line,w,record.policy,true,weather==='drizzle'?waterGrip('inter',drizzleStart,53)/1.072:weather==='rain'?waterGrip('wet',wetStart,53)/1.072:1,weather==='drizzle'?drizzleStart:1);
  const result={...w,line,duration,trials:record.trials,stepSize:g.ds};
  solutionCache.set(key,result);
  return result;
}
export function starGuide(plan,s){
  const q=mod(s)/plan.stepSize,i=Math.floor(q),j=(i+1)%plan.line.length;
  return {offset:lerp(plan.line[i],plan.line[j],q-i),braking:plan.brake[i]>.035,limit:Math.sqrt(lerp(plan.bound[i],plan.bound[j],q-i))};
}
export function followStar(c,time){
  const v=spec(c),plan=starPlan(v,c.weather);
  const realTime=time,dynamic=c.weather==='dynamic';
  const rate=dynamic?Math.sqrt(paceGrip(c)*tyres[c.compound].peak/1.072):1;
  if(dynamic){
    c.starClock=(c.starClock||0)+Math.max(0,time-(c.starElapsed||0))*rate;
    c.starElapsed=time;time=c.starClock;
  }
  const n=plan.line.length;
  let lo=0,hi=n;
  while(hi-lo>1){const mid=(lo+hi)>>1;if(plan.time[mid]>time)hi=mid;else lo=mid}
  const j=(lo+1)%n,t=time-plan.time[lo],dt=plan.time[lo+1]-plan.time[lo];
  const a=Math.sqrt(plan.speed2[lo]),b=Math.sqrt(plan.speed2[j]);
  const f=clamp(t/dt),dist=t*(a+(b-a)*f*.5);
  const r=clamp(dist/plan.step[lo]);
  c.acc=(b-a)/dt*rate*rate;c.v=lerp(a,b,f)*rate;
  c.s=plan.stepSize*(lo+dist/plan.step[lo]);c.x=lerp(plan.line[lo],plan.line[j],r);
  c.yaw=lerp(plan.yaw[lo],plan.yaw[j],r);
  const k=lerp(plan.curvature[lo],plan.curvature[j],r);
  c.angle=Math.atan((v.open?3.55:2.7)*k)+k*c.v*c.v*.00022;
  c.steer=clamp(c.angle*6,-1,1);c.latAcc=k*c.v*c.v;c.gas=plan.throttle[lo];c.brake=plan.brake[lo];
  if(c.brake>.08&&!c.braking)c.brakeStart=c.s;
  c.braking=c.brake>.08;c.boost=v.manualERS&&!!plan.boost[lo];c.power=plan.battery[lo];
  const delta=clamp(realTime-(c.lastWheelTime??realTime),0,.2),hubs=wheelHubs(v);
  c.lastWheelTime=realTime;
  for(let i=0;i<4;i++){
    const tyre=c.wheels[i];
    tyre.radius=hubs[i][2];
    coastWheel(tyre,c.v*delta,k*c.v*delta,hubs[i][1]);
    tyre.temp=tyres[c.compound].opt;tyre.water=c.water;tyre.wear=0;
  }
  if(time>=plan.duration){c.s=LEN;c.finish=dynamic?realTime-(time-plan.duration)/rate:plan.duration}
}
