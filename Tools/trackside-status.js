// Retired cars leave the rendering range long before disappearing from the
// timing order. The physical display still needs their retired status.
(()=>{
 const r=apex.race;
 apex.init({mode:'race',options:{track:'spa',opponents:3}});
 const next=()=>JSON.parse(apexFrame(JSON.stringify({dt:0,packed:true}))).cars;
 if(next().some(c=>c.retired))throw Error('grid contains a retired car');
 const a=r.cars[1];
 a.s=2500;a.retired={elapsed:5,time:0,reason:'impact'};
 const hidden=next()[1];
 if(hidden.visible||!hidden.retired)throw Error('invisible retirement missing from timing feed');
 a.retired=null;
 if(next()[1].retired)throw Error('retirement left on a restored car');
 return 'Trackside status follows retirement and recovery';
})()
