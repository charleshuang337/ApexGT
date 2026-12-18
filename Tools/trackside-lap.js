// TV shots are deterministic with position, regardless of replay speed.
(()=>{
 const check=(ok,m)=>{if(!ok)throw Error(m)},result={};
 for(const track of ['spa','sarthe','daytona']){
  apex.init({options:{track,weather:'rain',vehicle:'499p'}});
  const shot=(s,keys=[])=>{apex.race.me.s=s;return JSON.parse(apexFrame(JSON.stringify({dt:0,actions:keys}))).trackCam};
  check(!shot(0,['F3']),'TV shots must be opt-in during a demo');
  const first=shot(0,['L','F3','I']);
  check(first&&first.span>=5&&first.span<12,'No camera-specific lens on '+track);
  const entries=[];
  for(let s=0;s<apex.race.length;s+=23){
    const p=shot(s);
    if(p.station!==entries.at(-1)?.station)entries.push({at:s,...p});
    else check(p.pos.join()===entries.at(-1).pos.join(),'Drifting fixed camera');
    check(p.span>=5&&p.span<12&&Math.abs(p.along)<270&&p.side!==0,'camera framing invalid');
  }
  for(const q of entries.reverse())check(shot(q.at).pos.join()===q.pos.join(),'rewind picks wrong camera');
  check(!shot(80,['C']),'failed to return from TV');
  result[track]=entries.length;
 }
 return JSON.stringify(result);
})()
