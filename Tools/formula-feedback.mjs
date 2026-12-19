// Load, combined deformation and split-surface checks for the G920 spring
// signal. Runs entirely in software. No device or actuators are opened.
import {writeFileSync,mkdirSync} from 'node:fs';
import assert from 'node:assert/strict';
import {steeringFeel}from '../Simulation/steering-feel.js';
import {advanceVehicle}from '../Simulation/physics.js';
import {advanceCasing}from '../Simulation/ground.js';
import {prepare}from './corner-driver.mjs';
import {frame}from '../Simulation/track.js';
const deg=Math.PI/180;
function simulate(speed,angle,opts={}){
 const {c,r,controls}=prepare({v:speed,compound:'soft',...opts});r.options.tuning=c.rig;
 const pos=4666,dt=1/120;
 c.aero=opts.open||0;c.damage.front=opts.wing||0;c.turbulence=opts.dirty||0;
 let prev,step=0;
 for(let j=0;j<240;j++){
    c.v=speed/3.6;c.s=pos;c.x=c.yaw=0;advanceCasing(c,dt);
    advanceVehicle(c,{gas:.59,brake:0,steer:0,boost:false},dt,deg*angle*Math.min(j/60,1),r.climate,frame(pos));
    const f=steeringFeel(r,controls,true);
    if(prev!=null)step=Math.max(step,Math.abs(prev-f.coefficient));prev=f.coefficient;
 }
 const front=c.wheels.slice(0,2);
 const max=k=>Math.max(...front.map(t=>Math.abs(t[k])));
 const avg=k=>.5*(front[0][k]+front[1][k]);
 const {coefficient,centre}=steeringFeel(r,controls,true);
 return {speed,angle,g:Math.abs(c.latAcc)/9.81,usage:max('usage'),mu:avg('mu'),load:avg('load')*2,slip:max('slip'),alpha:max('relax')/deg,coefficient,centre,step};
}
const cases={straight:simulate(240,0),slow:simulate(90,2),normal:simulate(240,2),hard:simulate(240,3.5),
  scrub:simulate(240,6),other:simulate(240,-2),dirty:simulate(240,2,{dirty:.84}),lost:simulate(240,2,{wing:1}),
  straightMode:simulate(240,2,{open:1}),rain:simulate(240,2,{weather:'rain',compound:'wet'})};
const {normal,hard,scrub,other,slow,dirty,lost,straightMode,rain}=cases;
const coef=k=>cases[k].coefficient;
const summary=Object.entries(cases).map(([name,x])=>({name,signal:x.coefficient,offset:x.centre,g:x.g,load:x.load,step:x.step}));
console.table(summary.map(({name,signal,offset,g,load,step})=>[name,...[signal,offset,g,load,step].map(k=>+k.toFixed(4))]));
assert(normal.coefficient>slow.coefficient*1.22);
assert(coef('hard')<.75*coef('normal')&&coef('scrub')<coef('hard')*.85);
assert(lost.coefficient<normal.coefficient*.80,'a broken wing needs a clearer loss in front contact force');
assert(dirty.coefficient<normal.coefficient*.91&&dirty.coefficient>lost.coefficient,'wake must unload less than a broken wing');
assert(rain.coefficient<.87*normal.coefficient&&straightMode.coefficient<.95*normal.coefficient);
assert(Math.abs(normal.coefficient-other.coefficient)<.002&&Math.abs(normal.centre+other.centre)<.0001,'left/right symmetry');
assert(Math.abs(normal.centre)<.0004,'pure load transfer must not suggest a different road surface');
assert(summary.every(k=>k.signal>.05&&k.signal<.85&&k.step<.06&&Math.abs(k.offset)<=.035));
const {r,c,controls}=prepare({v:180});
r.options.tuning=c.rig;
const peek=()=>steeringFeel(r,controls,true);
for(const t of c.wheels)Object.assign(t,{mu:1.8,load:5,fx:0,fy:7,kappa:0,usage:.778,relax:.056,slip:0});
const turning=peek();
for(const t of c.wheels)Object.assign(t,{fx:-7,fy:0,kappa:-.056,relax:0});
const braking=peek();
assert(braking.coefficient<turning.coefficient-.018,'lateral and braking loads should have different aligning signals');
c.wheels[0].mu=.65;
const left=peek().centre;
c.wheels[0].mu=1.8;c.wheels[1].mu=.65;
assert(Math.abs(left)>.003&&Math.abs(left+peek().centre)<1e-5);
const same=peek();c.s=1365;c.aim=-5;c.x=5;
assert.deepEqual(peek(),same,'no position or line correction in steering feedback');
r.history.active=true;assert.equal(peek(),null);
r.history.active=false;r.state='paused';assert.equal(peek(),null);
r.state='running';controls.wheel.feedback=0;assert.equal(peek(),null);
mkdirSync('Checks',{recursive:true});
writeFileSync('Checks/feedback-230.json',JSON.stringify({cases,turning,braking},null,2)+'\n');
console.log('PASS F1 feedback signal. No physical wheel used.');
