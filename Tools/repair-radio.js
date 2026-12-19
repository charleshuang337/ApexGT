// Apply the same collision and pit request, delivering every radio update.
// A shot-only setup can skip hundreds of intermediate frames.
(()=>{
 const r=apex.race,step=(actions=[],dt=1/30,input={})=>JSON.parse(apexFrame(JSON.stringify({actions,dt,gas:.68,...input})));
 const check=(q,k)=>{if(!q)throw Error(k)};
 const outcomes=[];
 for(const dt of [1/120,1/60,1/24,.15]){
    apex.init({introVersion:1,quality:2,options:{opponents:1,laps:4,track:'spa',manual:false,wear:false,tuning:{sim:true}}});
    r.time=88;r.state='running';r.count=0;
    const c=r.me,o=r.cars[1];
    Object.assign(c,{s:6520,v:27,x:1.5,aim:1.5,gear:3});
    c.rig.ratio=3;Object.assign(o,{s:c.s-5,v:51,x:1.5,aim:1.5});
    c.damage.front=.22;c.damage.nose=.09;
    const heard=[];
    let entered=false,done=false,wrong=0;
    for(let j=0;j<100/dt;j++){
        const f=step(!j?[]:j===3?['T','6']:[],dt);
        if(f.voice.length){
          heard.push([c.pit.stage||'track',f.voice.join('/')]);
          if(c.pit.stage&&f.voice.some(x=>['critical','wingBox','coolant','limp','lostWing','pitAfter'].includes(x)))wrong++;
        }
        if(c.pit.stage==='entry')entered=true;
        if(c.pit.count){done=true;break}
    }
    check(entered&&done&&c.pit.replacingWing&&c.pit.cooling,'did not complete service '+JSON.stringify([c.pit,c.damage,heard]));
    check(wrong===0,'incorrect radio during service '+JSON.stringify(heard));
    check(heard.some(([s,x])=>x.includes('cooled')),'missing cooling message');
    check(c.damage.nose===.09&&c.damage.front===0&&c.mechanical.leak===0&&Math.abs(c.pit.duration-14.6)<1e-6,'unexpected repair');
    outcomes.push({dt,heard,wrong,box:c.pit.duration});
 }
 return JSON.stringify(outcomes);
})()
