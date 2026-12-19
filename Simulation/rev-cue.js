// Two in-car shift-light stages. Gear spacing, the automatic transmission's
// existing shift threshold and the current acceleration determine lead time.
// A cue never changes the driver's gas, gear selection or power curve.
import {clamp} from './track.js';
import {formulaRatio} from './formula.js';
function bands(c,m){
 const rpm=c.rpm||0,gear=Number(c.gear)||0,box=c.rig||c.box;
 const full=m.redline;
 const vTop=i=>c.rig&&m.category==='f1'?formulaRatio(m,i):m.gears[i-1];
 const canShift=gear>0&&gear<m.gears.length;
 const current=gear>0?vTop(gear):m.gears[0];
 const step=canShift?current/vTop(gear+1):1;
 const aim=c.rig?(m.category==='f1'?.965:.985):.995;
 const gap=clamp((1-step)*.05,.006,.025);
 const target=Math.round(full*(aim-gap));
 // Begin the signal early enough for the anticipated rise in revs during a
 // human input, especially in first and second. Roll-off has no extra lead.
 const rising=clamp(Math.max(0,c.acc)*3.6*.13/Math.max(1,current),0,.078);
 const at=Math.round(Math.min(target-full*rising,full*.958));
 const shifting=box&&(box.cut>.001||box.blip>.06);
 const valid=gear>0&&!shifting&&!c.pit.stage&&!c.retired&&!c.finish&&c.v>1;
 const limit=valid&&rpm>=full*.992;
 const band=limit?2:valid&&canShift&&rpm>=at&&c.gas>.12?1:0;
 return {gear,at,target,redline:full,band};
}
export function sampleRevs(c,model,time){
 const {band,gear}=bands(c,model);
 if(band!==c.revStage||gear!==c.revGear){
    c.revEpoch=time;c.revStage=band;c.revGear=gear;
 }
}
export function revView(c,m,time,running,rewinding){
 const info=bands(c,m);
 const hz=info.band===2?5:info.band===1?2:0;
 const t=Math.max(0,time-(c.revEpoch??0));
 // First gear may pass through amber in under 200 ms. Use a short
 // initial pulse so that it visibly extinguishes before blue starts.
 const bright=hz>0&&(t*hz)%1<(info.band===1?.24:.54);
 const limiter=running&&!rewinding&&info.band===2&&c.gas>.22&&!c.brake;
 return {...info,hz,bright,limiter};
}
