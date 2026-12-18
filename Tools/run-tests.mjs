import {execFileSync} from 'node:child_process';
import {mkdirSync} from 'node:fs';
mkdirSync('Checks',{recursive:true});
const suites=['trackside-lap','trackside-status','moments-suite','rival-buffer','replay-integrity','contact-suite','rolling-suite','strategy-suite','tutorial-suite','menu-suite','desktop-suite','active-aero','race-feature','native-compare','guide','storms','weather','wiper-phase','drive-cameras'];
execFileSync('Tools/probe.exe',['Content/Drive/simulation.js',...suites.map(k=>'Tools/'+k+'.js')],{stdio:'inherit'});
execFileSync(process.execPath,['Tools/dyno.mjs','160','--speed'],{stdio:'inherit'});
