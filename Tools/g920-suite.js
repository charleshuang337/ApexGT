(()=>{
  const run=(clutch)=>{
    apex.init({mode:'time'});
    const step=(input,actions=[])=>JSON.parse(apexFrame(JSON.stringify({dt:.1,actions,...input})));
    step({gas:1,clutch},['prepare','modes','start']);
    for(let i=0;i<47;i++)step({gas:1,clutch});
    const v=apex.race.me.v;
    if(clutch===0){
      step({steer:-.45});
      if(apex.race.me.angle>=0)throw Error('left');
      step({steer:1});step({steer:1});
      if(apex.race.me.angle<=0)throw Error('right');
      step({brake:1,gas:1});
      if(apex.race.me.v>=v||apex.race.me.gas)throw Error('brake priority');
    }
    return v;
  };
  const open=run(1),partial=run(.5),engaged=run(0);
  if(!(open<1&&partial>open&&engaged>partial))throw Error('clutch '+[open,partial,engaged]);
  apex.init({mode:'time',options:{manual:true,tuning:{sim:true,shift:true}}});
  const step=(actions=[],clutch=1)=>JSON.parse(apexFrame(JSON.stringify({dt:.1,actions,gas:1,clutch})));
  step(['prepare','modes','start']);
  for(let i=0;i<44;i++)step();
  if(apex.race.me.v>1)throw Error('sim clutch');
  if(step(['E']).rig.ratio!==2)throw Error('upshift');
  for(let i=0;i<4;i++)step();
  if(step(['Z']).rig.ratio!==1)throw Error('downshift');
  for(let i=0;i<12;i++)step([],0);
  if(apex.race.me.v<4)throw Error('sim launch');
  return 'G920 steering, brake and clutch OK '+JSON.stringify({open,partial,engaged});
})()
