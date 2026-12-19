// Record 20 snapshots/s. Standings, compound, pit progress and the field all branch together.
const stateKeys=['time','rank','max','impact','lastHit','brakingFor','recoveries','notice',
  'lapStart','recentLap','lastSplit','flash','sectors','laps','cars','climate'];
// Copy the known scalar records in bulk. Preserve independent buffers for the
// four wheels, pit, brakes, climate, radio and passage history after rewinding.
function snapshotCar(c){
 const d={...c,wheels:c.wheels.map(w=>({...w})),damage:{...c.damage},pit:{...c.pit}};
 if(c.shatter)d.shatter={...c.shatter};
 if(c.mechanical)d.mechanical={...c.mechanical};
 if(c.goal)d.goal={...c.goal};
 if(c.box)d.box={...c.box};
 if(c.rig)d.rig={...c.rig,disc:c.rig.disc.slice()};
 if(c.passage)d.passage={...c.passage,marks:c.passage.marks.slice()};
 if(c.director)d.director={...c.director};
 if(c.q)d.q={...c.q};
 if(c.blue)d.blue={...c.blue};
 if(c.retired)d.retired={...c.retired};
 return d;
}
export class Flashback{
  constructor(){this.frames=[];this.active=false;this.uses=0;this.tick=0}
  step(race,held){
    if(held){
      if(!this.active){this.active=true;this.uses++;this.from=race.time;this.tick=0}
      if(this.tick++%2===0&&this.frames.length){
        Object.assign(race,this.frames.pop());race.me=race.cars[0];
      }
      return true;
    }
    if(this.active){this.active=false;this.tick=0}
    if(this.tick++%6===0){
      const snapshot={};
      for(const key of stateKeys)snapshot[key]=race[key];
      snapshot.sectors=race.sectors.slice();
      snapshot.laps=race.laps.map(l=>({...l,sectors:l.sectors.slice()}));
      snapshot.cars=race.cars.map(snapshotCar);
      if(race.qual)snapshot.qual={...race.qual};
      snapshot.climate={...race.climate,grid:race.climate.grid?.slice()??null};
      this.frames.push(snapshot);
      if(this.frames.length>240)this.frames.shift();
    }
    return false;
  }
}
