(()=>{
 function step(keys=[]){return JSON.parse(apexFrame(JSON.stringify({dt:0,actions:keys})))}
 const results=[];
 for(const vehicle of ['ferrari','prema','499p','gt86']){
   apex.init({options:{vehicle}});
   const cams=[step().cam];
   for(const key of ['C','C','C','F4','F4','F4'])cams.push(step([key]).cam);
   if(cams.join()!=='0,1,2,0,3,4,0')throw Error('Cockpit cycle or auxiliary cameras: '+cams);
   step(['F4']);const saved=step(['F4']).profile;
   apex.init(saved);if(step().cam!==4||step(['C']).cam!==0)throw Error('Camera preference lost');
   step(['O','F3']);if(step(['F4']).trackCam)throw Error('Two cameras competing');
   results.push(vehicle);
 }
 return results.join(', ');
})()
