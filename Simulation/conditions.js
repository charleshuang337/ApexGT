import {clamp,lerp,mod,ramp,halfRoad,LEN,route,rng} from './track.js';

// The weather timeline is in simulation seconds, independent of the player position.
// One compressed storm fits the expected race duration. Water is normalized 0..1.
export const patterns={shower:'阵雨',front:'晴转雨',clearing:'先雨后晴',random:'随机'};
export const patternTypes=Object.keys(patterns);
export const lights=['auto','day','sunset','night'];
export const randomClimate=o=>o.weather==='dynamic'&&o.pattern==='random';
// One immutable draw per event. Skies, water, the radar, AI and wipers all
// sample the same curve in simulation time. The seed is never a save option.
export function rollClimate(seed=Math.floor(Math.random()*4294967296)){
  seed=seed>>>0;
  const draw=rng(seed);
  const kind=['shower','front','clearing'][Math.floor(seed/4294967296*3)];
  const lead=draw()*(kind==='front'?.21:.29);
  const width=.68+draw()*(kind==='clearing'?.51:.39);
  const fine=kind==='clearing'&&draw()<.46;
  const strength=fine?.29+.145*draw():kind==='clearing'?.858+.142*draw():.45+.55*draw();
  return Object.freeze({kind,seed,lead,width,strength,fine});
}
export const stormTime=(p,t)=>typeof p==='object'?(t-p.lead)/p.width:t;
export const initialTyre=(o,sequence)=>{
  if(randomClimate(o))return sequence?.kind==='clearing'?(sequence.fine?'inter':'wet'):'medium';
  return startsWet(o)?recommendedWet(o):'medium';
};
export const gridSky=(o,p)=>randomClimate(o)?skyLabel({rain:rainfall(p,0),cloud:p.kind==='clearing'?1:0}):skyLabel({rain:fixedRain(o),cloud:o.weather==='overcast'?1:0});
export const columns=15;
export const wetStart=.79,drizzleStart=.36,drizzleRate=.28,drizzlePlan=.954;
export const recommendedWet=o=>o.weather==='drizzle'?'inter':'wet';
export const fixedRain=o=>o.weather==='drizzle'?drizzleRate:startsWet(o)?.88:0;
export function rainfall(pattern,t){
  if(typeof pattern==='object')return pattern.strength*rainfall(pattern.kind,stormTime(pattern,t));
  if(pattern==='clearing')return .88*(1-ramp(.13,.37,t));
  if(pattern==='front')return .35*ramp(.1,.25,t)+.61*ramp(.47,.68,t);
  return (.31*ramp(.065,.15,t)+.69*ramp(.31,.39,t))*(1-ramp(.46,.56,t));
}
export function startsWet(o){
  return o.weather==='drizzle'||o.weather==='rain'||o.weather==='dynamic'&&o.pattern==='clearing';
}
export function createClimate(options,duration,draw){
  const dynamic=options.weather==='dynamic',sequence=randomClimate(options)?draw??rollClimate():null;
  const startTyre=initialTyre(options,sequence),wet=startTyre!=='medium';
  const rows=dynamic?Math.ceil(LEN/14):0;
  const initial=startTyre==='inter'?drizzleStart:wet?wetStart:0;
  return {dynamic,pattern:sequence?.kind??options.pattern,sequence,startTyre,duration:Math.max(45,duration),
    rain:sequence?rainfall(sequence,0):fixedRain(options),cloud:options.weather==='drizzle'?.84:options.weather==='overcast'||wet?1:0,
    line:initial,edge:initial,mean:initial,tick:0,rows,
    grid:dynamic?new Float32Array(rows*columns).fill(initial):null};
}
export function waterAt(climate,s,x){
  if(!climate.grid)return climate.mean;
  const {rows,grid}=climate;
  const pos=mod(s)*rows/LEN,row=Math.floor(pos),a=row*columns,b=(row+1)%rows*columns;
  const u=clamp((x/halfRoad+1)*.5)*(columns-1);
  const j=Math.min(columns-2,Math.floor(u));
  return lerp(lerp(grid[a+j],grid[a+j+1],u-j),lerp(grid[b+j],grid[b+j+1],u-j),pos-row);
}
// Precompute slope drainage and the distance from the ideal line for each road cell.
const layers=new WeakMap();
function drainage(rows,offset){
  if(layers.has(route))return layers.get(route);
  const flow=new Float32Array(rows*columns),groove=new Float32Array(flow.length);
  for(let i=0;i<rows;i++){
    const at=Math.floor(i*LEN/rows),p=route[at];
    for(let j=0;j<columns;j++){
      const k=i*columns+j,x=(j/(columns-1)*2-1)*halfRoad;
      groove[k]=1-ramp(.75,2.85,Math.abs(x-offset[at]));
      flow[k]=.84+.13*Math.sin(at*.037+x*.93)+.08*Math.cos(at*.063-x)+
        Math.min(.34,Math.abs(p.grade)*2.8+Math.abs(p.bank)*.6);
    }
  }
  const lane=new Uint8Array(rows);
  let meanFlow=0,meanGroove=0;
  for(let i=0;i<rows;i++){
    const centre=offset[Math.floor(i*LEN/rows)];
    lane[i]=Math.round((centre/halfRoad+1)*.5*(columns-1));
    meanFlow+=flow[i*columns+lane[i]];meanGroove+=groove[i*columns+lane[i]];
  }
  const result={flow,groove,lane,meanFlow:meanFlow/rows,meanGroove:meanGroove/rows};
  layers.set(route,result);return result;
}
export const climateRate=duration=>clamp(380/duration,.48,6);
export function advanceClimate(climate,time,cars,offset){
  if(!climate.dynamic)return;
  const {duration,pattern,rows,grid}=climate;
  const schedule=climate.sequence??pattern;
  const elapsed=stormTime(schedule,time/duration);
  climate.rain=rainfall(schedule,time/duration);
  climate.cloud=pattern==='clearing'?1-ramp(.38,.61,elapsed):
    ramp(0,.075,elapsed)*(pattern==='front'?1:1-ramp(.58,.8,elapsed));
  const next=Math.floor(time*4);
  if(next<=climate.tick)return;
  const {flow,groove,lane,meanFlow,meanGroove}=drainage(rows,offset);
  climate.lineFlow=meanFlow;climate.lineGroove=meanGroove;
  const dt=.25*climateRate(duration);
  // 4 Hz integration. A tyre displaces water in its wake, including off line.
  while(climate.tick<next){
    const r=rainfall(schedule,++climate.tick/(duration*4));
    if(globalThis.apexWaterStep)globalThis.apexWaterStep(grid.buffer,flow.buffer,groove.buffer,dt,r);else for(let k=0;k<grid.length;k++){
      const w=grid[k],g=groove[k];
      const runoff=w*(.011*flow[k]+.007*g);
      const evaporation=(1-r)*(.0024+.0105*g*(1-r));
      grid[k]=clamp(w+dt*(r*.046*(1-.36*w)-runoff-evaporation));
    }
    let displaced=0;
    for(const c of cars){
      if(c.v<4||c.retired||c.finish||c.pit.stage||c.off)continue;
      const passes=Math.ceil(c.v*.25*rows/LEN);
      const remove=(c.compound==='wet'?.044:c.compound==='inter'?.034:.021)*clamp(c.v/36);
      for(let i=0;i<passes;i++){
        const base=Math.floor(mod(c.s-i*LEN/rows)*rows/LEN)*columns;
        for(const side of [-1,1]){
          const j=Math.round(clamp(.5+(c.x+side*.85)/(2*halfRoad))*(columns-1));
          if(j===lane[base/columns])displaced+=remove;
          grid[base+j]*=1-remove;
        }
      }
    }
    const previous=climate.sweepRate||0;
    climate.sweepRate=previous+(4*displaced/rows-previous)*.025;
  }
  let sum=0,line=0,edge=0;
  for(let i=0;i<grid.length;i++)sum+=grid[i];
  for(let i=0;i<rows;i++){
    line+=grid[i*columns+lane[i]];
    edge+=grid[i*columns]+grid[i*columns+columns-1];
  }
  climate.mean=sum/grid.length;climate.line=line/rows;climate.edge=edge/(rows*2);
}
export function skyLabel(c){
  if(c.rain>.68)return '大雨';
  if(c.rain>.33)return '中雨';
  if(c.rain>.015)return '小雨';
  return c.cloud>.45?'阴天':'晴天';
}
export function applyClimate(car,climate){
  car.rain=climate.rain;
  car.water=waterAt(climate,car.s,car.x);
  car.cloud=climate.cloud;
}
