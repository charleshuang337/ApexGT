// Playback is driven by decoded audio samples, independently of the 120 Hz
// race clock. Only user choices and the current selection belong to the save.
import program from '../Content/Drive/Music/program.json' with {type:'json'};
const menu=program.filter(t=>t.menu);
const songs=program.filter(t=>!t.menu);
const stations=[...new Set(songs.map(t=>t.station))];
const stationNames=['全部曲目',...stations];
const clamp=(x,l,h)=>Math.min(h,Math.max(l,x));
const volume=(n,d)=>Number.isFinite(n)?clamp(Math.round(n),0,100):d;
const playlist=(id,selection)=>id==='menu'?menu:selection.station?songs.filter(t=>t.station===selection.station):songs;
const spin=(list,n,d)=>list[(list.indexOf(n)+list.length+d)%list.length];
const channelFor=r=>r.state==='ready'||r.state==='finished'||r.state==='qualResults'?'menu':'race';
function readChannel(id,s){
  const draft={on:s?.on===true,volume:volume(s?.volume,id==='menu'?48:24),
    station:id==='race'&&stations.includes(s?.station)?s.station:''};
  const list=playlist(id,draft);
  draft.song=list.find(t=>t.key===s?.song)?.key||list[0].key;
  return draft;
}
export function initDeck(profile){
  return {menu:readChannel('menu',profile?.menu),race:readChannel('race',profile?.race),
    open:false,tab:'menu',cursor:0,restore:false};
}
export const saveDeck=d=>({menu:{...d.menu},race:{...d.race}});
export function deckAction(d,r,key,val,n){
  const active=d.open?d.tab:channelFor(r);
  const c=d[active];
  const count=active==='menu'?4:5;
  const change=key==='Left'||key==='LeftBracket'||n<0?-1:1;
  const show=()=>{d.tab=channelFor(r);d.open=true;d.cursor=1;d.restore=['running','countdown'].includes(r.state);if(d.restore)r.pause()};
  const close=()=>{d.open=false;if(d.restore&&r.state==='paused')r.pause();d.restore=false};
  const next=()=>{c.song=spin(playlist(active,c).map(t=>t.key),c.song,change)};
  if(key==='audioEnd'){
    if(c.on&&c.song===val){next();return 2}
    return 1;
  }
  if(key==='F10'||key==='music'){if(d.open)close();else show();return 1}
  if(key==='LeftBracket'||key==='RightBracket'||key==='Backslash'){
    if(key==='Backslash')c.on=!c.on;else{next();c.on=true}return 2;
  }
  if(!d.open)return 0;
  if(['Escape','back','musicClose','P','home'].includes(key)){close();return 1}
  if(key==='Up'||key==='Down'){d.cursor=(d.cursor+count+(key==='Up'?-1:1))%count;return 1}
  if(key==='audioTab'){
    if(val==='menu'||val==='race'){d.tab=val;d.cursor=1}
    return 1;
  }
  if(key==='audioPick'){
    const song=program.find(t=>t.key===val);
    if(song&&song.menu===(active==='menu')){
      if(c.station&&c.station!==song.station)c.station=song.station;
      c.song=song.key;c.on=true;d.cursor=count-1;
    }
    return 2;
  }
  if(key==='audioSetting')d.cursor=clamp(Math.round(+val||0),0,count-1);
  else if(!['Left','Right','Enter','SpaceBar'].includes(key))return 1;
  if(d.cursor===0){d.tab=d.tab==='menu'?'race':'menu';return 1}
  if(d.cursor===1)c.on=!c.on;
  else if(d.cursor===2)c.volume=clamp(c.volume+5*change,0,100);
  else if(d.cursor===3&&active==='race'){
    c.station=spin(stationNames,c.station||stationNames[0],change);
    if(c.station===stationNames[0])c.station='';
    if(!playlist(active,c).some(t=>t.key===c.song))c.song=playlist(active,c)[0].key;
  }else next();
  return 2;
}
export function deckView(d,r){
  const channel=d.open?d.tab:channelFor(r),v=d[channel];
  const index=program.findIndex(t=>t.key===v.song),song=program[index];
  return {open:d.open,cursor:d.cursor,channel,index,key:v.song,on:v.on,volume:v.volume,
    paused:!d.open&&(r.state==='paused'||r.history.active),
    title:song.name,station:song.station,filter:v.station||stationNames[0],
    duration:song.samples/48000,total:program.length};
}
