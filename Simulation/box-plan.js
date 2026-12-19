import {LEN,mod} from './track.js';
import {tyres,rainTyre} from './physics.js';
import {stopLoss} from './radio-timing.js';
import {pitCommit,wingService,stopDuration,weatherWindow,tyreFamily,stintTyre,tyreWearRate} from './pit.js';
import {coolingJob} from './failures.js';

const familyName={dry:'干胎',inter:'半雨胎',wet:'全雨胎'};
const onLap=n=>n===0?'本圈结束':n===1?'下圈结束':n===2?'两圈后':n+' 圈后';

// Distance since fitting is shared by all four wheels. The first tyre
// projected to reach 95% sets the last preferred stop, never the average.
export function tyreLife(race){
 const c=race.me;
 const distance=c.s-(c.pit.count?c.pit.fitAt:race.startOffset);
 const peak=Math.max(...c.wheels.map(t=>t.wear));
 const flat=c.wheels.some(t=>t.flat);
 let range=null;
 if(c.wearEnabled&&distance>=LEN*.45&&peak>.008){
   const worst=Math.min(...c.wheels.map(t=>t.wear>0?(.95-t.wear)/tyreWearRate(c,t,distance):Infinity));
   range=Math.max(0,worst/LEN);
 }
 const fraction=mod(c.s)/LEN;
 const gate=pitCommit-mod(c.s);
 const first=gate<=0||(!c.pit.planned&&gate<=Math.max(45,c.v*.9))?1:0;
 // The projected wear at the next finish determines the stop before it.
 const due=flat||peak>=.90?first:range==null?Infinity:Math.max(first,Math.ceil(fraction+range-1e-8)-2);
 return {range,peak,flat,first,due};
}
export function pitPlan(race,window=null){
 const m=race.me,p=m.pit,lap=Math.max(1,1+Math.floor(m.s/LEN));
 const wx=weatherWindow(m,race.climate,race.time,race.strategyLength);
 const {flat,range,peak,first,due}=tyreLife(race);
 const service=!!p.stage,urgent=flat||coolingJob(m)||wingService(m)||peak>=.90;
 const fraction=mod(m.s)/LEN;
 const pace=m.lastLap||race.climate.nominalLap||120;
 const limit=race.practice||race.qual?Math.ceil(race.remaining/pace+fraction-.24)-1:race.options.laps-lap-1;
 const final=limit<first||wx.reason==='finish';
 const loss=stopLoss(m);
 const result={loss,lap,peak,life:range,work:stopDuration(m),urgent,margin:window?.gap>0?window.margin:null,
   window:!!window?.open,wing:wingService(m),cooling:!!coolingJob(m),tyre:m.compound,options:[],now:wx.now,heading:'留在赛道'};
 const next=wx.laps??Infinity;
 const schedule=p.strategyLap>lap?p.strategyLap-lap:Infinity;
 let n=urgent||p.planned?first:Math.min(due,next,schedule);
 const useWindow=result.window&&peak>.35&&n===1&&!rainTyre(m.compound)&&next!==1;
 if(useWindow)n=0;
 const cause=service?'维修区接管':final?'比赛末段':flat?'爆胎，尽快进站':
   wingService(m)?'备好新前翼':coolingJob(m)?'检修散热回路':p.planned?'本次已预约':
   useWindow?'进站窗口已打开':n>limit?'当前无需进站':n===schedule?'按已选策略':n===next?'根据积水变化':'预计胎耗接近极限';
 result.cause=cause;
 const options=result.options;
 const add=(offset,key,note)=>{
   const tyre=tyres[key];
   if(!tyre||offset<first||offset>limit||options.some(a=>a.lap===lap+offset&&a.tyre===key))return;
   options.push({lap:lap+offset,tyre:key,title:onLap(offset)+' · '+tyre.name,note});
 };
 const keep=()=>options.push({lap:0,tyre:'',title:p.planned||p.strategyLap?'取消进站计划':'留在赛道',note:p.planned||p.strategyLap?'撤销预约，保持当前轮胎':'暂不安排停站'});
 if(service||final){
    result.heading=service?'维修区接管':'谨慎完赛';
    options.push({lap:0,tyre:'',title:'返回驾驶',note:service?'维修按当前方案执行':'已无合适的换胎窗口',close:true});
    return result;
 }
 // Before the projected crossover the current family is still optimal at
 // the service bay. Size the slick stint to the weather, not the whole race.
 const familyAt=at=>next<=at?wx.next:wx.current;
 const span=at=>Math.min(limit-at+1,next>at?next-at:Infinity);
 const target=at=>stintTyre(familyAt(at),span(at));
 if(n<=limit){
   const chosen=((p.planned||n===schedule)&&p.chosen)?p.next:target(n);
   const bridge=next<=limit&&next>n&&tyreFamily(chosen)===familyAt(n)&&wx.next!==familyAt(n);
   if(bridge){result.follow=wx.next;result.followLap=lap+next}
   add(n,chosen,bridge?'先跑 '+(next-n)+' 圈，预计再换'+familyName[wx.next]:cause);
   if(tyreFamily(chosen)!==familyAt(n))add(n,target(n),'按预计路况选胎');
   if(n>first)add(first,target(first),'提前停站，避开胎耗风险');
   else if(!urgent&&next!==n&&n+1<=limit&&due>n){
      add(n+1,target(n+1),'延长本段，留意胎耗');
   }
   if(!rainTyre(chosen)&&familyAt(n)==='dry'&&options.length<2){
      const alternative=chosen==='hard'?'medium':chosen==='soft'?'medium':span(n)<=2?'soft':'hard';
      add(n,alternative,alternative==='soft'||chosen==='hard'?'更快升温，留意磨耗':'更耐磨，延长下一段');
   }
   if(options.length<2&&rainTyre(chosen)&&!urgent&&next>n&&n+1<=limit)add(n+1,target(n+1),'延后一圈，随时关注积水');
   if(!urgent)keep();
   else if(options.length<3)options.push({lap:0,tyre:'',title:'保留原安排',note:'不改动已有预约',close:true});
 }else{
   keep();
   add(first,target(first),'提前更换，争取新胎速度');
   if(first+1<=limit&&due>first)add(first+1,target(first+1),'延长当前轮胎使用时间');
   else if(familyAt(first)==='dry')add(first,'hard','更耐磨，适合保守跑法');
 }
 result.options=options.slice(0,3);
 result.heading=result.options[0].title;
 return result;
}
export function applyPlan(race,option){
 const c=race.me,p=c.pit;
 if(!option||option.close||p.stage||race.state!=='running')return null;
 const lap=1+Math.floor(c.s/LEN);
 if(!option.tyre){
    if(p.planned||p.strategyLap)race.togglePit();
    return ['暂不进站，留在赛道。',['cancel']];
 }
 if(option.lap<lap||(option.lap===lap&&mod(c.s)>=pitCommit-Math.max(45,c.v*.9)))return ['已错过入口，请重新选择策略。',['planMissed']];
 p.next=option.tyre;p.chosen=true;p.planChoice=true;p.cancelled=-1;
 p.followLap=0;p.followTyre='';p.activated=false;
 p.strategyLap=option.lap>lap?option.lap:0;
 p.planned=!p.strategyLap;
 if(p.planned)return ['已预约，本圈结束换'+tyres[p.next].name+'。',['call',p.next]];
 return ['已安排第 '+option.lap+' 圈结束换'+tyres[p.next].name+'。',['planScheduled',option.lap,'planTarget',p.next]];
}
export function strategyCall(plan,auto=false){
 const a=plan.options[0],n=Math.round(plan.loss*10);
 let words=[],line='';
 if(auto){line='预计轮胎接近极限。';words.push('planAhead')}
 if(a.tyre){
   line+='建议第 '+a.lap+' 圈结束换'+tyres[a.tyre].name+'。';
   words.push('planPropose',a.lap,'planTarget',a.tyre);
   if(plan.follow){
     line+='预计第 '+plan.followLap+' 圈结束再换'+familyName[plan.follow]+'。';
     words.push('planFollow',plan.followLap,'planTarget',plan.follow==='dry'?'wxDryTyre':plan.follow);
   }
 }else if(a.close)return [plan.heading+'。',[plan.cause==='维修区接管'?'service':'wxFinish']];
 else{line+='暂时不用进站。';words.push('planStay')}
 line+='预计进站损失 '+(n/10).toFixed(1)+' 秒。';
 words.push('stopCost',Math.floor(n/10),'decimal',n%10,'second');
 if(auto){line+='可通过电台选择进站策略。';words.push('planRadio')}
 return [line,words];
}
