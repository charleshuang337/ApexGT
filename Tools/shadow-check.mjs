// Verify the new shadow geometry against the original visible meshes.
// In particular, no billboard carrying another surface can be suppressed.
import {readFileSync,writeFileSync,existsSync,mkdirSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import assert from 'node:assert/strict';
process.chdir(fileURLToPath(new URL('../',import.meta.url)));
mkdirSync('Checks',{recursive:true});
const load=k=>{
 if(!existsSync('Tools/Baked/'+k+'.apx'))return JSON.parse(readFileSync('Content/Drive/'+k+'.json','utf8'));
 const b=readFileSync('Tools/Baked/'+k+'.apx');
 assert.equal(b.subarray(0,4).toString(),'APX2');
 return JSON.parse(b.subarray(8,8+b.readUInt32LE(4)).toString());
};
const field=load('track_spa'),shade=load('spa_shade');
const selected=field.parts.filter(p=>p.role.startsWith('wide')&&p.list.length&&p.list.every(v=>v.type==='Foliage'&&v.tex==='Canopy'));
const visible=field.parts.flatMap(p=>p.list.filter(t=>t.type==='Foliage')).reduce((s,t)=>s+t.vc/8,0);
assert.equal(selected.length,296);
assert.equal(visible,50761);
assert.equal(shade.parts.length,8);
const total=selected.flatMap(p=>p.list).reduce((s,t)=>s+t.vc/8,0);
assert.equal(shade.billboards,total);
assert.equal(shade.tiles,selected.length);
assert(shade.stands.length>4000&&shade.stands.length<.55*visible);
const byKind=Array(8).fill(0);
for(const [k,x,y,z,width,h,yaw] of shade.stands){
 assert(Number.isInteger(k)&&k>=0&&k<8);
 assert([x,y,z,width,h,yaw].every(Number.isFinite));
 assert(h>40&&width>10&&width<4200&&h<3700);
 byKind[k]++;
}
assert(byKind.every(k=>k>=60));
for(const [i,p] of shade.parts.entries()){
 assert.equal(p.role,'plant'+i);
 assert.equal(p.list.length,1);
 assert.equal(p.list[0].type,'Finish');
 assert(p.list[0].ic<=3*80);
}
const bark=load('woodland'),near=load('canopy_shade');
assert.equal(near.parts.length,5);
assert.equal(near.source.length,5);
for(const [i,p] of near.parts.entries()){
 const src=bark.parts[i+5],r=near.source[i];
 assert.equal(p.role,'plant'+(i+5));
 assert.equal(p.list.length,1);
 assert.equal(p.list[0].type,'Finish');
 assert.equal(r.bark,src.list.filter(q=>q.type!=='Crown').reduce((sum,s)=>sum+s.ic/3,0));
 assert.equal(p.list[0].ic/3,r.bark+r.needles);
 assert(r.needles>60&&r.needles<=6200);
 assert(r.coverage>.015&&r.coverage<.65);
}
const report={near:near.source,visible,unchanged:{mixed:field.parts.filter(p=>p.list.some(v=>v.type==='Foliage')&&!selected.includes(p)).length,instances:field.growth.length},billboards:total,segments:selected.length,
   shadows:shade.stands.length,byKind,triangles:shade.parts.reduce((k,p,i)=>k+p.list[0].ic/3*byKind[i],0)};
console.log(report);
writeFileSync('Checks/forest-shadows-'+(process.argv.includes('--260')?'260':'250')+'.json',JSON.stringify(report,null,2)+'\n');
