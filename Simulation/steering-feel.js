// Calibrated as proportions of the current wheel's soft centring effect.
// No future path, racing line or auto-steer commands enter these cues.
import {clamp,ramp} from './track.js';
import {spec} from './vehicles.js';
function sample(t,index,c,model){
 const surface=t.surface;
 const load=Math.max(0,t.load||0),use=clamp(t.usage||0);
 const mu=clamp((t.mu||0)/(1.96*model.grip),0,1.08);
 const slide=clamp(Math.max(t.slip||0,t.locked?1:0,t.flat?.94:0));
 // Trail starts to decay near saturation, before the tyre has a full slide.
 const trail=(1-.29*ramp(.76,1,use))*(1-.79*ramp(.018,.71,slide));
 const stiffness=(.21+.79*mu)*(.7+.3*use)*trail;
 const bumpy=surface==='curb'?.0135:surface==='gravel'?.0105:surface==='grass'?.0054:0;
 const d=c.distance||0;
 const phase=(surface==='curb'?5.4:8.16)*d;
 const texture=bumpy*(Math.sin(phase)+.37*Math.sin(1.53*phase))+(t.flat?.011*Math.sin(t.spin||0):0);
 return {load,stiffness,slide,texture:index?-texture:texture,mu};
}
export function steeringFeel(race,controls,enabled){
 const c=race.me;
 if(!enabled||!controls.wheel.feedback||!race.options.tuning?.rumble||race.state!=='running'||race.demo||
    c.pit.stage||c.retired||c.finish||race.history.active||c.v<.9)return null;
 const m=spec(c),a=sample(c.wheels[0],0,c,m),b=sample(c.wheels[1],1,c,m);
 const normal=a.load+b.load;
 if(!(normal>.2))return null;
 const front=(a.stiffness*a.load+b.stiffness*b.load)/normal;
 const load=Math.sqrt(clamp(normal/13,0,1.46));
 const speed=ramp(.9,16,c.v),gain=controls.wheel.feedback*.01;
 const rear=clamp(Math.max(c.wheels[2].slip||0,c.wheels[3].slip||0));
 const bias=clamp(a.mu-b.mu,-1,1)*.014+(a.texture+b.texture)*.74;
 const coefficient=clamp(gain*speed*(.08+front*(.36+.59*load))*(1-.11*rear));
 // Small bias into the lower-grip surface. Stronger unloading for a sliding
 // front axle than for exit wheelspin; no correction towards a racing line.
 const centre=clamp(bias*speed,-.035,.035);
 return Number.isFinite(coefficient+centre)?{coefficient,centre}:null;
}
