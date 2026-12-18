(()=>{
 const r=apex.race;
 apex.init({options:{weather:'dynamic',pattern:'shower',manual:false,vehicle:'ferrari',opponents:3,laps:4,compound:'medium',tuning:{sim:true}}});
 r.state='running';r.count=0;r.time=r.climate.duration*.35;
 const input=JSON.stringify({dt:1/60,gas:1,brake:0,steer:0,packed:true});
 for(let j=0;j<16;j++)apexFrame(input);
 const record=r.history.frames.at(-1),old=JSON.stringify(record);
 r.me.pit.next='wet';r.me.damage.front=.91;r.me.wheels[2].flat=true;r.me.rig.disc[0]=990;
 r.me.passage.marks.fill(1e6);r.climate.grid.fill(1);
 r.cars[1].blue={id:4,number:55,speed:230,gap:22};
 for(let j=0;j<5;j++)apexFrame(input);
 if(JSON.stringify(record)!==old)throw Error('Live edits changed a replay snapshot');
 const a=r.history.frames.slice();const prior=a[a.indexOf(record)-1];
 while(r.history.frames.at(-1)!==record)r.history.frames.pop();
 r.history.active=false;r.history.step(r,true);
 r.me.wheels[0].wear=1;r.climate.grid.fill(4);r.me.rig.disc[0]=860;
 if(r.me.wheels[2].flat||r.me.damage.front||r.me.pit.next==='wet'||r.me.passage.marks[1]===1e6||prior.climate.grid[1]===4||prior.cars[0].rig.disc[0]===860)
   throw Error('Shared state after rewind');
 return 'replay state isolation checked';
})()
