(()=>{
const assert=(a,t)=>{if(!a)throw Error(t)},r=apex.race;
const f=(actions=[],dt=0,vars={})=>JSON.parse(apexFrame(JSON.stringify({dt,actions,...vars})));
const start=(vehicle='ferrari',track='spa',entry='U')=>{
 apex.init({introVersion:1,mode:'practice',cam:1,options:{vehicle,track,laps:6,opponents:3,manual:false,weather:'overcast',line:'corners',minutes:30,compound:'hard',tuning:{sim:true,shift:true}},records:{previous:31}});
 return f([entry]);
};
start();
let s=f(['K']);
assert(s.ui==='chapters'&&s.chapters?.length===10&&s.chapters[2].id==='ers','select lesson node');
const time=s.t;assert(f([],.2).t===time,'chapter screen advanced race');
assert(f(['Down','Down']).menu===2,'move chapter selection');
s=f(['SpaceBar']);assert(s.tutorial?.stage==='ers'&&s.star&&s.t>2,'watch selected node');
s=f(['Enter']);assert(s.drill?.id==='ers'&&s.drill.waiting&&!s.demo,'take control from video');
const stay=f([],.2);assert(s.t===stay.t&&!stay.feedback&&!stay.drill.done,'wait for actual driver');
assert(!f([],.13,{boost:true}).drill.done,'enable ERS without throttle');
s=f(['N']);assert(s.drill.waiting,'retry');
s=f([],.15,{gas:1,boost:true});
assert(s.cars[0].boost&&s.power<1&&!s.drill.done,'validate actual deployment');
for(let i=0;i<5;i++)s=f([],.12,{gas:1,boost:true});
assert(s.drill.done&&s.state==='paused','ERS completion');
s=f(['Enter']);assert(s.drill.id==='aero'&&s.drill.waiting,'next task');
s=f(['home']);assert(!s.drill&&!s.tutorial&&s.mode==='practice'&&s.session.total===1800&&s.cam===1&&s.options.laps===6&&s.options.weather==='overcast'&&s.options.compound==='hard'&&s.options.line==='corners','restore driver setup');
for(const model of ['gt3rs','499p','mustang','prema']){
 start(model);let course=f(['K']);assert(course.chapters.length===9&&!course.chapters.some(t=>t.id==='ers'),'ERS leaked '+model);
 assert(f(['Enter']).drill.id==='sight','start selected non-F1');
}
const completed=[];
function launch(id,track='spa'){
 start('ferrari',track);
 const pick=f(['K']),ix=pick.chapters.findIndex(q=>q.id===id);
 assert(ix>=0,'no node '+id);
 const drill=f(['chapter:'+ix,'Enter']);
 assert(drill.drill?.id===id&&drill.drill.waiting&&drill.cars[0].vehicle==='ferrari','jump '+id);
 const still=f([],.18);
 assert(still.t===drill.t&&still.cars[0].s===drill.cars[0].s&&!still.drill.done,'idle pass '+id);
 return drill;
}
function check(id){
 const a=f();assert(a.drill.done&&a.state==='paused'&&!a.recordSet&&!a.summary,'incomplete '+id+' '+JSON.stringify(a.drill));
 const choose=f(['K']);
 assert(choose.chapters.find(s=>s.id===id).passed,'node history');
 const b=f(['Escape']);assert(b.drill?.id===id,'cancel selection');completed.push(id);
}
launch('sight');f(['C'],.05);check('sight');
launch('grip');f([],.19,{brake:.8});f([],.19,{brake:.8});f([],.18,{brake:.73});f([],.09,{brake:0});check('grip');
launch('aero');f(['H']);for(let k=0;k<30&&!f().drill.done;k++)f([],.1,{gas:1});check('aero');
launch('tow');for(let j=0;j<28&&!f().drill.done;j++)f([],.08,{gas:.77});check('tow');
launch('damage');f(['T','6'],.05);check('damage');
launch('data');f(['H']);for(let j=0;j<9;j++)f([],.1,{gas:.3});check('data');
launch('radio');f(['T','3'],.05);check('radio');
launch('weather');f(['V','V'],.05);check('weather');
for(const circuit of ['spa','sarthe','daytona']){
 launch('box',circuit);
 f(['V','B']);
 for(let i=0;i<510&&!f().drill.done;i++)f([],.2,{gas:.68});
 check('box');
}
launch('data');f(['H'],.18);const p=f(['P']);
assert(p.state==='paused'&&p.t===f([],.2).t,'manual pause');
f(['P']);assert(f(['N']).drill.waiting,'retry after pause');
const q=f(['M']);assert(q.profile?.options.weather==='overcast'&&q.profile.records.previous===31&&q.profile.mode==='practice'&&q.profile.options.tuning.shift,'training changed profile');
apex.init({},true);assert(f(['chapters']).ui==='chapters','fresh start chapter choice');
apex.init({},true);assert(f(['handsOn']).drill?.id==='sight','fresh start hands on');
return JSON.stringify({completed,keyboard:true,video:true,restore:true,openers:true});
})()
