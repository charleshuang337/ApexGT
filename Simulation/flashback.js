// Record 20 snapshots/s. Standings, compound, pit progress and the field all branch together.
const stateKeys=['time','rank','max','impact','lastHit','brakingFor','recoveries','notice',
  'lapStart','recentLap','lastSplit','flash','sectors','laps','cars','climate'];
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
      this.frames.push(structuredClone(snapshot));
      if(this.frames.length>240)this.frames.shift();
    }
    return false;
  }
}
