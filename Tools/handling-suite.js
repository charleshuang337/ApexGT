// Exercise the driving setup via the same actions as the PC menus.
(()=>{
 const r=apex.race;
 const step=(actions=[],dt=0,options={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...options})));
 const ok=(v,label)=>{if(!v)throw Error(label)};
 apex.init({introVersion:1,mode:'time',options:{vehicle:'ferrari',laps:4}});
 let f=step(['G','tuning','tune:0:1','tune:7:1','tune:7:1','tune:8:-1','tune:9:-1','tune:10:-1','tune:11:1','confirm','confirm']);
 const p=f.profile,q=f.options.tuning;
 ok(q.sim&&q.trim===2&&q.balance===-1&&q.spring===-1&&q.frontP===-2&&q.rearP===2,'setup values');
 apex.init(p);f=step();ok(f.rig.trim===2&&f.rig.frontP===-2,'reload');
 r.state='running';r.count=0;r.time=62;
 Object.assign(r.me,{s:1653,v:59,x:0,aim:0,gear:5});
 f=step(['H'],.15,{gas:.65,steer:.048});
 ok(f.cars[0].sensors?.length===4&&f.cars[0].sensors.every(s=>s[0]>140&&s[1]>60&&Number.isFinite(s[2])),'hot pressure');
 ok(f.rig.frontG>0&&Math.abs(f.rig.frontG-f.cars[0].frontG)<.001,'aero telemetry');
 for(let i=0;i<8;i++)step([],.1,{gas:.6,steer:.02});
 const prior=r.history.frames.at(-2).cars[0];
 step([],.025,{rewind:true});
 ok(r.me.rig.roll===prior.rig.roll&&r.me.wheels[0].core===prior.wheels[0].core&&r.me.wheels[3].pressure===prior.wheels[3].pressure,'chassis rewind');
 step([],.01);
 const c=r.me;
 c.s=6601.94;c.v=27;c.x=1.5;c.wheels[2].flat=true;c.damage.front=.4;
 step(['V','B']);
 const pedal={gas:.38,brake:0,steer:0};
 for(let j=0;j<9000&&c.pit.stage!=='box';j++)r.step(pedal);
 ok(c.pit.replacingWing&&c.wheels[2].pressure<1&&Math.abs(c.rig.roll)<.02,'flat pit arrival');
 const old=c.wheels[2];
 while(c.pit.stage==='box')r.step(pedal);
 ok(c.wheels[2]!==old&&!c.wheels[2].flat&&c.wheels[2].pressure>135&&c.rig.trim===2&&c.rig.rearP===2,'new tyre pressure, setup retained');
 step(['home']);f=step(['G','tuning','tune:0:1','confirm','confirm']);ok(!f.rig,'classic model preserved');
 return 'Independent chassis tuning, pressure, thermal state, wing load, rewind and service passed';
})()
