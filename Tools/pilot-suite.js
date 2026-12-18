(()=>{
 const assert=(x,m)=>{if(!x)throw Error(m)};
 const r=apex.race;
 const frame=(actions=[],dt=0,keys={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,...keys})));
 function sit(vehicle='ferrari',cam=1,sim=true){
   apex.init({introVersion:1,cam,mode:'time',options:{track:'spa',vehicle,opponents:0,manual:false,tuning:{sim,shift:sim}}});
   r.state='running';r.count=0;r.time=5;
   Object.assign(r.me,{v:16,s:1450,x:0,aim:0,gear:1,rpm:6500});
   return frame();
 }
 let f=sit();
 assert(f.hands&&f.hands.left&&f.hands.right,'cockpit has no hand rig');
 const dist=(a,b)=>Math.hypot(...a.map((v,i)=>v-b[i]));
 const neutral=f.hands.right;
 assert(neutral.base[1]<-.012&&neutral.tip[2]<.023&&dist(neutral.base,neutral.tip)>.068,
     'neutral thumb folds toward driver instead of curling around the grip');
 const anatomy=(p,s)=>{
    assert(Math.abs(dist(p.base,p.joint)-.0425)<.00005,'thumb length changes');
    assert(p.joint[2]<.077&&p.tip[1]<=.052001,'thumb backs out of glove or enters wheel');
    assert(Math.abs(dist(p.joint,p.tip)-.036)<.00005,'thumb tip stretches');
    assert(p.tip[0]*s>=.1&&p.tip[0]*s<.15&&p.pressure>=0&&p.pressure<=1,'finger off controls');
    if(p.pressure>.99)assert(Math.abs((p.tip[2]-.0115)-(.030-.0035*p.pressure))<.0001,'pad misses cap');
 };
 function finger(g,s,pull){
    const {mcp,pip,dip,pad}=g;
    assert(mcp&&pip&&dip&&pad,'no independent index finger joints');
    const length=dist(mcp,pip);
    assert(Math.abs(length-Math.hypot(.016,.022,.030))<.000005,'index proximal link length');
    assert(Math.abs(dist(pip,dip)-.039)<.000005&&Math.abs(dist(dip,pad)-.038)<.000005,'paddle deforms index bones');
    const proj=Math.atan2(pip[1]-mcp[1],(pip[0]-mcp[0])*s)*180/Math.PI;
    assert(proj>30&&proj<64,'index finger reached flat across rim');
    assert(dip[1]-pad[1]>.009&&pip[1]>mcp[1]+.015,'fingertip extends level instead of curling back down');
    const third=dip.map((v,i)=>v-pip[i]),end=pad.map((v,i)=>v-dip[i]);
    const arc=Math.acos(third.reduce((a,x,i)=>a+x*end[i],0)/(.038*.039));
    assert(arc>.51&&arc<1.62,'distal index joint stays flat or kinks');
    const angle=.157*pull;
    const normal=[-s*Math.sin(angle),0,Math.cos(angle)];
    const back=[s*(.083+.058*Math.cos(angle)+.003*Math.sin(angle)),.0395,-.032+.058*Math.sin(angle)-.003*Math.cos(angle)];
    const touch=pad.map((v,i)=>v+.0108*normal[i]);
    assert(dist(touch,back)<.0006,'index pad misses back of moving paddle');
 }
 finger(f.hands.right,1,0);finger(f.hands.left,-1,0);
 const verdict=[];
 for(const [key,hand,row] of [['T','left',0],['B','left',1],['H','left',2],['V','right',1],['I','right',2],['3','left',0]]){
    sit();
    let travelled=false,closed=false;
    for(let i=0;i<35;i++){
      const x=frame(i?[]:[key],1/60).hands;
      anatomy(x.left,-1);anatomy(x.right,1);
      const t=x[hand];
      if(t.reach>.45&&t.pressure<.05)travelled=true;
      if(t.pressure>.99){
        assert(travelled&&t.row===row&&Math.abs(t.tip[1]-(.052-row*.032))<.0001,'button selection '+key);
        closed=true;
      }
      if(i===34)assert(t.pressure===0&&t.reach===0,'failed to return '+key);
    }
    assert(closed,'no grip motion '+key);verdict.push(key);
 }
 sit();
 for(let i=0;i<60;i++)f=frame([],1/60,{gas:1,boost:true});
 assert(f.hands.right.row===0&&f.hands.right.pressure>.99,'F1 ERS release held');
 const pose=JSON.stringify(f.hands);
 f=frame(['P'],.1);assert(JSON.stringify(f.hands)===pose&&JSON.stringify(frame([],.1).hands)===pose,'pause changed grip');
 frame(['P'],.1);
 for(let i=0;i<28;i++)f=frame([],1/60);
 assert(f.hands.right.reach===0,'ERS stuck');
 sit('gt86');
 for(let i=0;i<40;i++)f=frame([],1/60,{boost:true});
 assert(f.hands.right.pressure===0,'non ERS driver pressed deploy');
 for(const hz of [30,60,90,144]){
   sit();let up=0,down=0;
   for(let i=0;i<Math.ceil(hz*.45);i++){
     f=frame(i?[]:['E'],1/hz);up=Math.max(up,f.hands.up);finger(f.hands.right,1,f.hands.up);
     assert(!f.hands.down,'wrong upshift hand');
   }
   assert(+f.gear===2&&up>.94&&f.hands.up===0,'no right paddle '+hz);
   for(let i=0;i<Math.ceil(hz*.45);i++){
     f=frame(i?[]:['Z'],1/hz);down=Math.max(down,f.hands.down);finger(f.hands.left,-1,f.hands.down);
     assert(!f.hands.up,'wrong downshift hand');
   }
   assert(+f.gear===1&&down>.94&&f.hands.down===0,'no left paddle '+hz);
   for(let i=0;i<8;i++)assert(!frame(i?[]:['Z'],1/hz).hands.down,'invalid downshift');
 }
 for(const rate of [60,120,144]){
   sit();
   for(let j=0;j<rate;j++){
     const action=frame([j%2?'T':'H',j%2?'V':'I'],1/rate);
     anatomy(action.hands.left,-1);anatomy(action.hands.right,1);
     assert(action.hands.left.tip[2]<=.058&&action.hands.right.tip[2]<=.058,'repeated button input walks the thumb out of the grip');
   }
 }
 sit('ferrari',0);f=frame(['F8']);assert(f.cam===1&&f.handsView&&f.hands,'hand close-up');
 f=frame(['M']);assert(f.profile.cam===0,'close-up leaked to saved view');
 f=frame(['F8']);assert(!f.handsView&&f.cam===0,'hand close-up cannot return');
 sit();const positions=new Map();
 for(let i=0;i<24;i++){
   f=frame(i===3?['H']:[],.05);
   positions.set(f.t.toFixed(3),f.hands.left.reach);
 }
 let recalled=false;
 for(let k=0;k<24;k++){
   f=frame([],.016667,{rewind:true});
   const actual=f.hands.left.reach,expected=positions.get(f.t.toFixed(3));
   if(expected>.01){assert(Math.abs(actual-expected)<.002,'flashback lost finger pose');recalled=true}
 }
 assert(recalled,'no pressure restored');assert(!frame(['N']).hands.left.pressure,'restart inherited grip');
 return JSON.stringify({buttons:verdict,paddles:'30 60 90 144',flashback:recalled});
})()
