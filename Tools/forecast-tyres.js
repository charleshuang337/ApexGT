// Forecast advice must be audible and must not book, cancel or override a stop.
(()=>{
 const r=apex.race;
 const check=(ok,msg)=>{if(!ok)throw Error('Forecast: '+msg)};
 const frame=(actions=[],dt=0,opts={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...opts})));
 function boot(weather,compound,extra={},mode='race'){
  apex.init({mode,introVersion:1,options:{vehicle:'ferrari',track:'spa',opponents:0,laps:6,wear:false,manual:false,weather,compound,...extra}});
  r.state='running';r.count=0;r.time=5;r.me.v=47;r.me.s=3220;r.me.lastLap=120;
 }
 function ask(){
  const before=JSON.stringify([r.time,r.me.pit,r.me.s,r.climate.tick,r.me.compound]);
  const f=frame(['T','7']);
  check(!f.radio&&f.voice.length>=3&&f.weatherTip?.caption&&f.subtitle.endsWith(f.weatherTip.caption),'missing tyre text or sound '+f.subtitle);
  check(before===JSON.stringify([r.time,r.me.pit,r.me.s,r.climate.tick,r.me.compound]),'query edited race');
  return f;
 }
 const cases=[];
 for(const [weather,current,choice] of [['clear','wet','dry'],['overcast','inter','dry'],['rain','medium','wet'],['drizzle','soft','inter']]){
   boot(weather,current);const f=ask();const q=f.weatherTip;
   check(q.next===choice&&q.laps===0&&f.subtitle.includes('本圈结束')&&f.voice.includes('wxBoxNow'),'current lap '+f.subtitle);
   cases.push(f.subtitle);
   boot(weather,choice==='dry'?'hard':choice);
   const g=ask();check(g.weatherTip.reason==='keep'&&g.voice.includes('wxStay')&&g.weatherTip.next===choice,'hold '+weather);
 }
 boot('rain','hard');r.me.s=6700;
 let f=ask();check(f.weatherTip.laps===1&&f.voice.includes('wxBoxNext')&&f.subtitle.includes('下圈结束'),'missed pit entry');
 boot('rain','hard',{laps:1});f=ask();check(f.weatherTip.reason==='finish'&&f.voice.includes('wxFinish')&&!f.subtitle.includes('本圈结束进站'),'last lap');
 boot('rain','medium',{minutes:5},'practice');r.time=297;f=ask();check(f.weatherTip.reason==='finish','expired session');
 boot('rain','medium');r.me.pit.planned=true;r.me.pit.chosen=true;r.me.pit.next='inter';f=ask();
 check(f.voice.includes('wxOverride')&&r.me.pit.next==='inter'&&r.me.pit.planned,'manual tyre selection');
 boot('rain','medium');r.me.pit.stage='box';r.me.pit.duration=2.6;r.me.pit.remain=1.66;
 f=ask();check(f.weatherTip.reason==='locked'&&f.voice.includes('wxService'),'no pit demand in service');
 boot('dynamic','medium',{pattern:'front',laps:12});r.time=0;r.me.s=0;
 const rain=ask();check(rain.weatherTip.laps>=1&&rain.weatherTip.next==='inter'&&rain.voice.includes('wxRain'),'predict later before rain '+rain.subtitle);
 let two;
 for(let laps=5;laps<=19&&!two;laps++){
   boot('dynamic','medium',{pattern:'front',laps});r.time=0;r.me.s=0;
   const a=ask();if(a.weatherTip.laps===2)two=a;
 }
 check(two&&two.voice.includes('wxBoxTwo')&&two.subtitle.includes('两圈后'),'two-lap instruction');
 cases.push(two.subtitle);
 boot('dynamic','wet',{pattern:'clearing',laps:5});r.me.s=3090;r.time=1;f=ask();check(f.voice.includes('wxStop')&&f.weatherTip.laps>0,'forecast drying '+f.subtitle);
 cases.push(f.subtitle);
 boot('dynamic','medium',{pattern:'front',laps:6});r.me.s=1520;r.time=.6*r.climate.duration;r.step({gas:0,brake:0,steer:0});
 f=ask();check(f.weatherTip.next==='wet'&&f.weatherTip.laps===0,'heavy rain '+f.subtitle);cases.push(f.subtitle);
 boot('dynamic','medium',{pattern:'shower'});r.time=0;let auto;
 for(let i=0;i<40;i++){
    const a=frame([],.1);if(a.voice.includes('wxRain')){auto=a;break}
 }
 check(auto?.weatherTip&&auto.subtitle.endsWith(auto.weatherTip.caption),'auto forecast also needs advice');
 check(auto.voice.includes('wxStay')||auto.voice.includes('wxBoxNow')||auto.voice.includes('wxBoxNext')||auto.voice.includes('wxBoxTwo')||auto.voice.includes('wxLater'),'missing voiced window');
 return JSON.stringify({cases,auto:auto.subtitle,later:rain.subtitle});
})()
