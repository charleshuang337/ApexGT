(()=>{
 const r=apex.race;
 function check(ok,label){if(!ok)throw Error(label)}
 const frame=(cmd=[],dt=0,rewind=false)=>JSON.parse(apexFrame(JSON.stringify({actions:cmd,dt,rewind})));
 apex.init();
 const a=frame(['G','option:10:-1','option:11:-1','option:11:-1','confirm']);
 check(a.profile.options.weather==='dynamic'&&a.options.pattern==='clearing','timeline not saved');
 check(a.options.compound==='wet','rain start needs wet tyres by default');
 const b=frame(['G','option:11:1','option:11:1','confirm']);
 check(b.options.compound==='medium','dry start must clear wets');
 frame(['O']);
 const start=frame().climate;
 check(start.cloud<.1&&start.rain===0&&start.mean===0,'shower must start dry');
 for(let j=0;j<240;j++)frame([],.2);
 const wet=frame().climate;
 check(wet.mean>.32&&wet.line<wet.edge,'water accumulation and differential drying');
 const earlier=frame([],.2,true).climate;
 check(earlier.tick<wet.tick,'weather timeline did not rewind');
 check(r.climate.grid instanceof Float32Array,'corrupted water field on rewind');
 for(let j=0;j<500;j++)frame([],.2);
 const dry=frame().climate;
 check(dry.rain<.02&&dry.line<wet.line,'shower end');
 return JSON.stringify({start,wet,earlier,dry});
})()
