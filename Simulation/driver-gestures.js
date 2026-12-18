// Steering-wheel coordinates in metres. Only record events on the physics clock.
// Use copy-on-write: the replay ring can share each immutable event and its start pose.
const mix=(a,b,u)=>a+(b-a)*u;
const smooth=x=>x<=0?0:x>=1?1:x*x*(3-2*x);
const pulse=(a,b,t)=>smooth((t-a)/(b-a));
const rest=s=>[s*.128,.029,.019];
const target=(s,row)=>[s*.103,.052-row*.032,.0415];
function pose(s,time,event){
  if(!event)return {tip:rest(s),row:0,reach:0,pressure:0};
  const {at,from,row,release}=event,age=time-at;
  const inwards=pulse(0,.116,age),outwards=pulse(.073,.202,time-release);
  const press=pulse(.116,.164,age)*(1-pulse(0,.055,time-release));
  const parked=rest(s),goal=target(s,row);
  const reach=mix(from.reach,1,inwards)*(1-outwards);
  const tip=goal.map((p,i)=>mix(mix(from.tip[i],p,inwards),parked[i],outwards));
  // Lift clear of the shoulders of the button before translating to another detent.
  const lift=4*(inwards*(1-inwards)+outwards*(1-outwards));
  // Reach a fixed clearance plane even if a new input interrupts another key.
  tip[2]=mix(tip[2],.0465,lift)-.0035*press;
  return {tip,row,reach,pressure:press};
}
function begin(c,t,side,row,held=false){
  const hand=side<0?'left':'right',last=c.hand?.[hand];
  if(row===last?.row&&t-last.at<.17&&!held){
    c.hand={...c.hand,[hand]:{...last,release:Math.max(last.release,t+.22)}};
    return;
  }
  const from=pose(side,t,last);
  c.hand={...c.hand,[hand]:{from,at:t,row,release:held?Infinity:t+.22}};
}
export function wheelButton(c,t,key){
  if(key==='T'||/^[1-5]$/.test(key))begin(c,t,-1,0);
  else if(key==='B'&&!c.pit.stage)begin(c,t,-1,1);
  else if(key==='H')begin(c,t,-1,2);
  else if(key==='V'&&c.pit.stage!=='box')begin(c,t,1,1);
  else if(key==='I')begin(c,t,1,2);
}
export function driverTick(c,time,gear,deploy){
  if(c.retired)return;
  if(+gear>0&&+c.gear>0&&gear!==c.gear&&c.v>.1){
    c.hand={...c.hand,[+c.gear>+gear?'up':'down']:time};
  }
  const e=c.hand?.right;
  if(e?.release===Infinity){
    if(!deploy)c.hand={...c.hand,right:{...e,release:Math.max(time,e.at+.175)}};
  }else if(deploy&&(!e||time>=e.release+.06)){
    begin(c,time,1,0,true);
  }
}
// Analytic two-link thumb. The pole points towards the driver's chest, with a
// small upward component. Neither phalanx is stretched, even on the lowest key.
function thumb(s,time,event){
  const p=pose(s,time,event);
  // The metacarpal rolls under the palm as the pad reaches across the wheel.
  // Derive this slide from the actual tip, so interrupted gestures stay continuous.
  const x=Math.abs(p.tip[0]),y=p.tip[1],r=Math.max(0,Math.min(1,(.128-x)/.025));
  const height=Math.max(-.55,Math.min(1,(y-.02)/.032));
  const base=[s*(.172+r*(-.009-.009*height)),-.015+r*(.001+.013*height),.054-.004*r];
  const delta=p.tip.map((v,i)=>v-base[i]);
  const d=Math.hypot(...delta),u=delta.map(x=>x/d);
  const k=-s*.52*u[0]+.05*u[1]+u[2];
  const pole=[-s*.52-u[0]*k,.05-u[1]*k,1-u[2]*k];
  const along=(.0425**2-.036**2+d*d)/(2*d);
  const off=Math.sqrt(Math.max(0,.0425**2-along*along))/Math.hypot(...pole);
  const joint=base.map((v,i)=>v+u[i]*along+pole[i]*off);
  return {...p,base,joint};
}
function pull(age){
  return pulse(0,.052,age)*(1-pulse(.083,.176,age));
}
// The first segment rises over the rim and the last two curl back towards
// the paddle. Drive the pad from the lever surface instead of rotating a rod.
function indexFinger(s,pull){
  const lever=pull*.157,cs=Math.cos(lever),sn=Math.sin(lever);
  const mcp=[s*.175,.026,.030];
  const bend=.078*pull,c=Math.cos(bend),q=Math.sin(bend);
  const pip=[s*(.175+.016*c-.022*q),.026+.022*c+.016*q,0];
  const pad=[s*(.083+.058*cs+.0138*sn),.0395,-.032+.058*sn-.0138*cs];
  const delta=pad.map((v,i)=>v-pip[i]);
  const len=Math.hypot(...delta);
  const axis=delta.map(t=>t/len);
  const normal=[s,.96,-.86],dot=normal.reduce((v,n,i)=>v+n*axis[i],0);
  const up=normal.map((n,i)=>n-dot*axis[i]);
  const a=(.039**2-.038**2+len*len)/(2*len);
  const h=Math.sqrt(Math.max(0,.039**2-a*a))/Math.hypot(...up);
  const dip=pip.map((v,i)=>v+axis[i]*a+h*up[i]);
  return {mcp,pip,dip,pad};
}
export function grip(c,time){
  const h=c.hand;
  const up=pull(time-(h?.up??-1)),down=pull(time-(h?.down??-1));
  return {up,down,left:{...thumb(-1,time,h?.left),...indexFinger(-1,down)},
     right:{...thumb(1,time,h?.right),...indexFinger(1,up)}};
}
