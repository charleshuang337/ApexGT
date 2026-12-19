// Read the text actually emitted by the UE canvas. This also catches
// keyboard cues embedded in multi-line copy and localised TR subtitles.
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {readFileSync,writeFileSync} from 'node:fs';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
const version=process.argv[2]||'v1.8.1',bucket=process.argv[3];
const dir='Checks/'+(bucket?bucket+'/Checks/':'');
const buf=readFileSync(dir+(bucket?'run.txt':version+'-bootstrap.txt'));
const log=buf.toString(buf.readUInt16LE(0)===0xfeff?'utf16le':'utf8');
const data=Object.create(null);
for(const line of log.split(/\r?\n/)){
 const m=/^hint (rim\w+) (.*)/.exec(line);if(!m)continue;
 (data[m[1]]??=[]).push(m[2].trim());
}
const rows=Object.entries(data),counts=Object.fromEntries(rows.map(([key,line])=>[key,line.length]));
writeFileSync(dir+'rim-ui-'+version+'.json',JSON.stringify(data,null,2));
const forbidden=/回车|空格|数字键|可直接输入|Z ?\/ ?E|鼠标|滚轮|按住?\s*[CGHITRVWMF]|\b(ENTER|TAB|ESC|F[2-9]|F10|SPACE|SHIFT)\b|^([CGHITRVZJQKOLPN]|E \/ Z)$/;
// Only a zero-speed dial followed by RPM may label neutral as N.
const neutral=(a,i)=>a[i]==='N'&&a[i-2]==='0'&&a[i-1]==='KM/H'&&/^\d+ RPM$/.test(a[i+1]);
assert.ok(neutral(['0','KM/H','N','3600 RPM'],2));
assert.ok(!neutral(['0','KM/H','N','重新发车'],2)&&!neutral(['N','重新发车'],0));
// The position marker, tyre codes and F2 garage series are vehicle labels.
const nonKeys=(id,t,i)=>t==='P'&&(['rimrace','rimtr','rimorders','rimdemo'].includes(id)||
  (id.startsWith('rimforce')||id.startsWith('rim250'))&&i===0&&/^\d+$/.test(data[id][1])&&/^\/ \d+$/.test(data[id][2])&&/排名\s+RSB/.test(data[id][3]))||t==='I'&&id==='rimsetup'||t==='F2'&&id==='rimgarage'||neutral(data[id],i);
const issues=rows.flatMap(([name,line])=>line.filter((txt,i)=>!nonKeys(name,txt,i)&&forbidden.test(txt)).map(txt=>[name,txt]));
console.log({counts,issues});assert.equal(issues.length,0);
const staged=!!data.rimflow260_home;
const fields={rimgrid:staged?['G920','设置','赛车选择','赛道学习准备']:['G920','更多设置'],rimstart:['G920'],rimtr:['前翼','十字键'],rimpause:['比赛暂停','G920','XBOX'],rimonly:['比赛暂停'],rimsetup:['小雨','半雨胎'],rimphoto:['VIEW','LSB'],rimcoach:['按 Y'],rimrace:['左降','右升'],rimcoachtr:['十字键选择'],rimcontrol:['反馈强度','XBOX']};

for(const [name,tokens] of Object.entries(fields))for(const t of tokens)assert.ok(data[name]?.join('|').includes(t),name+' lacks '+t);
if(staged){
 const cards={
   home:['赛车选择','赛道选择','设置','赛道学习准备'],
   event:['赛前设置','通用设置','赛道演示','比赛模式确认'],
   general:['音乐与电台','控制设置','画面与声音','更多设置'],
   shows:['新手教程','神手一圈','星辰一圈','实战演示'],
   qual:['练习赛','排位赛','正赛','确认开赛','Q1','Q2','Q3','左右拨片调整时长或圈数'],
   more:['摄影模式','后轮视角','退出游戏']
 };
 for(const [id,labels] of Object.entries(cards)){
   const lines=data['rimflow260_'+id];assert(lines,'missing '+id);
   for(const label of [...labels,'G920','A','B'])assert(lines.includes(label),id+' lacks '+label);
   if(id!=='qual')assert(!lines.includes('确认开赛'),'start visible on '+id);
   if(id!=='more')assert(!lines.includes('退出游戏'),'exit visible on '+id);
 }
 for(const [id,name] of [['home','赛道学习准备'],['event','比赛模式确认']]){
   assert(data['rimflow260_'+id].filter(t=>t===name).length>=2,name+' must appear both in header and in action row');
 }
}
if(data.rimforcegrid){
  for(const [screen,needle] of Object.entries({rimforcegrid:'LSB',rimforcesetup:'差速器',rimforcehot:'下压力',rimforcebraking:'回收',rimforcepower:'放电',rimforcelock:'车轮抱死'}))
   assert.ok(data[screen]?.join('|').includes(needle),screen+' lacks '+needle);
}
if(data.rim240radmenu){
 assert(data.rim240radmenu.includes('天气雷达')&&data.rim240radmenu.some((t,i)=>neutral(data.rim240radmenu,i)));
 assert(data.rim240radcall.some((t,i)=>neutral(data.rim240radcall,i)));
 assert(data.rim240quit.join('|').includes('B 取消'));
}
if(data.rim250more){
 assert(data.rim250more.includes('更多设置')&&data.rim250more.includes('退出游戏'));
 assert(!data.rimstart.includes('退出游戏')&&!data.rimgrid.includes('退出游戏')&&!data.rim250gridrandom.includes('退出游戏'));
 for(const label of ['车损与轮胎','差距与圈速','进站策略','天气预报'])assert(data.rim250menu.includes(label),label);
 for(const label of ['AI 对手强度','夜间','随机'])assert(data.rim250weather.includes(label),label);
 assert(data.rim250plan.includes('进站损失')&&data.rim250plan.some(v=>v.includes('采纳')));
}
assert.ok(rows.length>=19);
console.log('Verified',rows.length,'wheel screens and',Object.values(counts).reduce((x,y)=>x+y),'captions');
