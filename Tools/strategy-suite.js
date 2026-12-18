// The complete VM input path includes race state, text, phrase order and replay.
(()=>{
const r=apex.race,failed=[],passes=[],events=[];
function check(ok,msg){if(!ok)throw Error(msg)}
function test(name,fn){try{fn();passes.push(name)}catch(e){failed.push(name+' '+e.message)}}
const tick=(actions=[],dt=0)=>JSON.parse(apexFrame(JSON.stringify({actions,dt})));
function start(a=103.123,b=101.501,track='spa'){
 apex.init({options:{track,laps:5,opponents:2,manual:false}});
 r.state='running';r.count=0;r.time=110;r.laps=[{time:101.876,sectors:[32,64,101.876]}];r.lapStart=101.876;
 for(let j=0;j<3;j++)Object.assign(r.cars[j],{s:r.length/5+[405,529,321][j],x:0,aim:0,v:65,lapMark:1,lastLap:[101.876,a,b][j],gear:5});
 r.rank=2;return r.me;
}
function inspect(re,tag,line){
 check(re.test(line.subtitle)&&line.voice.includes(tag),'no '+tag+' in '+line.subtitle+' '+line.voice.join(' '));
}
test('manual lap report includes own time and unambiguous millisecond differences',()=>{
 start();const f=tick(['5']);
 check(f.subtitle.includes('1:41.876')&&f.subtitle.includes('1:43.123')&&f.subtitle.includes('1.247')&&f.subtitle.includes('0.375')&&f.voice.includes('myLap')&&f.voice.includes('fasterBy')&&f.voice.includes('slowerBy'),f.subtitle);
});
test('leader announcement comes first and still names the player lap',()=>{
 start();r.me.s+=300;const f=tick(['5']);check(f.voice[0]==='firstPlace'&&f.voice.includes('myLap'),f.subtitle);
});
test('automatic front closing pace once per lap',()=>{
 start();let f=tick();inspect(/前车.*1\.247/,'frontGain',f);events.push(f.subtitle);
 r.time+=12;f=tick();check(!f.voice.length&&!f.subtitle,'stale or repeated report');
 r.time+=101;r.me.lapMark++;r.cars[1].lapMark++;inspect(/前车/,'frontGain',tick());
});
test('automatic front pulls away',()=>{start(100.4);inspect(/前车.*1\.476/,'frontLoss',tick())});
test('clear +1.000 second boundary, silence inside',()=>{
 start(102.876);check(!tick().voice.length,'exactly 1s');
 start(102.877);inspect(/1\.001/,'frontGain',tick());
});
test('no speculative pace before both complete a lap',()=>{
 start(0);r.cars[1].lapMark=0;check(!tick().voice.length,'no front time');
 start();r.me.lastLap=0;r.me.lapMark=0;check(!tick().voice.length,'no own time');
});
test('rear only calls when it is catching us',()=>{
 start(101.8,104.1);check(!tick().voice.length,'rear falling away');
 start(101.8,99.02);inspect(/后车.*2\.856/,'rearGain',tick());
});
test('previous-lap rear car waits to cross the line',()=>{
 start(101.8,98);r.me.lapMark=2;r.cars[1].lapMark=2;check(!tick().voice.length,'unmatched laps');
 r.cars[2].lapMark=2;inspect(/后车/,'rearGain',tick());
});
test('two relevant pace calls do not cut each other off',()=>{
 start(104,100);const f=tick();inspect(/前车/,'frontGain',f);
 r.time+=.4;check(!tick().voice.length,'cut previous');
 r.time+=9;inspect(/后车/,'rearGain',tick());
});
test('moderate front-wing damage suggests service and explains downforce',()=>{
 const c=start();c.damage.front=.34;const f=tick();inspect(/前翼.*下压力.*进站/,'wingBox',f);events.push(f.subtitle);
 r.time+=.2;check(!tick().voice.includes('wingBox'),'repeated wing');
 c.damage.front=1;inspect(/前翼.*进站/,'lostWing',tick());
});
test('simultaneous left rear puncture and missing wing survive one update',()=>{
 const c=start();c.damage.front=1;c.wheels[2].flat=true;
 const f=tick();inspect(/左后轮.*爆胎.*进站/,'puncture',f);check(f.voice.includes('lostWing')&&f.voice.includes('gripLoss'),f.voice.join(' '));events.push(f.subtitle);
});
test('nose retirement, wing service and chassis are named separately',()=>{
 const c=start();c.damage.nose=.5;c.damage.front=.05;
 const f=tick(['1']);inspect(/车头.*50%/,'nose',f);check(f.voice.includes('front'),'missing separate wing');
});
test('combined structural and wing damage does not interrupt its own radio message',()=>{
 const p=start();p.damage.nose=.38;p.damage.front=1;
 const first=tick();check(first.voice.includes('lostWing')&&first.voice.includes('noseStop'),'missing combined advice '+first.voice);
 for(let k=0;k<15;k++){const f=tick([],.03);check(!f.voice.length&&f.subtitle===first.subtitle,'interrupt after '+k)}
});
test('pit window uses a measured time gap, includes an extra wing stop and does not spam',()=>{
 let c=start(101.8,103);r.cars[1].s=c.s+65;
 let window=null,count=0,prev;
 for(let i=0;i<260;i++){
   r.time+=.25;c.s+=16;r.cars[1].s=c.s+65;r.cars[2].s+=4;
   const f=tick();
   if(f.voice.includes('windowOpen')){window=f;count++}
   if(i===6)check(!count,'too early');
   prev=f;
 }
 check(window&&count===1&&window.pitWindow.gap>=window.pitWindow.loss,'window count '+count);
 check(window.subtitle.includes('进站窗口')&&window.pitWindow.loss>6,'bad estimate');events.push(window.subtitle);
 c.damage.front=1;r.time+=.5;
 check(tick().pitWindow.loss>=prev.pitWindow.loss+6.8,'wing change omitted');
});
test('no pit window when the only trailing car is in pit lane or this is the final lap',()=>{
 start(101.8,104);r.cars[2].pit.stage='box';
 check(!tick().pitWindow?.open,'pit lane');r.cars[2].pit.stage='';r.laps.length=4;check(!tick().pitWindow?.open,'final');
});
test('radio is muted while rewinding, then a reversed event can be called again',()=>{
 const c=start(101.8,104);tick([], .15);c.damage.front=.74;inspect(/进站/,'wingBox',tick());
 const reversed=JSON.parse(apexFrame(JSON.stringify({rewind:true,dt:.05})));
 check(!reversed.subtitle&&!reversed.voice.length&&r.me.damage.front===0,'rewind failed');
 tick([],1/60);r.me.damage.front=.74;inspect(/进站/,'wingBox',tick());
});
if(failed.length)throw Error(failed.length+' of '+(passes.length+failed.length)+' TR checks failed\n'+failed.join('\n'));
return JSON.stringify({passed:passes.length,events});
})()
