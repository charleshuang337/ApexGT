// Round transfers, ties, cuts, signed clocks and previous periods.
(()=>{
 const r=apex.race;
 const show=(actions=[],dt=0)=>JSON.parse(apexFrame(JSON.stringify({actions,dt})));
 const idle={gas:0,brake:0,steer:0};
 const check=(ok,title)=>{if(!ok)throw Error('Q grid '+title)};
 apex.init({mode:'qualifying',introVersion:1,options:{track:'spa',weather:'dynamic',pattern:'front',opponents:11,vehicle:'ferrari',tuning:{sim:false}}});
 show(['prepare','modes','start']);
 while(r.state==='countdown')r.step(idle);
 const names=r.cars.map(c=>c.number);
 // The driver and #1 have the same millisecond. #1 posted that time
 // first. #3 set a quicker time but has retired through structural damage.
 for(const c of r.cars){
   c.finish=203+c.id;
   Object.assign(c.q,{best:[108.88810,108.88842,109.3,105,110.4,111.7][c.id]||0,posted:c.id===1?151:194+c.id,done:true});
 }
 const hit=r.cars[3];
 hit.retired={time:210,part:'车头',elapsed:4.8,loss:.98};hit.damage.nose=.98;
 r.time=r.qual.end; r.step(idle);
 let f=show(),q=f.qual;
 check(q.finished&&q.advanced&&q.rank===2&&q.cutoff===5,'retirement and no-time do not promote '+[q.rank,q.cutoff,q.advanced]);
 check(q.rows[0].slot===1&&q.rows[1].slot===0,'milliseconds broken by earliest posting');
 check(q.grid.length===12&&q.grid.at(-1).slot===3,'retired car at back');
 const initial=r.time;
 q=show(['Enter']).qual;
 check(q.count===5&&q.round===2&&q.cutoff===5&&q.rows.every(t=>t.slot!==3&&t.slot<6),'valid field only');
 check(q.rows.every(c=>!c.best)&&r.time===initial,'reset the clock for laps only');
 while(r.state==='countdown')r.step(idle);
 const prior=r.climate;
 for(const c of r.cars){
   if(c.id===1)continue;
   Object.assign(c.q,{best:105.12+c.id,done:true,posted:r.time+c.id});
   c.finish=r.time;
 }
 Object.assign(r.cars[1].q,{phase:'hot',began:r.time-20});
 r.step(idle);
 q=show().qual;
 check(q.waiting&&q.rows[0].periods[0]===108.88810,'Q1 times available while waiting for Q2');
 const stopped=show(['P']).t;
 check(show([],0.17).t===stopped,'waiting pauses exactly');show(['P']);
 const before=r.time;
 show([],.1);
 check(Math.abs(r.time-before-.3)<.0001,'waiting uses 3x');
 Object.assign(r.cars[1].q,{done:true,best:112.2,posted:r.time});r.cars[1].finish=r.time;r.time=r.qual.end;r.step(idle);
 q=show().qual;
 check(q.advanced&&q.grid.length===12&&q.grid[0].periods.join()==='108.8881,105.12','full timing history');
 q=show(['nextQual']).qual;
 check(q.round===3&&q.count===5&&prior===r.climate,'water is retained on session change');
 while(r.state==='countdown')r.step(idle);
 for(const c of r.cars){
   c.finish=r.time;Object.assign(c.q,{done:true,best:c.id===0?0:112+c.id,posted:r.time+c.id});
 }
 r.time=r.qual.end;r.step(idle);q=show().qual;
 check(q.complete&&q.rank===5&&q.grid[4].slot===0&&q.grid.length===12,'Q3 without a time starts behind timed finalists');
 const expected=q.grid.map(k=>k.number);
 const grid=show(['toRace']);
 check(grid.gridPlace===5&&grid.state==='ready'&&grid.lobby.page==='modes','final confirmation required');
 check(r.cars.slice().sort((a,b)=>b.s-a.s).map(t=>t.number).join()===expected.join()&&names.every(n=>expected.includes(n)),'all qualifiers retained exactly once');
 check(!show(['G','option:1:-1','confirm']).gridPlace,'roster change invalidates grid');
 return JSON.stringify({count:12,actualFinal:5,noFakeTime:true,removedDNF:true,tie:true,priorTimes:true});
})()
