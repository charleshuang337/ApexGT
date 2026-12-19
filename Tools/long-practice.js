// Full 90-minute practice with normal motion. Disable wear so the driver
// does not have to pit during this long timing and history test.
(()=>{
 const r=apex.race,frame=(actions=[],dt=0)=>JSON.parse(apexFrame(JSON.stringify({actions,dt})));
 apex.init({introVersion:1,mode:'practice',options:{track:'daytona',vehicle:'mustang',number:22,
   minutes:90,manual:false,laps:1,weather:'clear',wear:false,tuning:{sim:true}}});
 frame(['prepare','modes','start']);
 let steps=0,frames=0,checks=0,maxV=0;
 while(r.state!=='finished'&&steps<120*5410){
    r.step({gas:r.me.v<68?1:0,brake:r.me.v>71?.2:0,steer:0});
    ++steps;
    frames=Math.max(frames,r.history.frames.length);
    maxV=Math.max(maxV,r.me.v*3.6);
    if(steps%12000===0){
      const s=frame();++checks;
      if(s.state!=='running'||s.laps!==0||s.session.completed!==r.laps.length||s.cars.length!==1||s.t+s.session.left!==5400)
         throw Error('bad practice timing '+s.t+' '+s.session?.left+' '+r.laps.length);
    }
 }
 const end=frame();
 if(end.state!=='finished'||!end.summary.practice||!end.recordSet||end.session.left!==0||end.t!==5400||
   end.summary.laps<75||end.summary.log.length!==8||end.summary.log.at(-1)[0]!==end.summary.laps||
   r.laps.some(lap=>!Number.isFinite(lap.time)||lap.time<40||lap.time>86))throw Error('endurance result '+JSON.stringify(end.summary));
 return JSON.stringify({steps,checks,clock:end.t,laps:end.summary.laps,fast:end.summary.fast,last:end.session.previous,
   maxKmh:maxV,rewindFrames:frames,record:end.recordSet,rollingLog:end.summary.log});
})()
