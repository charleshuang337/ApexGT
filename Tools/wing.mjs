// Desktop visual actuators. Zones are in the existing game's arc-length coordinates,
// selected from the low-curvature straights. These are not FIA control maps.
import {circuit,mod} from '../Simulation/track.js';
const zones={
  spa:[[0,164],[629,824],[1188,1358],[1514,2180],[2574,2779],[3382,3560],[4031,4238],[5510,5632],[6129,6272],[6801,7004]],
  sarthe:[[0,116],[2095,2397],[2553,3756],[4188,5750],[6480,7392],[7829,8310],[8464,8886],[9001,9443],[10115,10536],[10683,11044],[12762,12979],[13505,13626]],
  daytona:[[205,634],[1573,2485],[3412,3835]]
};
// Five sections for the Spa simulation preset. At the finish line the
// first one wraps. Positions are relative to the game's own turn markers.
const spaRace=[[6862,7004],[0,164],[375,824],[1203,2180],[5172,5732],[6130,6480]];
export function actuate(c,model,dt,input){
  if(model.category!=='f1')return;
  const s=mod(c.s),old=c.flap||0;
  const allowed=c.v>41&&!c.off&&!c.retired&&!c.pit.stage&&c.water<.25&&c.rain<.42&&
    c.damage.front<.34&&(c.damage.nose||0)<.4&&c.damage.rear<.34&&Math.abs(c.latAcc)<(old>.1?14:11)+(c.rig?2:0)&&
    Math.abs(c.angle)<.027&&(input?.brake??c.brake)<.033&&(input?.gas??c.gas)>(old>.1?.25:.53);
  let deploy=false;
  const table=c.rig&&circuit.id==='spa'?spaRace:zones[circuit.id];
  if(allowed)for(const zone of table)if(s>=zone[0]&&s<=zone[1]){deploy=true;break}
  const phase=c.flap=Math.min(1,Math.max(0,old+(deploy?dt/.219:-dt/.124)));
  c.aero=phase*phase*(3-2*phase);
}
