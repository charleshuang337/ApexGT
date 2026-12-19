import {execFileSync} from 'node:child_process';
import {mkdirSync} from 'node:fs';
mkdirSync('Checks',{recursive:true});
const suites=['qualifying-transition','reverse-puncture','spin-input','qualifying-grid','lobby-suite','qualifying-suite','qualifying-radio','qualifying-oval','film-incident','spin-suite','guide-buffer','combined-radio','forecast-tyres','weekend250','radar-suite','low-grip-tc','rev-suite','formula-compare','formula-field','formula-suite','repair-radio','practice-suite','academy-suite','mechanical-suite','handling-suite','music-suite','race-weekend-suite','pit-entry-suite','force-suite','spray-suite','wheel-drive-suite','g920-suite','charge-suite','pilot-suite','trackside-lap','trackside-status','moments-suite','rival-buffer','replay-integrity','contact-suite','rolling-suite','strategy-suite','tutorial-suite','menu-suite','desktop-suite','active-aero','race-feature','native-compare','guide','storms','weather','wiper-phase','drive-cameras'];
execFileSync('Tools/probe.exe',['Content/Drive/simulation.js',...suites.map(k=>'Tools/'+k+'.js')],{stdio:'inherit'});
execFileSync(process.execPath,['Tools/dyno.mjs','260','--speed'],{stdio:'inherit'});
