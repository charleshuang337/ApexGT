(()=>{
 const f=(...actions)=>JSON.parse(apexFrame(JSON.stringify({actions,dt:0})));
 const err=[];
 const ok=(c,msg)=>{if(!c)err.push(msg)};
 apex.init({introVersion:1});
 ok(f().lobby.action==='prepare'&&f('W').state==='ready','initial focus must not start');
 ok(f('Right').lobby.focus===0&&f('Enter').ui==='garage','directional garage');
 f('Escape');
 ok(f('Y').ui==='setup'&&f().menu===10,'weather shortcut should focus weather');
 const drizzle=f('Right','Right');
 ok(drizzle.draft.weather==='drizzle'&&drizzle.draft.compound==='inter','drizzle and intermediate preset');
 const a=f('Right','Right');
 ok(a.draft.weather==='dynamic','enable dynamic from shortcut');
 ok(f('Down').menu===11&&f('Right').draft.pattern==='front','forecast row');
 const b=f('Enter');ok(b.profile?.options.pattern==='front'&&b.options.weather==='dynamic','saved weather');
 ok(f('G','weather:rain').draft.weather==='rain','one-click rain');
 ok(f().draft.compound==='wet','rain compound');
 ok(f('weather:dynamic','pattern:clearing').draft.pattern==='clearing','clickable rain to dry');
 ok(f('Escape').options.pattern==='front','editing may be cancelled');
 apex.init({introVersion:1});
 ok(f('prepare','shows','Enter').tutorial?.stage==='sight','D-pad opens the tutorial from demonstrations');
 ok(f('home','Escape','Escape','K').ui==='track','track from home');
 ok(f('Escape','Y').menu===10,'weather from home');
 ok(f('Escape','W').state==='ready'&&f('prepare','modes','start').state==='countdown','only confirm from event modes');
 if(err.length)throw Error(err.join(' / '));return 'weather, race, garage, track and lesson navigation passed';
})()
