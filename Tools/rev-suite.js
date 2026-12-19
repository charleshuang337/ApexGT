// A held manual ratio reaches an audible limiter. Blips, finished runs,
// pause and releasing the pedal must not leave a stuck sound.
(()=>{
 const r=apex.race;
 const frame=(actions=[],dt=0,data={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...data})));
 const check=(ok,msg)=>{if(!ok)throw Error(msg)};
 const models=['ferrari','mclaren','mercedes','redbull','aston','williams','alpine','haas','racingbulls','audi','cadillac','499p','963','gr010','prema','art','mp','dams','mustang','camaro','camry','f40','enzo','laferrari','mcf1','p1','senna','cgt','918','gt3rs','c63','m5','rs7','gt86','mx5','s2000','rx7'];
 const results=[];
 function begin(key,sim=true,shift=true){
    apex.init({introVersion:1,mode:'time',options:{track:'spa',vehicle:key,manual:false,compound:'soft',tuning:{sim,shift}}});
    const grid=frame();check(grid.revCue&&!grid.revCue.limiter&&grid.revCue.band===0,'missing unlit grid cue');
    const c=r.me;r.state='running';r.count=0;r.time=7;c.s=1460;c.x=c.aim=0;
    return c;
 }
 for(const key of models){
    const c=begin(key);
    let first=0,cut=0,max=0,limit=0,phase=[],last=-1,light=0,amber=0,amberOff=0;
    for(let j=0;j<570;j++){
       const f=frame([],1/60,{gas:1});
       const x=f.revCue;
       max=Math.max(max,f.rpm);
       if(x.band===1){if(!first){first=j;light=x.at}if(x.bright)amber++;else amberOff++}
       if(x.limiter){cut++;limit=x.redline}
       if(x.band===2&&x.bright!==last){last=x.bright;phase.push(f.t)}
       if(cut>=70&&phase.length>=9)break;
    }
    check(first&&light<limit&&max>=.985*limit,'missing shift zone '+[key,first,light,limit,max]);
    // Even a short first gear must include a visible dark interval before
    // the first rapid blue pulse. Test the real rise of RPM every frame.
    check(amber>=3&&amberOff>=2,'shift cue stayed lit '+[key,amber,amberOff]);
    check(cut>=30&&phase.length>=7,'no audible and visible redline '+[key,cut,phase.length]);
    const pause=frame(['P']);
    const hold=frame([],.1,{gas:1});
    check(!pause.revCue.limiter&&!hold.revCue.limiter&&hold.revCue.bright===pause.revCue.bright,'pause '+key);
    frame(['P']);const release=frame([],1/60,{gas:0});
    check(!release.revCue.limiter,'limiter stuck on coast '+key);
    const second=frame(['E'],.14,{gas:.4});
    check(second.gear==='2'&&!second.revCue.limiter&&second.revCue.band===0,'after upshift '+key);
    results.push([key,light,limit,first,cut]);
 }
 const c=begin('ferrari');
 const waves=[];
 for(const f of [.963,1.002]){
   let edges=0,last=null;
   for(let i=0;i<120;i++){
     r.time=21+i/60;c.v=55;c.rig.ratio=c.gear=4;c.gas=1;c.rpm=c.rig.rpm=f*12500;
     const q=frame().revCue;
     if(last!==null&&q.bright!==last)edges++;last=q.bright;
   }
   waves.push(edges);
 }
 check(waves[0]>=6&&waves[1]>=waves[0]*1.7,'frequency '+waves);
 c.pit.stage='box';const boxed=frame();check(!boxed.revCue.limiter&&boxed.revCue.band===0,'pit warning');
 begin('gt86',false,true);
 let classic=0;
 for(let i=0;i<380;i++)if(frame([],1/60,{gas:1}).revCue.limiter)classic++;
 check(classic>12,'classic manual limiter');
 begin('gt86',true,false);
 let auto=0,alarm=0;
 for(let i=0;i<345;i++){const x=frame([],1/60,{gas:1}).revCue;if(x.band===1)auto++;if(x.limiter)alarm++}
 check(auto>1&&alarm<10,'automatic indicator '+[auto,alarm]);
 return JSON.stringify({models:results.length,first:results[0],last:results.at(-1),waves,classic,auto,alarm});
})()
