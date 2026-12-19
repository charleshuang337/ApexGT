// Controller-level checks. No weather prediction may advance the live race.
(()=>{
 const r=apex.race,passed=[];
 const guard=(v,id)=>{if(!v)throw Error(id)};
 const frame=(actions=[],dt=0,input={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...input})));
 function start(pattern='shower',opts={}){
   const {weather='dynamic',minutes=5,manual=false,wheel=false}=opts;
   apex.init({mode:'practice',introVersion:1,controls:{mode:wheel?'wheel':'keyboard',wheel:{manual:false}},
     options:{track:'spa',weather,pattern,minutes,vehicle:'ferrari',manual,compound:pattern==='clearing'?'wet':'medium',tuning:{sim:true}}});
   r.state='running';r.count=0;r.time=0;
 }
 const ask=(data={})=>frame(['T','7'],0,data);
 const has=(f,k)=>f.voice.includes(k);
 const stepTo=t=>{let f;while(r.time<t-1e-6)f=frame([],Math.min(.125,t-r.time));return f||frame()};
 const gridId=()=>JSON.stringify([r.me.s,r.me.v,r.time,r.climate.tick,r.climate.line,r.climate.edge,r.me.compound,r.me.pit]);
 for(const weather of ['clear','overcast','drizzle','rain']){
   start('shower',{weather});const f=frame(['T','7']);
   guard(!f.radar&&!f.radio&&f.weatherTip&&f.voice.some(k=>k==='wxFit'||k==='wxWrong'),'fixed forecast without a changing radar '+weather);
 }
 passed.push('static weather isolation');
 start();
 const before=gridId(),rain=ask(),q=rain.radar;
 guard(q&&q.on>15&&q.on<35&&q.off>145&&q.off<175&&q.damp>q.on&&q.dry>q.off,'missing independent air and surface ETAs');
 guard(q.plot.length===25&&q.plot.every(p=>p.length===2&&p.every(n=>n>=0&&n<=1)),'bad radar graph');
 guard(!rain.radio&&has(rain,'wxRain')&&has(rain,'wxDamp')&&rain.subtitle.includes('赛车线')&&/[秒分]/.test(rain.subtitle),'manual onset, water and voice');
 guard(before===gridId(),'forecast mutated weather, car or pit plan');
 const paused=frame(['P']);const hold=frame([],.2);
 guard(hold.t===0&&JSON.stringify(hold.radar)===JSON.stringify(paused.radar),'forecast advanced on pause');
 frame(['P']);const follow=stepTo(4);
 guard(!has(follow,'wxRain')&&follow.radar.on<q.on-3,'manual request repeated or clock frozen');
 passed.push('query, pause, no side effects');
 start('front',{wheel:true});
 const rim=ask({wheelConnected:true,wheel:0});
 guard(rim.controls.prompts&&rim.radar.on>0&&rim.radar.off<0&&has(rim,'wxRain')&&!rim.radio,'wheel forecast');
 const later=stepTo(98),more=ask({wheelConnected:true,wheel:0});
 guard(more.radar.heavy>0&&more.radar.deep>0&&has(more,'wxHeavy')&&has(more,'wxDeep'),'intensification timing');
 guard(!later.radar.dry||later.radar.dry<0,'invented dry window');
 passed.push('rain intensifies, wheel query');
 start('clearing');
 const stopping=ask();
 guard(stopping.radar.off>80&&stopping.radar.dry>stopping.radar.off&&stopping.radar.on<0,'stopping and drying are distinct');
 guard(has(stopping,'wxStop')&&has(stopping,'wxDry')&&stopping.subtitle.includes('停雨'),'stop voice and subtitle');
 stepTo(stopping.radar.off+2);
 const damp=ask();
 guard(damp.climate.rain<=.015&&damp.radar.dry>0&&has(damp,'wxStopped')&&has(damp,'wxDry'),'post-rain water advisory');
 stepTo(stopping.radar.dry+12);
 const drying=ask();
 guard(drying.radar.dry<0&&has(drying,'wxClear'),'stable dry call');
 passed.push('post-rain lag and dry line');
 start('shower',{minutes:90});
 const endurance=ask();
 guard(endurance.radar.on>300&&has(endurance,'practiceMin')&&endurance.radar.dry>endurance.radar.heavy&&endurance.radar.dry<=5400,'long-session estimate');
 passed.push('minutes scale');
 start();
 let auto=0,stop=0,road=0,beforeRain=0,beforeStop=0;
 for(let i=0;i<1800;i++){
   const f=frame([],.125);
   if(has(f,'wxRain')){auto++;beforeRain=f.radar.on}
   if(has(f,'wxStop')){stop++;beforeStop=f.radar.off}
   if(has(f,'wxStopped'))road++;
 }
 guard(auto===1&&stop===1&&road===1&&beforeRain>6&&beforeStop>12,'duplicate or missing automatic message '+[auto,stop,road,beforeRain,beforeStop]);
 passed.push('automatic onset, stop and remaining water');
 start();
 let rewindCall;
 for(let i=0;i<24;i++){const f=frame([],.1);if(has(f,'wxRain'))rewindCall=f.t}
 guard(rewindCall>0,'no automatic start');
 const back=frame([],.2,{rewind:true});guard(!back.voice.length&&back.radar.on>0,'rewind spoke or lost forecast');
 while(r.time>.1)frame([],.2,{rewind:true});
 guard(r.time<rewindCall,'rewind window');
 let retrigger=0;for(let i=0;i<40;i++)if(has(frame([],.1),'wxRain'))retrigger++;
 guard(retrigger===1,'replayed branch did not rearm exactly once');
 passed.push('rewind rearms only the crossed forecast');
 start();r.me.damage.front=.8;
 const critical=frame([],.1);
 guard(!has(critical,'wxRain')&&critical.voice.some(k=>k==='wingBox'||k==='lostWing'),'urgent repair preemption');
 const locked=r.me.pit.planned;
 ask();guard(r.me.pit.planned===locked,'radar changed repair booking');
 passed.push('damage priority and pit independence');
 start('front');
 r.time=107;r.step({steer:0,gas:0,brake:1});
 const first=ask();
 guard(has(first,'wxHeavy'),'no weather report');
 let followAt=0;
 const spokenAt=r.time;
 for(let j=0;j<170;j++){
   const f=frame([],.1);
   if(f.voice.includes('weatherBox')){followAt=r.time-spokenAt;break}
 }
 guard(first.weatherTip&&first.voice.includes('wxWrong')&&(!followAt||followAt>7.1),'routine tyre advice interrupted forecast or lost '+followAt);
 passed.push('voice has time to finish before tyre plan');
 start('clearing');
 r.time=112;r.me.s=1520;r.step({steer:0,gas:0,brake:1});
 const answers=[];const answer=ask();
 for(let j=0;j<195;j++){
    const f=frame([],.1);
    if(f.voice.includes('weatherBox'))answers.push(f.voice[2]);
 }
 guard(answer.weatherTip.next==='dry'&&answer.voice.includes('wxDryTyre')&&!answers.length,'inconsistent wet-to-dry recommendations '+answers);
 passed.push('no intermediate call for a line dry by service');
 return JSON.stringify({passed,beforeRain,beforeStop});
})()
