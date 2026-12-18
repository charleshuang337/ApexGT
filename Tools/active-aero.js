(()=>{
 const frame=(dt=0,extra={})=>JSON.parse(apexFrame(JSON.stringify({dt,gas:1,...extra})));
 const r=apex.race;
 const choose=(over={})=>{
   apex.init({mode:'time',options:{vehicle:'ferrari',track:'spa',...over}});
   r.state='running';r.time=30;r.count=0;
   Object.assign(r.me,{s:1644,v:76,x:0,yaw:0,rate:0,gas:1,brake:0,angle:0});
 };
 const gate=o=>o.cars[0].aero;
 function check(pass,label){if(!pass)throw Error(label)}
 choose();
 const a=gate(frame(.083333334)),b=gate(frame(.2));
 check(a>.18&&a<.75&&b>.97,'Missing mechanical deployment '+a+' '+b);
 const hold=frame(0,{actions:['P']});
 check(gate(frame(.15))===gate(hold),'wing moved while paused');
 frame(0,{actions:['P']});
 const close=gate(frame(.15,{brake:1,gas:0}));
 check(close<.02,'wing did not close under braking');
 // Snapshots are 50 ms apart. Pop four, including the most recent one.
 const beforeBrake=r.history.frames.at(-4);
 const rewound=frame(8/120,{rewind:true}),rewind=gate(rewound);
 check(rewound.t===beforeBrake.time&&rewind===beforeBrake.cars[0].aero&&rewind>.97,'activation not restored by replay '+rewind);
 choose();r.me.s=864;
 check(gate(frame(.15))===0,'wing activated in Eau Rouge');
 choose({weather:'rain',compound:'wet'});
 check(gate(frame(.2))===0,'wing activated in heavy rain');
 choose({vehicle:'prema'});
 check(gate(frame(.2))===0,'non-F1 wing');
 choose();r.me.damage.front=.47;
 check(gate(frame(.2))===0,'damaged wing');
 choose({tuning:{sim:true}});
 check(gate(frame(.2))>.7,'sim model did not open on a dry straight');
 const result=[];
 for(const [track,s] of [['spa',1650],['sarthe',2731],['daytona',1895]]){
   choose({track});r.me.s=s;
   const view=frame(.2);
   check(gate(view)>.7,'missing '+track+' zone');
   result.push(track);
 }
 return JSON.stringify({a,b,close,rewind,result});
})()
