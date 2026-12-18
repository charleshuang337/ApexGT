(()=>{
 const read=(actions=[])=>JSON.parse(apexFrame(JSON.stringify({actions})));
 const stats=[];
 for(const pattern of ['shower','front','clearing','rain']){
   apex.init({mode:'time',cam:1,options:{weather:pattern==='rain'?'rain':'dynamic',pattern,track:'sarthe',vehicle:'499p',laps:20}});
   const r=apex.race;
   r.state='running';r.count=0;
   const at=t=>{r.time=t;return read().climate.sweep};
   let prev=0,lo=Infinity,hi=-Infinity;
   for(let k=0;k<=200;k++){
     const t=(k/200)*r.climate.duration,a=at(t),b=at(t+1/60);
     const hz=(b-a)*60;
     if(!Number.isFinite(hz)||hz<.348||hz>1.123||a<prev)throw Error(pattern+' invalid speed '+hz+' t='+t);
     hi=Math.max(hi,hz);lo=Math.min(lo,hz);prev=a;
   }
   if(pattern!=='rain'&&!(hi>.97&&lo<.4))throw Error('does not react to rain');
   const t=r.climate.duration*.326,expected=at(t);
   at(t+5.5);
   if(at(t)!==expected)throw Error('phase did not rewind');
   const frozen=read(['P']).climate.sweep;
   const second=JSON.parse(apexFrame(JSON.stringify({dt:.16}))).climate.sweep;
   if(frozen!==second)throw Error('blade moved while paused');
   stats.push([pattern,lo.toFixed(3),hi.toFixed(3)]);
 }
 return JSON.stringify(stats)
})()
