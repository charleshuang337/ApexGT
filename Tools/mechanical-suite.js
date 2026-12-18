// Real car-to-car impact path, 120 Hz thermostat, garage and radio.
(()=>{
const r=apex.race,dt=apex.step;
const screen=(actions=[],dt=0,v={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...v})));
const check=(value,why)=>{if(!value)throw Error(why)};
const still={gas:0,brake:0,steer:0};
function run(damage=true,sim=false){
  apex.init({introVersion:1,mode:'race',options:{track:'spa',laps:5,vehicle:'ferrari',manual:false,wear:false,damage,opponents:1,tuning:{sim}}});
  r.time=26;r.state='running';r.count=0;
  const c=r.me;Object.assign(c,{s:1610,v:46,gear:4,x:0,aim:0});
  if(c.rig)c.rig.ratio=4;
  return c;
}
function crash(c,gap=22,front=false){
  const other=r.cars[1];
  Object.assign(other,{s:c.s+(front?5:-5),v:c.v+(front?-gap:gap),x:c.x,aim:c.x});
  r.collide(c,other);other.s=c.s+480;other.v=60;
  return screen();
}
let c=run(false),f=crash(c,24);
check(!f.cars[0].shatter&&!c.damage.rear&&!c.mechanical?.leak,'damage disabled');
c=run();f=crash(c,12,true);
check(f.cars[0].shatter?.part==='front'&&f.cars[0].shatter.age===0&&f.cars[0].shatter.speed>30,'front fragments');
const atBirth=f.cars[0].shards;
check(atBirth?.length>=6&&atBirth.every(t=>t.length===10&&t.every(Number.isFinite)),'world space fragments');
screen([],.15,{gas:.2});
const inFlight=screen().cars[0].shards;
check(inFlight.some((t,j)=>t[2]-atBirth[j][2]>9&&Math.abs(t[0]-atBirth[j][0])+Math.abs(t[1]-atBirth[j][1])>70),'no trajectory');
screen(['P']);check(JSON.stringify(inFlight)===JSON.stringify(screen([],.17).cars[0].shards),'fragments moving while paused');
screen(['P']);screen([],.06,{rewind:true});
check(screen().cars[0].shatter.age<.15,'fragment age rewind');
check(c.damage.front>.25&&!c.damage.nose&&!c.mechanical.leak&&f.voice.includes('wingReady'),'sacrificial nose failed');
c=run();f=crash(c,1.4,true);check(!f.cars[0].shatter,'paint scrape ejected debris');
c=run();r.step(still);const start=c.s;f=crash(c,24);
check(c.damage.rear>.73&&!c.retired&&c.mechanical.leak>.5&&f.cars[0].shatter.part==='rear','rear duct failure');
check(f.voice.includes('coolant')&&f.subtitle.includes('散热'),'engineer leak warning '+f.subtitle);
screen([],.18,{gas:1});
const event=r.history.frames.at(-2).cars[0];
check(event.shatter&&event.shatter.age<c.shatter.age&&event.mechanical.temp<c.mechanical.temp,'snapshot aliasing');
screen([],.13,{rewind:true});f=screen();
check(!r.me.mechanical.leak&&!f.cars[0].shatter&&!r.me.damage.rear&&r.me.s<start+.1,'debris stayed before contact');
const outcomes=[];
for(const sim of [false,true]){
  c=run(true,sim);crash(c,24);
  const stage=c.mechanical,entry=c.s;
  // Maintain the same straight-line test conditions, with matched control ticks.
  function hold(gas,n){
    for(let i=0;i<n&&!c.retired;i++){
      Object.assign(c,{s:entry,v:52,x:0,yaw:0,angle:0,rate:0,side:0,aim:0});
      r.cars[1].s=entry+1700;
      r.step({gas,brake:0,steer:0});
    }
  }
  hold(1,120*22);f=screen();
  check(stage.temp>113&&stage.reduction>.08&&!c.retired,'no derating '+JSON.stringify(stage));
  check(!f.cars[0].shatter&&f.voice.includes('limp'),'persistent debris or no warning');
  const hot=stage.temp;hold(.04,120*10);check(stage.temp<hot-2,'lift and cool');
  hold(1,120*82);f=screen();
  check(c.retired?.part==='动力单元'&&f.state==='retiring'&&f.voice.includes('engineOut'),'power unit retirement '+JSON.stringify(stage));
  outcomes.push([sim,hot,stage.temp,c.retired.time]);
}
c=run();crash(c,24);
const d=c.damage.rear;
c.damage.nose=.11;c.damage.front=.6;
c.s=6602;c.v=27;c.x=c.aim=1.5;c.contact=0;
screen(['V','B']);const phases=new Set();let box=0,done='';
for(let k=0;k<7800&&!c.pit.count;k++){
  r.cars[1].s=c.s+1300;
  const g=screen([],dt,{gas:.62});
  if(c.pit.stage==='box'){phases.add(c.pit.phase);box=c.pit.duration}
  if(c.pit.count)done=g.subtitle;
}
check(c.pit.count===1&&Math.abs(box-14.6)<.0001&&phases.has('cooling')&&phases.has('remove')&&phases.has('lock'),'cooling service '+box+' '+[...phases]);
check(c.damage.rear===d&&c.damage.nose===.11&&c.damage.front===0&&!c.mechanical.leak&&c.mechanical.temp<101&&done.includes('散热'),'service cleared unrelated damage '+done);
c=run();crash(c,49,true);
check(c.retired?.part==='车头'&&c.mechanical&&c.shatter,'nose retirement priority');
return JSON.stringify({outcomes,phases:[...phases],time:box,rewind:true,disabled:true,nose:true});
})()
