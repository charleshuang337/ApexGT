// Qualifying clocks, eliminations and driver controls through the PC adapter.
(()=>{
 const check=(ok,key)=>{if(!ok)throw Error('quali: '+key)};
 const r=apex.race,step=apex.step,pass={gas:0,brake:0,steer:0};
 const f=(actions=[],dt=0,args={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...args})));
 function begin(opponents=11,extra={}){
    apex.init({introVersion:1,mode:'qualifying',options:{track:'spa',vehicle:'ferrari',level:'normal',manual:false,opponents,compound:'soft',weather:'clear',qualFormat:'short',tuning:{sim:false},...extra}});
    let a=f(['prepare','modes']);
    check(a.state==='ready'&&a.qual?.round===1&&a.mode==='qualifying','selection '+JSON.stringify(a.qual));
    check(a.cars.length===Math.max(opponents,3)+1,'field');
    a=f(['start']);check(a.state==='countdown','green light sequence');
    for(let i=0;i<318&&r.state==='countdown';i++)r.step(pass);
    check(r.state==='running'&&r.qual&&r.me.q&&r.me.q.phase==='out','warm up');
    return r.me;
 }
 function cross(c,end,phase='hot',duration=108,offset=0){
    // The marker is crossed half a tick before the sample clock.
    Object.assign(c,{s:7004*c.q.line-.22,x:offset,v:52.8,rate:0,lateral:0,yaw:0,angle:0});
    c.q.phase=phase;c.q.began=end-duration;c.q.invalid='';c.q.active=true;
 }
 let m=begin();
 let a=f();check(a.qual.counts.join(',')==='12,9,6'&&a.qual.short,'knockout format');
 const phases=[a.qual.round];
 const total=r.qual.end;
 const order=m.q.line;
 cross(m,30,'out');r.time=30;r.step(pass);
 check(m.q.phase==='hot'&&m.q.line===order+1&&!m.q.best&&!m.lastLap,'out lap never counts');
 const before=m.q.began;
 cross(m,146,'hot',116);r.time=146;r.step(pass);
 const lap=m.q.best;
 check(Math.abs(lap-116-step/2)<.0002&&m.lastLap===lap,'interpolated flying lap');
 check(m.q.phase==='cool'&&m.q.completed===1,'cooling allocation');
 const old=m.q.best;
 cross(m,166,'cool',20);r.time=166;r.step(pass);
 check(m.q.best===old&&m.q.phase==='hot','cooling lap never sets a time');
 const halt=f(['P']);f([],.2);
 check(f().qual.left===halt.qual.left,'paused timer');f(['P']);
 a=f(['T','8']);check(m.q.phase==='cool'&&a.voice.includes('qAbort'),'abandon a hot lap');
 a=f(['T','8']);check(!m.q.nextHot,'hold cooling');
 f(['T','8']);check(m.q.nextHot,'prepare push');
 cross(m,197,'hot',31);m.q.invalid='越界';r.time=197;r.step(pass);
 check(m.q.best===old&&!m.q.lastValid,'invalid lap not ranked');
 for(const c of r.cars.slice(1)){Object.assign(c.q,{best:118+c.id,posted:151+c.id,done:true});c.finish=190}
 cross(m,total-.002,'hot',110);r.time=total-.002;r.step(pass);
 a=f();check(r.state==='qualResults'&&a.qual.finished&&a.qual.advanced&&a.qual.round===1&&a.qual.rank===1,'post-flag line '+JSON.stringify(a.qual));
 check(Math.abs(a.qual.best-110-step/2)<.0002,'started before flag counts');
 const firstGrid=a.qual.rows.map(t=>t.number);
 for(const [round,size] of [[2,9],[3,6]]){
   a=f(['Enter']);check(a.state==='countdown'&&a.qual.round===round&&a.cars.length===size,'advance to '+round);
   phases.push(a.qual.round);
   check(a.qual.best===0&&a.qual.rows.every(c=>!c.best&&firstGrid.includes(c.number)),'prior times cleared, identities retained');
   for(let i=0;i<318&&r.state==='countdown';i++)r.step(pass);
   m=r.me;
   for(const c of r.cars.slice(1)){Object.assign(c.q,{best:112+c.id,posted:r.time+1+c.id,done:true});c.finish=r.time}
   r.time=r.qual.end-.002;cross(m,r.time,'hot',106);r.step(pass);
   check(f().qual.finished&&r.state==='qualResults','finish session');
 }
 a=f();check(a.qual.complete&&a.qual.grid.length===12&&new Set(a.qual.grid.map(x=>x.number)).size===12,'full race order');
 const pole=m.number;
 a=f(['toRace']);check(a.state==='ready'&&a.lobby.page==='modes'&&a.mode==='race'&&a.gridPlace===1&&a.cars.length===12,'return to confirm race');
 check(a.cars[0].number===pole&&r.cars.slice(1).every(c=>c.s<r.me.s),'pole position on grid');
 const start=f(['start']);check(start.state==='countdown','explicit start from grid');
 m=begin(6);
 for(const c of r.cars.slice(1)){Object.assign(c.q,{best:100+c.id,done:true,posted:21+c.id});c.finish=21+c.id}
 m.q.phase='out';r.time=r.qual.end-step*.3;r.step(pass);a=f();
 check(a.state==='qualResults'&&!a.qual.advanced&&a.qual.rank===7&&a.qual.eliminated&&!a.qual.best,'no lap cut');
 a=f(['Enter']);check(a.state==='ready'&&a.mode==='race'&&a.gridPlace===7,'elimination proceeds to race confirmation');
 m=begin(4);const late=r.cars[2];
 for(const c of r.cars.slice(1))if(c!==late){c.q.done=true;c.finish=200}
 r.time=r.qual.end-step*.3;cross(m,r.time,'out');cross(late,r.time,'hot',81);
 late.s-=6;r.step(pass);a=f();
 check(!m.q.best&&m.q.done&&!late.q.done&&a.qual.waiting,'no new time started at flag');
 for(let k=0;k<180&&r.state==='running';k++)r.step(pass);
 check(late.q.best>80&&r.state==='qualResults','allow all hot cars to finish');
 m=begin(0,{qualFormat:'full'});
 a=f();check(a.qual.minutes.join(',')==='18,15,13'&&m.pit.stage&&a.qual.rows.length===4,'standard dates and pit departure');
 const b=m.s;
 for(let k=0;k<6200&&m.pit.stage;k++)r.step(pass);
 check(!m.pit.stage&&m.s>b&&m.q.phase==='out'&&m.q.best===0,'pit exit to outlap');
 return JSON.stringify({qualRounds:phases,field:12,final:6,late:late.q.best,grid:true,invalid:true,full:[18,15,13]});
})()
