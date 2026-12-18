import clips from '../Content/Drive/voice.json' with {type:'json'};
import {spec} from './vehicles.js';
import {clamp} from './track.js';

const lessons=[
 ['sight','tutorialSight','先看清赛道','C','切换视角','C 在追尾、座舱、车鼻间切换，F4 切换高位和轮侧。','示范车自动驾驶。看远处的弯心，试试换个视角。'],
 ['grip','tutorialGrip','抓地力要留给转向','I','切换走线','入弯前在直线上刹车，转向时逐步松刹车。','观察油门与制动。压上草地、砂石或湿路肩时减小操作幅度。'],
 ['ers','tutorialERS','直道上释放 ERS','SPACE','试按加速','正赛中踩住油门，再按住空格或手柄 X 释放电能。','示范车自动部署。制动时会回收电能，留一些给下一条直道。'],
 ['aero','tutorialAero','速度改变下压力','H','查看数据','车速提高，气流让轮胎更贴地。慢弯可用的下压力更小。','观察当前速度及前轴下压力。车速减半时，气动载荷约剩四分之一。'],
 ['tow','tutorialTow','利用尾流完成超车','C','切换视角','在直道跟住前车，风阻会减小。有足够速度差再向侧面抽头。','乱流也会削弱下压力。入弯前留出刹车空间，超出车身后再回线。'],
 ['damage','tutorialWing','前翼与车头结构','H','查看车损','前翼损坏会让赛车在高速弯推头，可进站换翼恢复。','车头结构损伤无法靠换翼修复。严重损伤会退赛，可按 R 回溯。'],
 ['data','tutorialData','看懂四轮数据','H','打开车辆数据','按 H 查看每条轮胎接触的地面、温度、磨耗和抓地损失。','四轮会独立爆胎。单侧驶上草地或砂石时，额外阻力会让赛车跑偏。'],
 ['radio','tutorialRadio','跟车队工程师沟通','T','打开车队电台','按 T 打开 TR。1 查车损，2 查差距，3 查轮胎。','4 问进站策略，5 比较最新单圈。试试按 3 听一次轮胎报告。'],
 ['weather','tutorialWeather','留意雨量和积水','I','切换走线','赛前按 G，选择赛道天气。选动态后可以设置天气过程。','雨停后常用走线先干。走线绿色合适、黄色预备减速、红色制动。'],
 ['box','tutorialBox','安排进站时机','V','试选轮胎','用 V 选胎，B 预约或取消进站。小雨用绿色 I，深水用蓝色 W。','这里可以练习操作，示范车仍会完成整圈。正式驾驶时留意 TR 的进站提示。']
];
export function beginCoach(race,cam){
 const formula=spec(race.me).category==='f1'&&!!spec(race.me).manualERS;
 const topics=lessons.filter(l=>l[0]!=='ers'||formula).map(row=>[...row]);
 if(!spec(race.me).open){
   const d=topics.find(row=>row[0]==='damage');
   d[1]='tutorialSplitter';d[2]='前部空气动力与车损';d[5]='前部气动件损坏会削弱前轮的抓地，进站可以修复气动件。';
 }
 const cue=[0];
 for(const t of topics)cue.push(cue.at(-1)+Math.max(6.2,(clips[t[1]]?.[1]||0)/16000+1.35));
 return {topics,cam,cue,index:-1,pit:false,tried:false,tyre:race.me.compound,
   rate:Math.min(1,race.solution.duration/cue.at(-1)),length:race.solution.duration,clock:0};
}
export function coachTick(g,race,speak){
 const t=race.me.starClock??race.time;
 const clock=g.cue.at(-1)*clamp(t/g.length);
 let step=0;
 while(step<g.topics.length-1&&g.cue[step+1]<=clock)step++;
 if(step!==g.index){
   g.index=step;g.tried=false;
   speak(g.topics[step][1]);
 }
 g.clock=clamp((clock-g.cue[step])/(g.cue[step+1]-g.cue[step]));
}
export function coachView(g){
 if(!g||g.index<0)return null;
 const [stage,,title,key,action,hint,detail]=g.topics[g.index];
 return {stage,title,key,action,hint,detail,step:g.index+1,count:g.topics.length,progress:g.clock,tried:g.tried,pit:g.pit,tyre:g.tyre};
}
