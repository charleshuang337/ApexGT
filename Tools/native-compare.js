(()=>{
  const use=globalThis.apexContact;
  if(typeof use!=='function')throw Error('Compiled contact solver absent');
  const check=(condition,why)=>{if(!condition)throw Error(why)};
  const r=apex.race,rows=[];
  const compounds=['soft','medium','hard','inter','wet'];
  const cases=[
    ['ferrari','spa','clear'],['mclaren','spa','rain'],['mustang','daytona','clear'],
    ['963','sarthe','rain'],['prema','spa','overcast'],['918','sarthe','clear'],
    ['gt3rs','spa','clear'],['m5','spa','rain'],['s2000','sarthe','clear'],
    ['ferrari','spa','dynamic']
  ];
  const extract=c=>[c.x,c.s,c.yaw,c.v,c.angle,c.acc,c.rate,c.latAcc,c.lateral,c.skid,c.wheelSlip,c.off?1:0,c.curb?1:0,
    ...c.wheels.flatMap(w=>[w.mu,w.water,w.load,w.slip,w.usage,w.wear,w.temp,w.spin,+w.flat])];
  let examined=0,peak=0;
  for(const [vehicle,track,weather] of cases){
    apex.init({mode:'time',options:{vehicle,track,weather}});
    r.state='running';r.time=1;r.count=0;
    const initial=structuredClone(r.me);
    for(let n=0;n<90;n++){
      const c=structuredClone(initial);
      c.s=233+n*29.121;c.x=[-1,.2,4,-5.05,6.91,7.2,7.87,-9.55,-11.98,14.5][n%10];
      c.v=3.6+(n*31.713)%85;c.yaw=.071*Math.sin(n*.412);c.rate=.12*Math.sin(n*.21);
      c.latAcc=Math.cos(n*1.7)*16;c.lateral=Math.sin(n*.47)*2.6;c.acc=-7+18*Math.sin(n*.9);
      c.compound=compounds[(n+n%3)%5];c.damage.front=.2;c.damage.rear=.035;
      c.wheels.forEach((w,j)=>{
        w.temp=31+((j*13+n*7.3)%118);w.damage=j===0&&n%19===0?.65:.056;
        w.wear=n%17===1&&j===2?.9999999:.87*Math.cos(n*.4)**2;
        w.flat=j===1&&n%23===0;w.spin=47.1*n;
      });
      const input={gas:n%3===2?0:(n*.392)%1,brake:n%3===2?.89:0,steer:Math.cos(n*.71),boost:n%2===0};
      const uno=solver=>{
        globalThis.apexContact=solver;
        r.me=structuredClone(c);r.cars=[r.me];r.time=1;
        r.advanceField(input,apex.step);
        return extract(r.me);
      };
      const a=uno(undefined),b=uno(use);
      for(let i=0;i<a.length;i++){
        const e=Math.abs(a[i]-b[i]);
        if(!Number.isFinite(e)||e>2e-8)throw Error([vehicle,track,weather,n,i,a[i],b[i]].join(' '));
        peak=Math.max(peak,e);examined++;
      }
    }
  }
  for(const weather of ['clear','rain']){
    const run=native=>{
      globalThis.apexContact=native?use:undefined;
      apex.init({options:{vehicle:'ferrari',opponents:11,manual:false,weather,compound:weather==='rain'?'wet':'medium'}});
      r.state='running';r.time=0;r.count=0;
      const elapsed=Date.now();
      for(let i=0;i<380;i++)r.step({gas:1,brake:0,steer:0});
      return {ms:Date.now()-elapsed,end:r.cars.flatMap(extract)};
    };
    const first=run(false),second=run(true);
    const error=Math.max(...first.end.map((x,j)=>Math.abs(x-second.end[j])));
    check(error<2e-6,weather+' 12-car state drift '+error);
    rows.push({weather,before:first.ms,native:second.ms,error});
  }
  globalThis.apexContact=use;
  return JSON.stringify({examined,peak,rows});
})()
