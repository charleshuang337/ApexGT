// The user-facing guide and the packed UE path must agree exactly, including
// across the start/finish seam, camera changes, weather and empty frames.
(()=>{
 const r=apex.race;
 let frames=0,values=0,total=0,binary=0;
 const require=(ok,msg)=>{if(!ok)throw Error('guide buffer '+msg)};
 const f=guideBuffer=>JSON.parse(apexFrame(JSON.stringify({guideBuffer})));
 for(const [track,vehicle,weather,sim] of [
   ['spa','499p','dynamic',false],['sarthe','963','rain',true],
   ['daytona','mustang','clear',true],['spa','ferrari','rain',true],
   ['spa','gt86','drizzle',true],['spa','ferrari','clear',false]]){
   apex.init({mode:'time',options:{track,vehicle,weather,pattern:'front',compound:'medium',line:'all',tuning:{sim}}});
   r.state='running';r.count=0;
   const len={spa:7004,daytona:4023,sarthe:13626}[track];
   for(const type of ['all','corners','off'])for(const at of [0,90,900,1421,3456,len-12,len+9]){
     r.options.line=type;r.me.s=at;r.me.v=(62+frames%5*45)/3.6;
     r.me.water=(frames%7)*.14;r.me.damage.front=frames%3*.27;
     const a=f(false).guide,packed=f(true);
     if(type==='off'){require(!a&&!packed.guide,'unexpected off');continue}
     const d=new Float64Array(globalThis.apexGuide);
     require(d.length===52*13&&Number.isInteger(packed.guide),'no native buffer');
     require(a.length===packed.guide&&a.every((v,i)=>v===d[i]),[track,vehicle,type,at,a?.length,packed.guide]);
     require(!f(true).guide,'unchanged frame repeated');
     values+=a.length;frames++;total+=JSON.stringify(a).length;binary+=a.length*8;
   }
 }
 apex.init({mode:'time',options:{track:'spa',vehicle:'499p',line:'all'}});
 apex.act('O');
 const a=f(false).guide;
 require(a?.length>1&&f(true).guide===a.length&&a.every((v,i)=>v===new Float64Array(apexGuide)[i]),'star match');
 r.me.pit.stage='entry';require(!f(true).guide,'pit retains stale line');
 r.me.pit.stage='';require(f(true).guide>0,'pit exit missing line');
 require(total>binary*1.5,'capacity');
 return JSON.stringify({guideFrames:frames,values,bytesBefore:total,bytesAfter:binary,star:true});
})()
