(()=>{
  const {race:r,init}=apex;
  init({mode:'time',options:{line:'all'}});
  r.state='running';r.count=0;
  function marker(at,index,kph){
    r.me.s=at;r.me.v=kph/3.6;
    const g=JSON.parse(apexFrame('{}')).guide;
    if(!g||g.length<index*13+1)throw Error('No refresh after changing speed in the same segment');
    const v=g[13*index];return [v>>16,(v>>8)&255,v&255];
  }
  const test=(ok,text)=>{if(!ok)throw Error(text)};
  const suitable=marker(90,30,62);
  test(suitable[1]>225&&suitable[0]<92,'Low-speed green: '+suitable);
  const caution=marker(90,30,154);
  test(caution[0]>211&&caution[1]>165&&caution[2]<75,'Amber: '+caution);
  const hot=marker(90,30,245);
  test(hot[0]>235&&hot[1]<72,'High-speed red: '+hot);
  test(String(marker(90,30,62))===String(suitable),'Lift and brake feedback');
  r.me.wheels.forEach(t=>t.wear=.95);
  test(marker(90,30,154)[1]<84,'Grip loss');
  r.me.wheels.forEach(t=>t.wear=0);
  const climb=marker(900,7,316);
  test(climb[1]>235,'False Eau Rouge brake prompt');
  const draft=marker(1470,7,382);
  test(draft[1]>235,'False slipstream brake prompt');
  init();apex.act('O');const star=marker(1452,0,270);
  test(star[2]>230&&star[0]<130,'Star baseline');
  return JSON.stringify({suitable,caution,hot,climb,draft,star});
})()
