// The hardware range is the range reported by the driver. The car lock is
// independent: 360 total means 180 degrees either side of centre. No OS edits.
const spans=[0,180,210,240,270,300,320,360,400,420,450,480,540,600,720,900];
const hardware=[180,240,270,300,320,360,400,420,450,480,540,600,720,900];
const centres=[0,.5,1,1.5,2,3,4,5];
const cap=(x,a,b)=>Math.min(b,Math.max(a,x));
const valid=(xs,x,d)=>xs.includes(x)?x:d;
const advance=(xs,x,delta)=>xs[cap(xs.indexOf(x)+delta,0,xs.length-1)];
export function controllerSettings(c,options){
  const a=c?.keyboard,w=c?.wheel;
  return {picked:c?.picked===true,mode:c?.mode==='wheel'?'wheel':'keyboard',
    keyboard:{shift:a?.shift??!!options.tuning.shift,manual:a?.manual??!!options.manual},
    wheel:{shift:w?.shift??!!options.tuning.shift,manual:w?.manual!==false,
      source:valid(hardware,w?.source,900),range:valid(spans,w?.range,0),
      feedback:Number.isFinite(w?.feedback)?cap(Math.round(w.feedback/5)*5,0,100):80,
      gain:cap(Math.round(+w?.gain||100),60,160),dead:valid(centres,w?.dead,1),swap:!!w?.swap}};
}
export function rackRange(w,model){
  return w.range||({f1:360,f2:360,lemans:420,nascar:480,road:540,sport:540,jdm:540}[model.category]||540);
}
export function setControl(c,key,d){
  const w=c.wheel,profile=c[c.mode];
  d=d<0?-1:1;
  if(key==='scheme'){c.mode=c.mode==='wheel'?'keyboard':'wheel';c.picked=true}
  else if(key==='keyboard'||key==='wheel'){c.mode=key;c.picked=true}
  else if(key==='manual'||key==='shift')profile[key]=!profile[key];
  else if(key==='range')w.range=advance(spans,w.range,d);
  else if(key==='source')w.source=advance(hardware,w.source,d);
  else if(key==='feedback')w.feedback=cap(w.feedback+d*5,0,100);
  else if(key==='gain')w.gain=cap(w.gain+d*5,60,160);
  else if(key==='dead')w.dead=advance(centres,w.dead,d);
  else if(key==='swap')w.swap=!w.swap;
  else if(key==='restore'){
    if(c.mode==='wheel')c.wheel={shift:false,manual:true,range:0,source:900,gain:100,dead:1,feedback:80,swap:false};
    else c.keyboard={shift:false,manual:true};
  }
}
export function axisSample(c,v,raw){
  const w=c.wheel,range=rackRange(w,v),value=Number.isFinite(raw)?cap(raw,-1,1):0;
  const degrees=value*w.source*.5;
  const abs=Math.abs(degrees),limit=Math.min(range,w.source)*.5;
  const linear=cap((abs-w.dead)/Math.max(1,limit-w.dead),0,1);
  // A monotone response adjustment with a constant end stop. At 100% the
  // response is exactly linear after the deadband.
  const gain=w.gain/100;
  const mapped=linear*(gain+(1-gain)*linear);
  const applied=mapped*Math.sign(degrees);
  return {range,degrees,applied};
}
export function roadWheel(value,model,speedLimit){
  // A direct, vehicle-specific rack near centre. Progressively limit large
  // high-speed requests to avoid a discontinuity in tire slip at speed.
  const limit=(model.open?.342:model.category==='lemans'?.378:.418)*model.steering;
  const full=Math.min(limit,speedLimit*model.steering*1.32);
  const x=limit*value;
  if(full>=limit-.0001)return x;
  return full*Math.tanh(x/full)/Math.tanh(limit/full);
}
