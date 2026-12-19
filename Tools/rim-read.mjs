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
// The position marker, tyre codes and F2 garage series are vehicle labels.
const nonKeys=(id,t,i)=>t==='P'&&(['rimrace','rimtr','rimorders','rimdemo'].includes(id)||
  id.startsWith('rimforce')&&i===0&&/^\d+$/.test(data[id][1])&&/^\/ \d+$/.test(data[id][2])&&/排名\s+RSB/.test(data[id][3]))||t==='I'&&id==='rimsetup'||t==='F2'&&id==='rimgarage';
const issues=rows.flatMap(([name,line])=>line.filter((txt,i)=>!nonKeys(name,txt,i)&&forbidden.test(txt)).map(txt=>[name,txt]));
console.log({counts,issues});assert.equal(issues.length,0);
const fields={rimgrid:['G920','更多设置'],rimstart:['G920'],rimtr:['前翼','十字键'],rimpause:['比赛暂停','G920','XBOX'],rimonly:['比赛暂停'],rimsetup:['小雨','半雨胎'],rimphoto:['VIEW','LSB'],rimcoach:['按 Y'],rimrace:['左降','右升'],rimcoachtr:['十字键选择'],rimcontrol:['反馈强度','XBOX']};

for(const [name,tokens] of Object.entries(fields))for(const t of tokens)assert.ok(data[name]?.join('|').includes(t),name+' lacks '+t);
if(data.rimforcegrid){
  for(const [screen,needle] of Object.entries({rimforcegrid:'LSB',rimforcesetup:'差速器',rimforcehot:'下压力',rimforcebraking:'回收',rimforcepower:'放电',rimforcelock:'车轮抱死'}))
   assert.ok(data[screen]?.join('|').includes(needle),screen+' lacks '+needle);
}
assert.ok(rows.length>=19);
console.log('Verified',rows.length,'wheel screens and',Object.values(counts).reduce((x,y)=>x+y),'captions');
