// The user must confirm a starting mode. No input device can bypass this
// gate by holding a throttle or pressing a race restart shortcut at home.
(()=>{
 const run=(actions=[],options={})=>JSON.parse(apexFrame(JSON.stringify({actions,...options})));
 const press=(...keys)=>run(keys);
 const check=(a,t)=>{if(!a)throw Error('lobby: '+t)};
 const init=(mode='race')=>apex.init({introVersion:1,mode,options:{opponents:6,laps:5,track:'spa',vehicle:'ferrari',manual:true}});
 const inbox=(f,name)=>check(f.state==='ready'&&!f.ui&&f.lobby?.page===name,'expected '+name+' got '+[f.state,f.ui,JSON.stringify(f.lobby)]);
 init();
 let f=press();inbox(f,'home');
 check(f.lobby.actions.join('/')==='J/K/settings/prepare','four home choices');
 for(const key of ['W','Up','N','start','confirm','begin','modes']){
    f=run([key],{dt:.2,gas:1,wheelConnected:true});
    check(f.state==='ready'&&f.lobby.page==='home','early start '+key);
 }
 f=press('J','car:gt86','Enter');inbox(f,'home');check(f.options.vehicle==='gt86','vehicle retained');
 check(f.lobby.action==='prepare','after saving car advance to preparation');
 f=press('K','track:daytona','Enter');inbox(f,'home');check(f.track==='daytona','track retained');
 check(f.lobby.action==='prepare','after saving track advance to preparation');
 f=press('settings');inbox(f,'settings');
 check(f.lobby.actions.join('/')==='F10/F9/display/more','settings categories');
 f=press('display');inbox(f,'display');
 const q=f.quality;
 f=press('quality');check(f.quality!==q,'graphics');
 f=press('Escape','more');inbox(f,'more');check(f.lobby.actions.includes('exit'),'exit under more');
 f=press('Escape','Escape');inbox(f,'home');
 f=press('prepare');inbox(f,'event');
 check(f.lobby.actions.join('/')==='G/settings/shows/modes','event categories');
 for(const key of ['W','N','start'])inbox(press(key),'event');
 f=press('settings','Escape');inbox(f,'event');
 f=press('G','difficulty:ace','light:night','weather:dynamic','pattern:random','Enter');
 inbox(f,'event');check(f.lobby.action==='modes','after saving event focus on modes');check(f.options.level==='ace'&&f.options.light==='night'&&f.options.pattern==='random','racing settings');
 f=press('shows');inbox(f,'shows');
 check(f.lobby.actions.join('/')==='U/L/O/F7','demos');
 f=press('F7');check(f.ui==='moments','interactive races');inbox(press('Escape'),'shows');
 f=press('O');check(f.star&&f.demo&&f.state==='running','star demo');inbox(press('Escape'),'shows');
 f=press('L');check(!f.star&&f.demo&&f.state==='running','pro demo');inbox(press('Escape'),'shows');
 f=press('U');check(f.tutorial,'school');inbox(press('Escape'),'shows');
 f=press('Escape','modes');inbox(f,'modes');
 check(f.lobby.actions.join('/')==='choose:practice/choose:qualifying/choose:race/start','mode choices');
 f=press('choose:practice');inbox(f,'modes');check(f.mode==='practice'&&f.session&&f.cars.length===1,'practice');
 f=press('W');inbox(f,'modes');
 f=press('choose:qualifying');inbox(f,'modes');check(f.mode==='qualifying'&&f.profile.mode==='qualifying','qualifying selection');
 f=press('choose:race');inbox(f,'modes');check(f.cars.length===7&&f.track==='daytona'&&f.options.vehicle==='gt86','race selection');
 f=press('back');inbox(f,'event');
 f=press('back');inbox(f,'home');
 init();f=press('Enter');inbox(f,'event');f=press('Enter');inbox(f,'modes');
 f=press('Enter');inbox(f,'modes');check(f.lobby.action==='start','mode selected, focus on confirmation');
 f=press('Enter');check(f.state==='countdown'&&!f.lobby,'explicit confirmation');
 f=run([],{dt:.2,gas:.3});check(f.state==='countdown','countdown follows confirm');
 f=press('home');inbox(f,'home');
 const all=[];
 for(const id of ['race','practice','qualifying']){
    init();f=press('prepare','modes','choose:'+id,'start');
    check(f.mode===id&&f.state==='countdown'&&!f.ui,'launch '+id);all.push(id);
 }
 apex.init({mode:'time',introVersion:1},true);
 f=press();check(f.mode==='qualifying'&&f.lobby.page==='home','migrate old solo selection');
 return JSON.stringify({stages:3,launched:all,guarded:true,general:true,shows:4});
})()
