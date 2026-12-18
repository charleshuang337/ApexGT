// Exercise the linked PC solver instead of substituting a canned pit schedule.
(()=>{
  const r=apex.race;
  let out=[];
  for(const pattern of ['shower','front','clearing']){
    const clearing=pattern==='clearing';
    apex.init({options:{track:'spa',weather:'dynamic',pattern,laps:pattern==='front'?5:3,opponents:2,level:'ace',wear:false,compound:clearing?'wet':'medium'}});
    r.state='running';r.me.finish=1;r.me.s=r.length;
    const field=r.cars.slice(1);
    let history=field.map(()=>[]);
    while(r.time<900&&field.some(c=>!c.finish&&!c.retired)){
      r.time+=apex.step;r.advanceField(null,apex.step);
      field.forEach((c,i)=>{
        let a=history[i];
        if(a.at(-1)?.tyre!==c.compound)a.push({t:+r.time.toFixed(2),tyre:c.compound,s:Math.round(c.s),rain:+c.rain.toFixed(3),water:+c.water.toFixed(3)});
      });
    }
    const log=history.map(a=>a.map(i=>i.tyre).join('/'));
    if(field.some(c=>!c.finish||c.retired))throw Error(pattern+' retirement '+JSON.stringify(history));
    if(pattern==='shower'&&!log.every(s=>/^(medium|hard|soft)\/.*wet.*\/medium$/.test(s)))throw Error(pattern+' '+log);
    if(pattern==='front'&&!log.every(s=>s.includes('inter/wet')))throw Error(pattern+' '+log);
    if(clearing&&!log.every(s=>s.startsWith('wet/')&&s.endsWith('medium')))throw Error(pattern+' '+log);
    out.push({pattern,history});
  }
  return JSON.stringify(out);
})()
