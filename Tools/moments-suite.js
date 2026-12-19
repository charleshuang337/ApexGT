(()=>{
 const check=(ok,why)=>{if(!ok)throw Error(why)},frame=(actions=[],dt=0,input={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...input})));
 const preset={introVersion:1,mode:'time',cam:1,options:{vehicle:'s2000',number:44,track:'sarthe',weather:'dynamic',pattern:'clearing',laps:4,manual:true,tuning:{sim:true}}};
 const init=(id,act='watch')=>{
   apex.init(preset);
   const q=frame(['F7']);
   check(q.ui==='moments'&&q.menu===0,'no episode selection');
   const f=frame(['moment:'+id,act]);
   check(f.moment?.id===id&&f.state==='running','wrong episode or state');
   return f;
 };
 const times=[];
 for(const fps of [30,60,90,144]){
   let f=init(0);check(f.cars[0].s===1420&&f.cars[1].s===1443&&f.track==='spa','wrong draft grid');
   let pulled=false,seat=false,cut=false,peak=0,passAt=0;
   for(let k=0;k<fps*8&&f.ui!=='momentend';k++){
     f=frame([],1/fps);const hero=f.cars[0];
     check(!f.recordSet&&!hero.damage.body&&!hero.damage.front,'collision or invalid record');
     if(f.rank===2&&f.cam===1){seat=true;if(hero.x>2)pulled=true}
     if(f.rank===1&&!cut){check(f.cam===0&&hero.x>2&&seat&&pulled,'view did not cut at the pass');cut=true;passAt=f.t}
     peak=Math.max(peak,f.tow);
   }
   check(f.ui==='momentend'&&peak>.74&&cut&&f.rank===1&&Math.abs(f.cars[0].x)<.12,'incomplete overtake');
   times.push([fps,passAt,f.cars[0].s]);
   const restored=frame(['Escape']);
   check(restored.options.vehicle==='s2000'&&restored.options.track==='sarthe'&&restored.options.weather==='dynamic'&&restored.options.laps===4&&restored.options.tuning.sim&&restored.cam===1&&restored.mode==='time','profile lost');
 }
 check(times.every(v=>Math.abs(v[2]-times[0][2])<.00001),'render rate changes distance');
 let f=init(1);let close=0;
 for(let k=0;k<300&&f.ui!=='momentend';k++){
   f=frame([],1/60);const [a,b]=f.cars;
   check(!a.damage.body&&!a.damage.front,'side contact');
   if(Math.abs(b.s-a.s)<2.1&&Math.abs(b.x-a.x)>2.08)close++;
 }
 check(f.track==='daytona'&&close>140&&f.ui==='momentend','missing banked corner overlap');
 f=init(2);
 for(let k=0;k<310&&f.ui!=='momentend';k++)f=frame([],1/60);
 check(f.ui==='momentend'&&f.rank===2&&Math.abs(f.moment.gap-.095204)<.000005&&!f.recordSet,'finish gap '+JSON.stringify(f.moment));
 check(f.moment.advantage< -5.8&&f.moment.advantage> -8.5,'lost live distance after rival crossed '+f.moment.advantage);
 const take=frame(['take']);check(take.moment?.drive&&take.state==='running','take from end');
 const v=take.cars[0].v;
 for(let i=0;i<8;i++)f=frame([],1/60,{brake:1});
 check(f.cars[0].v<v-1,'braking not handed over');
 f=init(0);f=frame([],.14);
 const freeze=frame(['P'],.07);check(freeze.state==='paused'&&frame([],.11).t===freeze.t,'no playback pause');
 f=frame(['P','Enter'],.01);check(f.moment.drive&&f.options.manual===true,'no handover or saved steering ignored');
 f=frame(['M']);check(f.profile.options.vehicle==='s2000'&&f.profile.cam===1&&f.profile.mode==='time','settings leaked from episode');
 const menu=frame(['F7']);check(menu.ui==='moments'&&menu.options.vehicle==='s2000','picker did not restore original profile');
 check(!frame(['Escape']).ui,'picker cannot be dismissed');
 f=frame(['F7','Left','SpaceBar']);
 check(f.moment.drive&&f.moment.id===2,'gamepad entry');
 f=frame(['F7','Right','Enter']);
 check(f.moment.id===0&&!f.moment.drive,'episode wrap');
 f=frame(['F4'],.05);
 check(f.cam===3&&!f.moment.autoCam,'camera override');
 f=frame(['blur'],.01);
 check(f.state==='paused','blur did not pause');
 f=frame(['N']);check(!f.moment.drive&&f.cars[0].s===1420,'watch restart');
 f=frame(['Escape','prepare','modes','start']);check(!f.moment&&f.state==='countdown'&&f.options.vehicle==='s2000','ordinary start after episode');
 return JSON.stringify({times,close,final:0.095204});
})()
