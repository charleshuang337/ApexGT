// Run with the native QuickJS bridge and with the same source used by Node.
(()=>{
 const check=(ok,tag)=>{if(!ok)throw Error('2.5 '+tag)};
 const frame=(actions=[],dt=0,input={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...input})));
 const at=(...keys)=>frame(keys);
 const r=apex.race;
 const init=(options={},mode='race')=>apex.init({mode,introVersion:1,options});
 init();
 let f=at('G','weather:dynamic','pattern:random','light:night','difficulty:ace');
 check(f.draft.pattern==='random'&&f.draft.light==='night'&&f.draft.level==='ace','direct setup selections');
 check(!f.forecast?.length&&f.startWeather&&f.startTyre,'hide chart until start, show conditions');
 const start=f.startWeather,tyre=f.startTyre;
 f=at('Enter');
 const profile=f.profile;
 check(f.state==='ready'&&f.night&&f.options.pattern==='random'&&f.options.level==='ace','save to grid');
 check(profile.options.light==='night'&&profile.options.pattern==='random'&&!['seed','sequence','kind'].some(k=>k in profile.options),'profile stores intent');
 check(f.climate.label===start&&f.cars[0].compound===tyre&&!f.radar,'grid match');
 const initial=r.climate.sequence;
 check(initial&&r.cars.length===6,'field and timeline');
 at('F6','K','Escape','G','Enter');
 check(r.climate.sequence===initial,'reselect settings cannot roll a different race');
 f=at('Y','light:day','pattern:clearing','Escape');
 check(f.options.light==='night'&&r.climate.sequence===initial,'cancel must discard changes');
 f=at('G','option:3:1');const override=f.draft.compound;
 f=at('Enter','prepare','modes','start');check(f.state==='countdown'&&f.night&&f.cars[0].compound===override&&override!==tyre,'explicit tyre override');
 r.state='running';r.count=0;r.time=2;
 f=frame([],1/60);
 check(f.radar?.plot?.length===25&&r.climate.sequence===initial,'ingame weather data');
 const stamp=JSON.stringify(f.radar);
 f=at('P');frame([],.2);f=frame([],.14);
 check(f.state==='paused'&&JSON.stringify(f.radar)===stamp&&r.climate.sequence===initial,'pause');
 at('P');
 for(let i=0;i<19;i++)frame([],.05,{gas:.7});
 const active=r.time;
 f=frame([],.2,{rewind:true});check(f.rewind&&r.time<active&&r.climate.sequence===initial,'rewind');
 f=at('N');check(r.climate.sequence===initial&&f.cars[0].compound===override&&f.night,'restart follows same draw');
 f=at('home');check(r.climate.sequence!==initial&&f.state==='ready'&&f.cars[0].compound===f.startTyre,'new event');
 const families=new Set(),seeds=new Set(),starts=new Set();
 const real=Math.random;
 try{
   for(let i=0;i<36;i++){
     Math.random=()=>((i*17+4)%37+.25)/37;
     apex.init(profile);
     f=at();const w=r.climate.sequence;
     check(w&&f.night&&f.options.pattern==='random'&&f.cars[0].compound===f.startTyre,'new profile');
     check(r.cars.slice(1).every(k=>f.climate.mean===0||k.compound===f.startTyre),'AI wet-grid tyres');
     families.add(w.kind);seeds.add(w.seed);starts.add(f.startTyre);
   }
 }finally{Math.random=real}
 check(families.size===3&&seeds.size===36&&starts.has('wet')&&starts.has('medium')&&starts.has('inter'),'variation '+[families.size,seeds.size,...starts]);
 init({weather:'dynamic',pattern:'shower',light:'auto'});
 f=at('Y','Down','Right','Right','Right','Down','Left');
 check(f.menu===12&&f.draft.pattern==='random'&&f.draft.light==='night','keyboard / D-pad');
 f=at('Right','Enter');check(!f.night&&f.options.light==='auto','time-of-day wrap');
 for(const weather of ['clear','overcast','drizzle','rain','dynamic']){
   init({light:'night',weather,pattern:'front',level:'easy'});
   f=at('G','Down','Down','Right');check(f.menu===2&&f.draft.level==='normal','difficulty row');
   f=at('difficulty:pro','Enter');check(f.options.level==='pro'&&f.night,'difficulty + night');
   f=at('G','difficulty:easy','Escape');check(f.options.level==='pro','cancel difficulty');
   f=at('G','light:sunset','Enter');check(!f.night&&f.twilight===1,'sunset restored');
   f=at('G','light:day','Enter');check(!f.night&&f.twilight===0,'day restored');
 }
 for(const mode of ['time','practice']){
   init({level:'pro',opponents:7,weather:'dynamic',pattern:'random',light:'night'},mode);
   f=at('G','Down');check(f.menu===3,'skip opponents '+mode);
   f=at('difficulty:easy','option:1:-1','Enter');check(f.options.level==='pro'&&f.options.opponents===7&&f.cars.length===1,'solo preserves settings');
   f=at('Tab');check(f.night&&f.options.level==='pro','return from solo');
 }
 init({opponents:0,level:'ace'});f=at('G','difficulty:easy','Enter');check(f.cars.length===1&&f.options.level==='easy','choose difficulty without adding AI');
 init({level:'bad',light:'bad',pattern:'bad'});f=at();check(f.options.level==='normal'&&f.options.light==='auto'&&f.options.pattern==='shower'&&!f.night,'old save cleanup');
 return JSON.stringify({night:true,levels:4,families:[...families],starts:[...starts],seeds:seeds.size,retry:true,rewind:true});
})()
