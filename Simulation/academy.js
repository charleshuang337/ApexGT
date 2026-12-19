// Each lesson starts from a repeatable physical state. Objectives are
// evaluated from the actual car, switch and radio states, at 120 Hz.
import {LEN,circuit,clamp} from './track.js';
import {spec} from './vehicles.js';
import {pitCommit} from './pit.js';
import {frontEfficiency,AERO} from './physics.js';

export function positionLesson(r,id){
 const c=r.me;
 const lane=circuit.id==='daytona'?2184:circuit.id==='sarthe'?2497:1498;
 const start=id==='box'?pitCommit-104:lane;
 const speed=id==='grip'?43:id==='tow'?39:id==='ers'?28:id==='box'?19:16;
 r.state='running';r.time=32;r.count=0;r.lapStart=32;
 r.sectors=circuit.splits.filter(x=>x<=start&&x<LEN).map(()=>0);
 for(const t of r.cars){
   const m=spec(t),velocity=t.id?speed+.8:speed;
   const gear=Math.max(1,m.gears.findIndex(g=>g>velocity*3.6+9)+1);
   Object.assign(t,{v:velocity,s:start+(t.id?24:0),x:0,aim:0,gear,yaw:0,
     rpm:Math.max(m.idle,.81*m.redline)});
   if(t.rig)t.rig.ratio=gear;
   if(t.box)t.box.ratio=gear;
 }
 if(id==='damage'){c.damage.front=.18;c.damage.nose=.08;c.noseNotice=true}
 c.goal={wait:true,done:false,first:0,held:0,stage:id,step:0,initial:speed,progress:0,base:c.power};
}
const texts={
 sight:['换一次视角，找到前方的弯心。','现在可以随时切换视角。','C','Y'],
 grip:['直线制动，车速至少降 20 km/h。','逐渐松开刹车，给转向留出抓地。','S','制动踏板'],
 ers:['踩油门并按住加速键，让电量实际下降。','留意右下角放电弧，继续保持。','空格','X'],
 aero:['打开车辆数据，观察前轴下压力。','加速 22 km/h，看前轴载荷上升。','H','十字键右'],
 tow:['踩下油门，跟在前车正后方。','保持尾流，注意和前车的距离。','W','油门踏板'],
 damage:['打开 TR。前翼损伤 18%，车头 8%。','选择「要求更换前翼」。结构损伤会保留。','T','十字键上'],
 data:['打开车辆数据。','保持面板开启，观察各轮温度和磨耗。','H','十字键右'],
 radio:['打开车队电台。','选择「车损与轮胎」，听工程师建议。','T','十字键上'],
 weather:['小雨，给下一站选择绿色 I 半雨胎。','继续切换，直到下一套胎显示绿色 I。','V','十字键左'],
 box:['选下一套胎，再预约进站。','保持油门接近入口，停稳后观察换胎。','V','十字键左']
};
const objectives={
 sight:'切换驾驶视角，找到入弯前的观察位置。',
 grip:'在直线减速 20 km/h，再松开制动。',
 ers:'配合油门持续放电，观察仪表中的电弧。',
 aero:'打开车辆数据，在加速时观察前轴载荷。',
 tow:'跟住前方赛车，利用尾流减小空气阻力。',
 damage:'通过车队电台要求更换受损的前翼。',
 data:'找到所有轮胎的地面、温度和磨耗。',
 radio:'打开车队电台，听取工程师的轮胎报告。',
 weather:'小雨来临，为下一站预选绿色半雨胎。',
 box:'预约进站，驶入维修区并实际完成换胎。'
};
export function goalSummary(id,model){
 return id==='damage'&&!model.open?'通过车队电台要求更换受损的前部气动件。':objectives[id];
}
const success={
 sight:'视角已切换。',grip:'先减速，再松开制动。',ers:'实际放电完成。制动可回收电量。',
 aero:'速度提高，前轴下压力随之增加。',tow:'已利用尾流，准备抽头前留好距离。',damage:'新前翼已预约。车头结构损伤会保留。',
 data:'车辆状态已查看。',radio:'已收到轮胎报告。',weather:'已选半雨胎，当前是浅积水。',box:'换胎完成。驶出维修区后再接管赛车。'
};
export function sampleGoal(r,g,input,dt,tele,radio,cam,initialCam){
 if(!g||g.wait||g.done||r.history.active||r.state!=='running')return;
 const c=r.me,id=g.stage,gas=c.gas,hold=ok=>{g.held=ok?g.held+dt:0};
 if(id==='sight'){g.progress=+(cam!==initialCam)}
 if(id==='grip'){
    if(!g.step&&c.brake>.22&&g.initial-c.v>=5.56){g.step=1;g.first=c.v}
    g.progress=g.step?.82:clamp((g.initial-c.v)/7.15,0,.78);
    if(g.step&&c.brake<.09)g.progress=1;
 }
 if(id==='ers'){
    hold(!!input.boost&&gas>.42&&c.boost&&c.power<g.base);
    g.step=+(g.held>.05);g.progress=g.held/.52;
 }
 if(id==='aero'){
    if(!g.step&&tele){g.first=c.v;g.step=1}
    if(!tele){g.step=0;g.progress=0}
    else g.progress=(c.v-g.first)/6.;
 }
 if(id==='tow'){
    hold(gas>.3&&c.tow>.24&&Math.abs(c.x-r.cars[1].x)<1.42&&r.cars[1].s-c.s>5.6);
    g.step=+(g.held>.06);g.progress=g.held/.72;
 }
 if(id==='damage'){
    g.step=+radio;g.progress=c.pit.wingRequested&&c.pit.planned?1:radio?.45:0;
 }
 if(id==='data'){hold(tele);g.step=+tele;g.progress=g.held/.79}
 if(id==='radio'){g.step=+radio;g.progress=g.asked?1:radio?.41:0}
 if(id==='weather'){g.step=+!!c.pit.chosen;g.progress=c.pit.next==='inter'?1:g.step*.45}
 if(id==='box'){
   if(c.pit.chosen)g.first=1;
   g.step=+(c.pit.planned||!!c.pit.stage);
   g.progress=c.pit.count>0?1:c.pit.stage==='box'?.82:c.pit.stage?.64:c.pit.planned?.42:g.first?.22:0;
 }
 g.progress=clamp(g.progress);g.done=g.progress>=1;
}
export function goalView(a,r,rim){
 if(!a||!r.me.goal)return null;
 const g=r.me.goal,[stage,,title]=a.topics[a.index],c=r.me;
 let [first,second,k,w]=texts[stage];
 let cue=g.done?success[stage]:g.step?second:first;
 if(stage==='damage'&&!spec(c).open)cue=cue.replace('前翼损伤','前部气动件损伤');
 let key=rim?w:k;
 if(g.step&&stage==='damage')key=rim?'十字键 · A':'6';
 if(g.step&&stage==='radio')key=rim?'十字键 · A':'3';
 if(g.step&&stage==='aero')key=rim?'油门踏板':'W';
 if(stage==='box'&&g.first&&!g.step){key=rim?'十字键下':'B';cue='预约换胎，车组会提前准备。'}
 if(g.step&&stage==='box'){key=c.pit.stage?'PIT':rim?'油门踏板':'W';if(c.pit.stage)cue='限速接管中，等待车组完成换胎。'}
 if(stage==='grip'&&g.step)key=rim?'松开踏板':'松开 S';
 if(c.retired||r.state==='finished'&&!g.done){cue='当前路段已结束，请从本节点重试。';key=rim?'LSB':'N'}
 const down=c.rig?.frontG??AERO*c.v*c.v*spec(c).aero*.454*frontEfficiency(c)/9.81;
 return {id:stage,title,waiting:g.wait,done:g.done,step:a.index+1,count:a.topics.length,
   cue,key,progress:g.progress,complete:a.index===a.topics.length-1,downforce:down,
   value:stage==='aero'?down.toFixed(3)+' G':stage==='tow'?Math.round(c.tow*100)+'%':
     stage==='grip'?Math.round(c.v*3.6)+' KM/H':stage==='ers'?Math.round(c.power*100)+'%':
     stage==='box'||stage==='weather'?({soft:'S',medium:'M',hard:'H',inter:'I',wet:'W'})[c.pit.next]:'',retry:!!c.retired};
}
