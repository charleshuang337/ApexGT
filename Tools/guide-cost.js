// Identical frames with no physics advance isolate guide extraction and wire cost.
(()=>{
 const r=apex.race;
 const times=[];
 for(const vehicle of ['499p','gt86','ferrari']){
  for(const mode of ['all','off','all']){
   apex.init({mode:'race',options:{track:'spa',vehicle,opponents:6,line:mode,weather:'dynamic',pattern:'shower',tuning:{sim:vehicle==='ferrari'}}});
   r.state='running';r.count=0;
   let bytes=0,started=0;
   for(let i=-60;i<380;i++){
    if(i===0)started=Date.now();
    r.me.s=5430+Math.floor(i/3)*3;r.me.v=53+i*.063;
    const a=apexFrame('{"packed":true,"guideBuffer":true}');
    if(i>=0)bytes+=a.length;
   }
   times.push([vehicle,mode,+(Math.round((Date.now()-started)/.38)*.001).toFixed(3),Math.round(bytes/380)]);
  }
 }
 return JSON.stringify({guideCost:times});
})()
