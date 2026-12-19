// Compact transport from the race VM to UE must be lossless. Inactive cars
// must not show stale wheel/pit/damage data on the next visibility transition.
(()=>{
const r=apex.race,patches=['track','paint','curb','concrete','apron','grass','gravel'];
const text=(packed,dt=0,options={})=>apexFrame(JSON.stringify({packed,dt,gas:.8,...options}));
const check=(q,why)=>{if(!q)throw Error(why)};
let values=0,frames=0,total=0,packed=0;
function compare(){
 const a=text(false), b=text(true), full=JSON.parse(a),reduced=JSON.parse(b);
 check(reduced.opponentStride===82,'missing compact opponent transport');
 const data=new Float64Array(globalThis.apexRivals);
 check(data.length===11*82,'wrong capacity');
 for(let i=1;i<full.cars.length;i++){
   const car=full.cars[i],u=reduced.cars[i];
   if(!car.visible){check(!u.visible&&!u.block,'hidden opponent');continue}
   check(u.block===i&&!u.wheels&&!u.xyz&&!u.pose&&!u.damage,'duplicate packet');
   let n=(i-1)*82;
   const match=v=>{const q=data[n++];check(Number.isFinite(q)&&Math.abs(q-Number(v))<1e-9,'number mismatch '+[i,n,v,q]);values++};
   car.xyz.forEach(match);car.pose.forEach(match);
   for(const k of ['aero','v','brake','angle','acc','lat','frontG'])match(car[k]);
   for(const key of ['front','nose','rear','body'])match(car.damage[key]);
   for(const w of car.wheels)w.forEach((x,k)=>match(k===5?patches.indexOf(x):x));
   check(n===82*i,'record stride');
   for(const k of ['s','x','water','gap','number','compound','vehicle','finish','visible','stage','boost','id'])
      check(car[k]===u[k],k+' header changed');
   check(JSON.stringify(car.pit)===JSON.stringify(u.pit)&&JSON.stringify(car.crash)===JSON.stringify(u.crash),'pit or crash state lost');
 }
 check(JSON.stringify(full.cars[0])===JSON.stringify(reduced.cars[0]),'player changed');
 frames++;total+=a.length;packed+=b.length;
}
for(const weather of ['clear','rain','dynamic']){
 apex.init({options:{opponents:11,manual:false,weather,compound:weather==='rain'?'wet':'medium'}});
 text(true,0,{actions:['prepare','modes','start']});
 for(let i=0;i<64;i++){text(true,.083);if(i%5===0)compare()}
 const car=r.cars[2];car.wheels[0].flat=true;car.damage.front=.34;car.damage.nose=.12;
 text(true,.096);compare();car.s=r.me.s+1450;compare();
 car.s=r.me.s+39;car.pit.stage='waiting';compare();car.pit.stage='';
 text(true,.06,{rewind:true});compare();text(true,.03);compare();
}
check(packed/total<.64,'wire size not reduced enough '+packed/total);
return JSON.stringify({frames,values,total,packed,ratio:packed/total});
})()
