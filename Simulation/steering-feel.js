// Calibrated as proportions of the current wheel's soft centring effect.
// No future path, racing line or auto-steer commands enter these cues.
import {clamp,ramp} from './track.js';
import {rackRange} from './control-profiles.js';
import {spec} from './vehicles.js';
import {deformation,loadResponse} from './formula.js';
function sample(t,index,c,model,formula){
 const surface=t.surface;
 const load=Math.max(0,t.load||0),use=clamp(t.usage||0);
 const mu=clamp((t.mu||0)/(1.96*model.grip),0,1.08);
 const slide=clamp(Math.max(t.slip||0,t.locked?1:0,t.flat?.94:0));
 // Trail starts to decay near saturation, before the tyre has a full slide.
 const arm=formula?1-.44*ramp(.46,1.04,deformation(t)):1-.38*ramp(.74,1,use);
 const trail=arm*(1-.79*ramp(.018,.71,slide));
 // Braking demand alone cannot generate the aligning moment of a bend.
 const lateral=formula?clamp(Math.abs(t.fy||0)/Math.max(.1,load*t.mu)):use;
 const stiffness=(.21+.79*mu)*(.7+.3*(.7*lateral+.3*use))*trail;
 // Remove normal-load sensitivity for the split-surface cue. Otherwise
 // every corner on uniform asphalt would offset the mechanical centre.
 const surfaceMu=formula?clamp(t.mu/(loadResponse(t)*1.96*model.grip),0,1.08):mu;
 const bumpy=surface==='curb'?.0135:surface==='gravel'?.0105:surface==='grass'?.0054:0;
 const d=c.distance||0;
 const phase=(surface==='curb'?5.4:8.16)*d;
 const damper=clamp((t.bumpV||0)/125,-1,1)*.005;
 const texture=damper+bumpy*(Math.sin(phase)+.37*Math.sin(1.53*phase))+(t.flat?.011*Math.sin(t.spin||0):0);
 return {load,stiffness,slide,locked:!!t.locked,texture:index?-texture:texture,mu:surfaceMu};
}
export function steeringFeel(race,controls,enabled){
 const c=race.me;
 if(!enabled||!controls.wheel.feedback||!race.options.tuning?.rumble||race.state!=='running'||race.demo||
    c.pit.stage||c.retired||c.finish||race.history.active||c.v<.9)return null;
 const m=spec(c),formula=!!c.rig&&m.category==='f1';
 const a=sample(c.wheels[0],0,c,m,formula),b=sample(c.wheels[1],1,c,m,formula);
 const normal=a.load+b.load;
 if(!(normal>.2))return null;
 const front=(a.stiffness*a.load+b.stiffness*b.load)/normal;
 const load=Math.sqrt(clamp(normal/13,0,1.46));
 const speed=ramp(.9,16,c.v),gain=controls.wheel.feedback*.01;
 const rear=clamp(Math.max(c.wheels[2].slip||0,c.wheels[3].slip||0));
 // Asymmetric braking follows the working front contact. Symmetric
 // lock-up removes the aligning torque without pulling to either side.
 const lockBias=(Number(a.locked)-Number(b.locked))*.008;
 const bias=clamp(a.mu-b.mu,-1,1)*.014+(a.texture+b.texture)*.74+lockBias;
 const support=formula?.051+front*(.235+.79*Math.pow(clamp(normal/13,0,1.24),.78)):.08+front*(.36+.59*load);
 const coefficient=clamp(gain*speed*support*(1-.11*rear));
 // Small bias into the lower-grip surface. Stronger unloading for a sliding
 // front axle than for exit wheelspin; no correction towards a racing line.
 const centre=clamp(bias*speed,-.035,.035);
 // DirectInput spring deflection is measured across the hardware range,
 // not the vehicle's effective steering range. Recover some low-angle
 // resolution for short racks while keeping the hardware saturation cap.
 const w=controls.wheel;
 const axisScale=clamp(.5*Math.sqrt(w.source/rackRange(w,m)),.5,.90);
 return Number.isFinite(coefficient+centre+axisScale)?{coefficient,centre,axisScale}:null;
}
