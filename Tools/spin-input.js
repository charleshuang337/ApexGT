// Replay identical wheel/pedal commands through the same fixed-step adapter
// at multiple presentation rates, including the signed -pi/+pi boundary.
(()=>{
 const check=(ok,what)=>{if(!ok)throw Error('wheel slide '+what)};
 const r=apex.race,rad=Math.PI/180,vehicle='ferrari';
 const f=(dt=0,wheel=0,extras={})=>JSON.parse(apexFrame(JSON.stringify({dt,wheel,wheelConnected:true,...extras})));
 function setup(sim=false,kmh=235,beta=76,rate=2.1){
  apex.init({mode:'practice',introVersion:1,cam:0,controls:{mode:'wheel',wheel:{manual:true,shift:true,range:360,source:900}},options:{vehicle,track:'spa',weather:'clear',compound:'soft',manual:true,tuning:{sim,shift:true}}},true);
  f(0,0,{actions:['prepare','modes','start']});
  const c=r.me;
  r.state='running';r.time=30;r.count=0;
  const v=kmh/3.6;
  Object.assign(c,{s:1440,x:0,aim:0,v:v*Math.cos(beta*rad),lateral:-v*Math.sin(beta*rad),yaw:beta*rad,rate,gear:5,rpm:10600});
  for(const t of c.wheels)t.temp=88;
  if(c.rig||c.box){const b=c.rig||c.box;b.ratio=5;b.rpm=10600}
  return c;
 }
 const metrics=[];
 for(const sim of [false,true]){
  let expected=null;
  for(const hz of [30,60,90,120,144,240]){
    const car=setup(sim);
    let last=f(),previous=last.cars[0];
    check(last.controls.prompts&&last.controls.active.manual&&last.cam===0,'wheel profile');
    let direction=0,peak=0,stops=0,negative=0,spinDelta=0;
    for(let i=0;i<1.5*hz;i++){
      const t=f(1/hz),c=t.cars[0],prior=previous.pose[3],a=c.pose[3]-prior;
      direction+=Math.atan2(Math.sin(a),Math.cos(a));
      const d=Math.hypot(...c.xyz.map((p,j)=>p-previous.xyz[j]))*.01;
      if(i>=2)check(d*hz>30&&d*hz<70,'position '+[hz,i,d]);
      if(c.v<36)stops++;
      if(c.wheels.every(w=>w[14]<0))negative++;
      for(let k=0;k<4;k++)spinDelta=Math.max(spinDelta,hz*Math.abs(c.wheels[k][0]-previous.wheels[k][0]));
      check(!t.rewind&&!t.blocked&&!c.crash&&t.renderTime>=last.renderTime-1e-8,'free flight');
      peak=Math.max(peak,Math.abs(c.v-previous.v)*3.6*hz);
      last=t;previous=c;
    }
    const state=[r.time,car.s,car.x,car.v,car.axial,car.rate,car.yaw,direction,previous.v,...car.wheels.map(w=>w.spin)];
    check(direction/rad>100&&stops===0&&negative/hz>1.23,'signed inertial motion '+[hz,direction/rad,negative,stops]);
    check(peak<163&&spinDelta<212,'sample discontinuity '+[hz,peak,spinDelta]);
    if(expected)check(state.every((n,i)=>Math.abs(n-expected[i])<1e-6),'step-rate dependence '+[sim,hz,state,expected]);
    else expected=state;
    metrics.push({sim,hz,terminal:car.v*3.6,metres:car.s-1440,degrees:direction/rad,peak,spinDelta});
  }
 }
 return JSON.stringify({rates:[30,60,90,120,144,240],cases:metrics.length,representative:[metrics[1],metrics[7]]});
})()
