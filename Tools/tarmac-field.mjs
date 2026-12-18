// Generate a tileable roughness and depression field for the asphalt. Every
// noise octave wraps at its own lattice size, including the anisotropic ones.
import {createCanvas} from '@napi-rs/canvas';
import {fileURLToPath} from 'node:url';
import {writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';
const size=1024,canvas=createCanvas(size,size),g=canvas.getContext('2d');
const map=g.createImageData(size,size);
let seed=23287;
const rand=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296);
const weights=Float32Array.from({length:65536},rand);
const fade=x=>x*x*x*(x*(x*6-15)+10);
function field(u,v,w,h){
 const x=u*w,y=v*h,i=Math.floor(x),j=Math.floor(y);
 const a=fade(x-i),b=fade(y-j);
 const left=i%w,right=(i+1)%w,top=(j%h)*256,bottom=((j+1)%h)*256;
 return (weights[top+left]*(1-a)+a*weights[top+right])*(1-b)+(weights[bottom+left]*(1-a)+a*weights[bottom+right])*b;
}
for(let i=0;i<6;i++)for(let j=0;j<31;j++){
 const t=j/31,w=4<<i,h=7<<i;
 assert.equal(field(t,0,w,h),field(t,1,w,h));
 assert.equal(field(0,t,w,h),field(1,t,w,h));
}
for(let y=0;y<size;y++)for(let x=0;x<size;x++){
 const k=(y*size+x)*4,u=(x+.5)/size,v=(y+.5)/size;
 let v0=0,gain=.51;
 for(let i=0;i<6;i++){v0+=gain*field(u,v,4<<i,7<<i);gain*=.51}
 map.data[k]=(v0-.287)*512;
 map.data[k+1]=(.69*field(u,v,13,8)+.23*field(u,v,24,29)+.08*rand())*255;
 map.data[k+2]=rand()*255;map.data[k+3]=255;
}
let vertical=0,horizontal=0;
for(let i=0;i<size;i++){
 vertical+=Math.abs(map.data[i*4]-map.data[((size-1)*size+i)*4])/size;
 horizontal+=Math.abs(map.data[i*size*4]-map.data[((i+1)*size-1)*4])/size;
}
assert.ok(vertical<1.8&&horizontal<1.8,'edge discontinuity');
g.putImageData(map,0,0);
writeFileSync(fileURLToPath(new URL('Baked/T_TrackWeather.png',import.meta.url)),canvas.toBuffer('image/png'));
console.log({horizontal,vertical});
