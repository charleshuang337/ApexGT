// Each overlay (garage, track, tuning, audio or wheel) returns to its caller.
// Only the final page owns a start action, including with a controller.
export const sessions=['practice','qualifying','race'];
const pages={
 home:['J','K','settings','prepare'],
 event:['G','settings','shows','modes'],
 settings:['F10','F9','display','more'],
 display:['quality','F','M','C'],
 more:['F5','F4','rearAxle','exit'],
 shows:['U','L','O','F7'],
 modes:[...sessions.map(v=>'choose:'+v),'start']
};
export function createLobby(){return {page:'home',focus:3,origin:'home',last:{}}}
export function viewLobby(v,mode){
 const actions=pages[v.page];
 const step=v.page==='modes'?3:v.page==='event'||v.page==='shows'||v.origin==='event'&&['settings','display','more'].includes(v.page)?2:1;
 return {page:v.page,step,actions,action:actions[v.focus],focus:v.focus,selected:sessions.indexOf(mode),origin:v.origin};
}
export function showPage(v,page,mode,focus){
 if(!pages[page])return;
 v.last[v.page]=v.focus;
 if(page==='settings'&&!['more','display','settings'].includes(v.page))v.origin=v.page;
 v.page=page;
 const selected=Math.max(0,sessions.indexOf(mode));
 v.focus=focus??(page==='modes'?selected:v.last[page]??(['home','event'].includes(page)?3:0));
}
export function previousPage(v,mode){
 const back={home:'settings',event:'home',shows:'event',modes:'event',settings:v.origin,display:'settings',more:'settings'};
 showPage(v,back[v.page],mode);
}
export function lobbyInput(v,raw,mode){
 const keys=pages[v.page],action=keys[v.focus];
 if(raw==='Enter')return action;
 if(raw==='Escape'||raw==='back'){previousPage(v,mode);return ''}
 if(raw==='Left'||raw==='Right'||raw==='Up'||raw==='Down'){
    v.focus=(v.focus+keys.length+(raw==='Left'||raw==='Up'?-1:1))%keys.length;
    return '';
 }
 if(raw==='P'||raw==='rimMenu'){
    if(['settings','more','display'].includes(v.page))showPage(v,v.origin,mode);
    else showPage(v,'settings',mode);
    return '';
 }
 if(raw==='Tab'||raw==='mode'){
   if(v.page==='home')showPage(v,'event',mode);
   else if(v.page==='event')showPage(v,'modes',mode);
   else if(v.page==='modes')return 'choose:'+sessions[(sessions.indexOf(mode)+1)%3];
   return '';
 }
 if(raw==='home'){showPage(v,'home',mode,3);return ''}
 const i=keys.indexOf(raw);
 if(i>=0)v.focus=i;
 if(raw==='settings'||raw==='display'||raw==='more'||raw==='shows'||raw==='prepare'||raw==='modes'){
   if(i>=0)showPage(v,raw==='prepare'?'event':raw,mode);
   return '';
 }
 if(['W','N','begin','confirm'].includes(raw)||v.page!=='modes'&&(raw==='start'||raw.startsWith('choose:')||raw.startsWith('duration:')))return '';
 return raw;
}
