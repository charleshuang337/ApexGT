(()=>{
 const r=apex.race;
 function f(actions=[],dt=0,x={}){return JSON.parse(apexFrame(JSON.stringify({actions,dt,...x})))}
 const check=(v,s)=>{if(!v)throw Error('radio 2.5 '+s)};
 function boot(opts={}){
   apex.init({mode:'race',introVersion:1,options:{track:'spa',laps:8,opponents:2,wear:true,damage:true,weather:'clear',...opts}});
   r.state='running';r.time=113;r.count=0;
   r.laps=[{time:112,sectors:[31,72,112]}];r.lapStart=112;
   for(const [i,c] of r.cars.entries())Object.assign(c,{s:7004+[1500,1680,1340][i],aim:0,x:0,v:53,lastLap:[112,113.2,111.6][i],lapMark:1});
   return r.me;
 }
 const same=(a,b)=>a.subtitle===b.subtitle&&JSON.stringify(a.voice)===JSON.stringify(b.voice);
 const ask=n=>f(['T',String(n)]);
 let p=boot({weather:'drizzle',compound:'soft'});p.damage.nose=.21;p.wheels[1].wear=.61;
 let a=ask(1),b=ask(3);
 check(same(a,b)&&a.subtitle.includes('车头')&&a.subtitle.includes('胎温')&&a.subtitle.includes('磨耗')&&a.subtitle.includes('不适合当前路面')&&a.subtitle.includes('半雨胎')&&a.subtitle.includes('本圈结束'),'car status '+a.subtitle);
 check(a.voice.includes('nose')&&a.voice.includes('gripLoss')&&a.voice.includes('wxWrong')&&a.voice.includes('wxBoxNow'),'car voice');
 check(a.spokenLine.length<a.subtitle.length,'show concise caption while retaining full report');
 a=ask(7);check(a.voice.includes('wxWrong')&&a.weatherTip.now==='inter','weather status');
 p=boot({damage:false,wear:false});a=ask(3);check(a.voice.includes('disabled')&&a.subtitle.includes('胎温')&&a.subtitle.includes('适合'),'disabled damage');
 p=boot();r.cars[1].lastLap=112.5;
 const gap=ask(2),other=ask(5);
 check(same(gap,other)&&gap.subtitle.includes('180 米')&&gap.subtitle.includes('160 米')&&gap.subtitle.includes('1:52.000')&&gap.subtitle.includes('0.500 秒')&&gap.subtitle.includes('0.400 秒'),'combined gaps '+gap.subtitle);
 check(['backLap','leadingCar','myLap','ahead','behind'].every(t=>gap.voice.includes(t)),'gap voices');
 p.s+=400;a=ask(5);check(a.subtitle.startsWith('你是第一名。')&&a.voice[0]==='firstPlace'&&a.voice.filter(k=>k==='firstPlace').length===1,'leader first once');
 p=boot({weather:'rain',compound:'medium',opponents:0});p.wheels[0].flat=true;p.damage.front=.41;
 f();a=ask(1);check(['puncture','gripLoss','front','wxWrong'].every(k=>a.voice.includes(k)),'urgent + full condition');
 p=boot({opponents:0});
 const before=JSON.stringify(p.pit);
 a=ask(4);check(a.strategy?.options?.length>=2&&a.strategy.loss>0&&a.voice.includes('stopCost'),'options and cost');
 check(before===JSON.stringify(p.pit),'review is not a request');
 a=f(['Escape']);check(!a.strategy&&!p.pit.planned,'close without booking');
 p.wheels.forEach(t=>t.wear=.52);p.pit.fitAt=0;
 const plans=ask(4).strategy;
 check(plans?.options?.length>=2&&plans.options[0].tyre,'wear plan');
 const target=plans.options[0].lap;
 a=f(['1']);check(!a.strategy&&p.pit.chosen&&p.pit.next===plans.options[0].tyre,'take plan');
 check((target===2&&p.pit.planned)||target===p.pit.strategyLap,'book now or schedule');
 f(['B']);check(!p.pit.planned&&!p.pit.strategyLap,'manual cancel');
 p=boot({opponents:0,weather:'dynamic',pattern:'front',laps:12});p.s=0;p.lastLap=0;r.time=0;r.laps=[];
 const menu=ask(4).strategy,first=menu.options[0];
 check(first.lap>1&&first.tyre==='inter','future switch '+JSON.stringify(first));
 a=f(['1']);check(p.pit.strategyLap===first.lap&&!p.pit.planned,'future order not immediate');
 f(['B']);check(!p.pit.strategyLap&&!p.pit.planned,'B must cancel a future stop instead of bringing it forward');
 check(!p.pit.chosen&&p.pit.next===p.compound,'cancelled future compound must not leak to the next stop');
 f(['B']);check(!['inter','wet'].includes(p.pit.next),'next dry stop should not inherit cancelled inter');
 f(['B']);
 ask(4);f(['1']);check(p.pit.strategyLap===first.lap&&!p.pit.planned,'replan after cancellation');
 p.s=7004*(first.lap-1)+20;r.time=120*(first.lap-1);r.step({gas:.6,steer:0,brake:0});
 check(p.pit.planned&&!p.pit.strategyLap&&p.pit.next===first.tyre,'future order armed on the correct lap');
 p=boot({opponents:0});p.wheels.forEach(t=>t.wear=.52);
 let calls=0;
 for(let j=0;j<370;j++){a=f([],1/60,{gas:.4});if(a.voice.includes('planAhead'))calls++}
 check(calls===1,'proactive wear call once '+calls);
 // A forecast stop after the current tyres' remaining life must not
 // suggest extending the unsafe set until that weather window.
 p=boot({weather:'dynamic',pattern:'front',laps:10,opponents:0});
 p.wheels.forEach(w=>w.wear=.487);
 const projected=ask(7);
 check(projected.weatherTip.laps===0&&projected.voice.includes('planFirstWear'),'wear should take precedence '+projected.subtitle);
 const sequence=ask(4).strategy;
 check(sequence.options[0].lap===2&&sequence.options[0].tyre!=='hard'&&sequence.follow==='inter','timed bridge '+JSON.stringify(sequence));
 f(['Escape']);
 p=boot({opponents:0,weather:'rain',compound:'medium'});
 p.s=6480;f(['B']);check(p.pit.planned&&p.pit.next==='wet','fixed rain B books the appropriate tyre');
 f(['B']);f(['V']);const choice=p.pit.next;f(['B']);check(p.pit.next===choice,'button preserves manual selection');
 p=boot({opponents:0});p.wheels[3].wear=.94;
 const danger=ask(3);check(!danger.voice.includes('wxStay')&&danger.voice.includes('wxBoxNow'),'critical wear cannot advise staying out');
 p=boot();p.lastLap=112;p.s=8000;r.cars[1].s=8130;r.cars[2].s=7920;
 for(let j=0;j<17;j++){
   for(const c of r.cars)c.s+=15;
   r.time+=.25;f();
 }
 const measured=ask(2);check(measured.subtitle.includes('前车差距 2.2 秒')&&measured.subtitle.includes('后车差距 1.3 秒'),'measured gaps '+measured.subtitle);
 // An unscheduled wear/wing service must not fit the rain tyre selected
 // for a later lap. The later booking stays attached to the original lap.
 function scheduleFuture(){
   const c=boot({opponents:0,weather:'dynamic',pattern:'front',laps:12});
   c.s=0;c.lastLap=0;r.time=0;r.laps=[];
   const future=ask(4).strategy.options[0];
   f(['1']);check(c.pit.strategyLap===future.lap&&future.tyre==='inter','future setup');
   c.s=5740;r.time=82;c.v=43;
   return [c,future];
 }
 const tick=()=>r.step({gas:.6,steer:0,brake:0});
 const finishJob=c=>{
   const pit=c.pit;
   Object.assign(pit,{planned:false,stage:'box',duration:2.6,remain:.00001});
   tick();check(pit.stage==='waiting','tyre change');
   pit.stage='';
 };
 let [early,future]=scheduleFuture();
 early.wheels.forEach(w=>w.wear=.72);tick();
 check(early.pit.planned&&!early.pit.strategyLap&&!['inter','wet'].includes(early.pit.next),'wear bridge must be dry '+JSON.stringify(early.pit));
 finishJob(early);
 check(early.pit.strategyLap===future.lap&&early.pit.next===future.tyre&&!['inter','wet'].includes(early.compound),'future weather stop after emergency');
 [early,future]=scheduleFuture();ask(6);
 check(early.pit.planned&&early.pit.wingRequested&&!early.pit.strategyLap&&!['inter','wet'].includes(early.pit.next),'wing stop separate');
 finishJob(early);
 check(early.pit.strategyLap===future.lap&&early.pit.next===future.tyre,'wing retains strategy');
 [early,future]=scheduleFuture();ask(6);f(['B']);
 check(!early.pit.planned&&!early.pit.strategyLap&&!early.pit.followLap&&!early.pit.wingRequested,'cancel all');
 p=boot({opponents:0,weather:'rain',compound:'wet'});
 Object.assign(p.pit,{chosen:true,strategyLap:2,next:'inter'});
 const review=f([],.02);
 check(p.pit.next==='inter'&&p.pit.planned&&review.voice.includes('planWarn')&&review.voice.includes('wxWetTyre'),'recheck prior forecast, preserve driver option '+review.subtitle);
 check(!f([],.04).voice.includes('planWarn'),'no repeated forecast warning');
 p=boot({opponents:0,weather:'drizzle',compound:'medium'});
 Object.assign(p.pit,{weatherChoice:'inter',adviceId:1});
 const unsought=f();
 check(unsought.voice.includes('weatherBox')&&unsought.voice.includes('wxWrong')&&unsought.subtitle.includes('不适合当前路面'),'proactive advice explains fit '+unsought.subtitle);
 return JSON.stringify({status:b.subtitle,gaps:gap.subtitle,proposal:first,scheduled:true,proactive:calls});
})()
