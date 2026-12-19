// The fallback and the accelerated solver receive identical 120 Hz inputs.
// Test wheel state at every step, including late heating, release and wheelspin.
(()=>{
 const native=globalThis.apexFormula,r=apex.race;
 if(typeof native!=='function')throw Error('Native F1 contact path missing');
 let compared=0,maxDelta=0,invocations=0;
 const inspect=(x,y,keys,why)=>{
   for(const k of keys){
     const a=x[k],b=y[k];
     if(a===b){if(typeof a==='number'&&!Number.isFinite(a))throw Error('not finite '+k);compared++;continue}
     if(typeof a!=='number'||typeof b!=='number'||!Number.isFinite(a+b)||Math.abs(a-b)>1e-8)throw Error(why+' '+k+' '+a+' vs '+b);
     compared++;maxDelta=Math.max(maxDelta,Math.abs(a-b));
   }
 };
 const state='s x gear v power rpm angle steer skid rate axial slide gripWait scrubTime lateral latAcc wheelSlip acc boost off blocked aero'.split(' ');
 const sensors='axleNm leftNm rightNm axleKW drawKW regenKW recoveredKJ tcHold tcMod absMod diff frontG rearG pitch roll coupling'.split(' ');
 const tyre='front side flat locked pressure targetPressure airTemp core temp coreFlux inflation rollingLoss stiffness travel bump bumpV load mu contactAngle rolling drive kappa relax fx fy usage rollSpeed slip spin scrub wear rotorWork coastWork surface water damage'.split(' ');
 const simulate=(track,compound,weather,V,x,assists,flat,accelerated)=>{
    globalThis.apexFormula=accelerated?function(buf){invocations++;native(buf)}:null;
    apex.init({mode:'time',introVersion:1,options:{track,vehicle:'ferrari',compound,manual:true,weather,wear:true,tuning:{sim:true,tc:assists,abs:assists,diffDrive:65,diffCoast:15,bias:56,frontP:6,rearP:-4,trim:2,spring:-1}}});
    const c=r.me;r.state='running';r.count=0;r.time=34;
    Object.assign(c,{s:track==='daytona'?497:track==='spa'?1573:2601,x,aim:x,v:V/3.6,power:.76});
    c.rig.ratio=V>240?7:V>100?3:1;
    c.rig.disc=[245,765,440,810];
    if(flat){c.wheels[flat-1].flat=true;c.wheels[flat-1].damage=.83}
    const result=[];
    for(let j=0;j<198;j++){
       r.step({gas:j<32?.59:j<77?1:j<136?0:.44,boost:j<77,brake:j>=84&&j<122?.98:0,steer:.04*Math.sin(j*.043)});
       const q={};
       for(const k of state)q[k]=c[k];
       q.rig={...c.rig,disc:c.rig.disc.slice()};q.wheels=c.wheels.map(t=>({...t}));
       result.push(q);
       if(c.retired||c.blocked)break;
    }
    return result;
 };
 try{
   const levels=[['soft','clear'],['medium','overcast'],['hard','dynamic'],['inter','drizzle'],['wet','rain'],['soft','rain']];
   // Include the two remaining puncture positions and a warm rolling
   // start. Large slides run the signed, shared contact model rather
   // than the accelerator. Record both comparisons and native calls.
   for(const track of ['spa','sarthe','daytona'])for(const [compound,weather] of levels)for(const [V,x,assist,flat]of [[325,0,true,0],[139,-.5,false,0],[82,6.82,true,0],[105,-7.7,false,0],[98,8.65,true,0],[132,-1.1,true,3],[185,.22,false,2],[0,0,false,0],[65,.09,true,0],[218,-.24,true,0],[124,.75,true,1],[176,-.75,false,4]]){
      const args=[track,compound,weather,V,x,assist,flat],a=simulate(...args,false),b=simulate(...args,true);
      if(a.length!==b.length)throw Error('different driving duration '+args);
      for(let j=0;j<a.length;j++){
        const old=a[j],opt=b[j],id=args.join('/')+' step '+j;
        inspect(old,opt,state,id);inspect(old.rig,opt.rig,sensors,id);
        inspect(old.rig.disc,opt.rig.disc,[0,1,2,3],id);
        for(let u=0;u<4;u++)inspect(old.wheels[u],opt.wheels[u],tyre,id+' wheel '+u);
      }
   }
 }finally{globalThis.apexFormula=native}
 if(invocations<18000)throw Error('kernel not exercised '+invocations);
 for(const arg of [null,new ArrayBuffer(64),new ArrayBuffer(8192)]){let rejected=false;try{native(arg)}catch(e){rejected=true}if(!rejected)throw Error('unexpected layout accepted')}
 return JSON.stringify({compared,maxDelta,invocations})
})()
