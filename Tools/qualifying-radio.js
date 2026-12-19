(()=>{
 const r=apex.race,check=(q,s)=>{if(!q)throw Error('Q radio '+s)};
 const send=(actions=[],dt=0,extra={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...extra})));
 const prepare=()=>{
   apex.init({introVersion:1,mode:'qualifying',options:{opponents:4,track:'spa',vehicle:'ferrari',manual:true,damage:false,wear:false,weather:'clear',tuning:{sim:false}}});
   send(['prepare','modes','start']);
   while(r.state==='countdown')r.step({gas:0,steer:0,brake:0});
   const [p,a,...others]=r.cars;
   for(const c of others){c.s=7004+4100+c.id*170;c.q.line=2}
   for(const c of [p,a]){c.q.line=2;c.q.began=1;c.s=7004+1610;c.x=c.aim=0;c.v=57;c.gear=4}
   r.time=52;r.qual.trafficAt=0;r.qual.firstCall=true;
   return [p,a];
 };
 const steer={gas:0,brake:0,steer:0};
 let [p,o]=prepare();
 p.q.phase='hot';o.q.phase='cool';o.s+=80;o.v=28;
 let message=send([],.02);
 check(message.voice.includes('qSlowAhead')&&message.qual.traffic?.number===o.number&&message.subtitle.includes('冷却'),'on attack '+message.subtitle);
 let again=0,peak=0,firstSide=Math.sign(o.q.yieldSide);
 for(let i=0;i<80;i++){
   const q=send([],1/60,{gas:.6});
   if(q.voice.includes('qSlowAhead'))again++;
   peak=Math.max(peak,firstSide*o.x);
 }
 check(!again&&peak>2.15&&Math.abs(p.x)<.5,'real AI moves over '+[peak,p.x,again]);
 [p,o]=prepare();p.q.phase='cool';p.v=32;o.q.phase='hot';o.v=65;o.s-=93;
 message=send([],.02);
 check(message.voice.includes('qFastBehind')&&message.qual.traffic?.behind&&message.subtitle.includes('让行'),'cooling driver warned '+message.subtitle);
 check(p.angle===0&&p.gas===0&&p.brake===0,'no forced inputs');
 const input=send([],.04,{gas:.74,steer:.35});
 check(p.gas>.7&&p.angle>0,'player has full authority');
 [p,o]=prepare();p.q.phase='hot';o.q.phase='hot';o.s+=40;
 message=send([],.02);
 check(!message.qual.traffic&&!message.voice.includes('qSlowAhead'),'both flying');
 p.q.best=114.385;o.q.best=113.420;p.q.posted=48;o.q.posted=50;
 message=send(['T','2']);
 check(message.subtitle.includes('1:54.385')&&message.subtitle.includes('0.965')&&message.voice.includes('qBest'),'best and pole gap '+message.subtitle);
 p.s=7004+1660;p.x=9.5;
 message=send([],.03);
 check(!message.qual.waiting&&message.qual.invalid&&message.voice.includes('qInvalid'),'track limit invalidation '+message.subtitle);
 p.x=0;const prev=send(['Tab']);
 check(prev.qual.rows.length===5&&prev.qual.rows[0].number===o.number&&prev.qual.rows[1].number===p.number,'timed tower');
 [p,o]=prepare();p.q.phase='hot';
 send(['X']);check(p.q.invalid,'recovery invalidates time');
 [p,o]=prepare();p.q.phase='hot';
 r.time=r.qual.end-.003;
 message=send([],.02);
 check(message.qual.flag&&message.voice.includes('qFlag')&&!p.q.done,'last timed lap continues at checker '+message.subtitle);
 [p,o]=prepare();p.q.phase='hot';p.s=7004*2-2;p.q.line=2;
 // Recording starts at the staged approach, not at a synthetic grid pose.
 r.history.tick=0;r.history.frames=[];
 send([],.12);check(p.q.best>50&&p.q.phase==='cool','real crossing');
 const oldBest=p.q.best,t=send([],.19,{rewind:true});
 check(t.rewind&&r.me.q.phase==='hot'&&!r.me.q.best&&!r.laps.length&&r.me.s<14008,'rewind timed lap');
 send([],.12);check(Math.abs(r.me.q.best-oldBest)<1e-6&&r.laps.length===1,'branch timed lap');
 return JSON.stringify({qTraffic:true,aiMovement:peak,driverControl:true,limits:true,flag:true,rewind:true});
})()
