import roads from './roads.json' with {type:'json'};
// Plan coordinates in metres, adapted from Tomislav Bacinger's f1-circuits (MIT).
// X points east and Z points south. Height anchors follow the circuit visitor map.
const survey = [
  [0,0], [-114,-198], [-115,-207], [-110,-215], [-99,-219], [-88,-215], [-50,-197], [41,-153], [84,-126], [130,-93],
  [170,-59], [203,-24], [376,183], [389,195], [410,208], [447,232], [463,248], [477,270], [486,290], [492,312],
  [497,354], [500,369], [505,382], [515,400], [600,537], [655,624], [670,656], [680,681], [691,719], [760,958],
  [865,1320], [889,1407], [890,1422], [888,1437], [879,1450], [867,1460], [852,1469], [842,1478], [836,1488], [831,1504],
  [832,1520], [853,1613], [852,1630], [849,1644], [838,1661], [824,1672], [585,1837], [570,1843], [555,1844], [539,1839],
  [526,1829], [516,1816], [513,1802], [512,1788], [516,1774], [525,1760], [537,1750], [642,1685], [653,1674], [659,1662],
  [662,1649], [660,1632], [617,1505], [604,1453], [573,1293], [558,1201], [555,1186], [547,1169], [537,1155], [522,1140],
  [505,1129], [486,1122], [467,1119], [404,1115], [381,1117], [359,1124], [336,1133], [318,1145], [297,1165], [284,1184],
  [269,1212], [210,1360], [157,1491], [146,1512], [132,1526], [114,1536], [95,1542], [78,1542], [61,1538], [46,1532],
  [22,1516], [6,1509], [-14,1506], [-33,1508], [-51,1514], [-66,1524], [-75,1536], [-87,1553], [-184,1705], [-194,1714],
  [-206,1720], [-220,1723], [-236,1722], [-250,1716], [-315,1668], [-354,1640], [-364,1627], [-374,1612], [-380,1597], [-384,1580],
  [-385,1562], [-382,1541], [-375,1522], [-366,1499], [-353,1463], [-331,1423], [-306,1387], [-268,1345], [-205,1284], [-168,1255],
  [-136,1236], [26,1152], [49,1137], [72,1120], [92,1101], [110,1080], [126,1058], [148,1017], [166,978], [206,889],
  [213,869], [218,848], [218,822], [214,799], [190,737], [164,670], [133,585], [125,554], [117,516], [112,482],
  [109,453], [100,317], [102,308], [107,301], [116,299], [130,301], [145,301], [155,299], [162,292], [163,284],
  [159,273], [107,188]
];
export let LEN=7004;
export const clamp=(x,a=0,b=1)=>Math.max(a,Math.min(b,x));
export const lerp=(a,b,t)=>a+(b-a)*t;
export const mod=s=>((s%LEN)+LEN)%LEN;
export function rng(seed=1987){
  return ()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296);
}
const heights=[[0,418],[220,424],[330,422],[690,403],[890,391],[950,392],
  [1130,415],[1260,431],[1490,446],[2200,463],[2470,470],[2870,455],
  [3110,438],[3600,402],[4280,377],[4740,375],[5100,373],[5700,388],
  [6000,398],[6540,408],[LEN,418]];
const spaTurns=[
  [235,1,'La Source',1,75], [916,2,'Eau Rouge',-1,251], [1032,3,'Raidillon',1,249],
  [1143,4,'Raidillon',-1,265], [2285,5,'Les Combes',1,127], [2359,6,'Les Combes',-1,135],
  [2519,7,'Malmedy',1,146], [2921,8,'Bruxelles',1,113], [3157,9,'No Name',-1,139],
  [3690,10,'Pouhon',-1,201], [3919,11,'Pouhon',-1,215], [4370,12,'Fagnes',1,152],
  [4521,13,'Fagnes',-1,155], [4810,14,'Stavelot',1,134], [5032,15,'Paul Frère',1,180],
  [5780,16,'Blanchimont',-1,283], [6050,17,'Blanchimont',-1,248],
  [6606,18,'Bus Stop',1,76], [6672,19,'Bus Stop',-1,80]
];
export const circuits={
 spa:{id:'spa',code:'SPA',name:'斯帕',full:'SPA-FRANCORCHAMPS',country:'BELGIUM',event:'BELGIAN GRAND PRIX',
   length:7004,half:7.55,fence:11.6,splits:[2200,4740,7004],corners:spaTurns,
   entry:377,commit:402,limit:80,side:1,lane:14.63,box:20.5,stall:21,pitch:11.7,merge:324,exit:448,limitStart:-237,limitEnd:149,
   detail:'穿过巴士站右弯，从最后一个左弯外侧分流。出站经 La Source 内侧。'},
 sarthe:{id:'sarthe',code:'LM',name:'萨尔特',full:'CIRCUIT DE LA SARTHE',country:'FRANCE',event:'LE MANS ENDURANCE',
   length:13626,half:6.54,fence:11.5,splits:[1899,7671,13626],
   entry:740,commit:785,limit:60,side:1,lane:14.55,box:20.43,stall:3,pitch:10.7,merge:293,exit:515,limitStart:-139,limitEnd:394,
   detail:'勒芒 24 小时赛全布局。右侧进站，绕过福特减速弯，沿右侧白线驶向邓禄普弯。',
   corners:[[557,1,'Dunlop',1,232],[731,2,'Dunlop S',-1,97],[789,3,'Dunlop S',1,103],
    [1386,4,'La Forêt',-1,158],[1472,5,'La Forêt',1,163],[1803,6,'Tertre Rouge',1,182],
    [3940,7,'Hunaudières 1',1,114],[5924,8,'Hunaudières 2',-1,114],[7628,9,'Mulsanne',1,78],
    [9548,10,'Indianapolis',1,207],[9747,11,'Indianapolis',-1,102],[10049,12,'Arnage',1,72],
    [11114,13,'Maison Blanche',-1,242],[11482,14,'Porsche',1,188],[11644,15,'Pont',-1,202],
    [12018,16,'Karting',1,187],[12308,17,'Corvette',-1,172],[13145,18,'Ford 1',-1,94],
    [13187,19,'Ford 1',1,103],[13297,20,'Ford 2',-1,86],[13326,21,'Ford 2',1,88]]},
 daytona:{id:'daytona',code:'DAY',name:'戴通纳',full:'DAYTONA',country:'USA',event:'DAYTONA SPEEDWAY',
   length:4023,half:6.096,fence:6.65,splits:[1540,2500,4023],
   entry:465,commit:560,limit:55*1.609344,side:-1,lane:-72,box:-77.87,stall:23,pitch:12,merge:1560,exit:1850,limitStart:-258,limitEnd:258,
   detail:'2.5 英里三椭圆。T4 后驶入左侧内场，出站沿围裙道绕过 T1、T2，在后直道并线。',
   corners:[[820,1,'Turn 1',-1,320],[1310,2,'Turn 2',-1,320],[2690,3,'Turn 3',-1,320],[3150,4,'Turn 4',-1,320]]}
};
export let circuit=circuits.spa,corners=circuit.corners,splits=circuit.splits;
export let halfRoad=circuit.half, wall=circuit.fence;
export const isPit=s=>circuit.id==='spa'?s>6750||s<165:s>LEN-circuit.entry||s<circuit.exit;
export function ramp(a,b,s){
  const f=clamp((s-a)/(b-a));return f*f*(3-2*f);
}
// Use the same boundaries for the render mesh, tyre contacts and impact detection.
export const t1Runoff=s=>circuit.id==='spa'?41*ramp(152,241,mod(s))*(1-ramp(259,398,mod(s))):0;
export function wallAt(s,side){
  const pos=mod(s);
  if(circuit.id==='daytona')return side===1?wall:14.3;
  if(circuit.id==='sarthe'){
    if(side>0&&(pos>=LEN-circuit.entry||pos<=pitExit)){
      // Single right-hand barrier for both the rendered rail and the contact model.
      // Leave the Ford bypass and the Dunlop merge open to the automated pit path.
      const at=pos>LEN/2?pos-LEN:pos;
      if(at< -480)return wall+3*ramp(-740,-640,at)*(1-ramp(-518,-480,at));
      if(at<0)return wall;
      return wall-1.45*ramp(245,292,at)+4.2*ramp(292,335,at)-2.75*ramp(335,515,at);
    }
    let width=wall;
    for(const [at,id,,direction] of corners){
      if(direction*side<0&&Math.abs(at-pos)<180)width=Math.max(width,wall+18*Math.exp(-(((at-pos)/56)**2)));
    }
    return width;
  }
  if(side<0)return wall+t1Runoff(pos);
  if(pos>=mergeStart&&pos<pitExit)return lerp(14.98,wall,ramp(380,pitExit,pos));
  return wall-2.34*ramp(120,194,pos)*(1-ramp(400,476,pos));
}
export const gravelStart=14.5;
export let pitLane=circuit.lane,mergeStart=circuit.merge,pitExit=circuit.exit;
export const pitMerge=(s,x)=>x*circuit.side>0&&mod(s)>=mergeStart&&mod(s)<pitExit;
function smoothSeries(list,s){
  if(s<=list[0][0])return list[0][1];
  if(s>=list.at(-1)[0])return list.at(-1)[1];
  let i=0;while(list[i+1][0]<s)i++;
  const [a,ya]=list[i],[b,yb]=list[i+1],[c,yc]=list[i-1]||list[i],[d,yd]=list[i+2]||list[i+1];
  const t=(s-a)/(b-a);
  return lerp(ya,yb,t*t*(3-2*t))+(b-a)*t*(1-t)*((yb-yc)/(b-c)*(1-t)-(yd-ya)/(d-a)*t);
}
const spaEntry=[[-377,-1],[-365,1.1],[-356,3.1],[-350,6.1],[-344,10.6],[-339,15.2],[-334,19.1],[-327,21.6],[-312,22.4],[-280,24.3],[-238,25.65],[-224,24.85],[-202,20.6],[-177,14.63],[-165,14.63]];
const dayLane=[[-465,-3.9],[-370,-8.8],[-310,-10.3],[-263,-14.1],[-218,-26.6],[-157,-46],[-90,-63.7],[-15,-72],[43,-72],[101,-66.8],[175,-51.8],[243,-30.1],[287,-16],[327,-11.25],[405,-10.2],[505,-9.46],[570,-9.12]];
const leLane=[[-740,3.6],[-711,5.4],[-644,7.4],[-562,8.8],[-465,40],[-428,42],[-395,20],[-370,21],[-311,32],[-256,39],[-220,21],[-195,14.55],[-149,14.55],[0,14.55],[248,14.25],[292,12.94],[339,8.68],[389,4.91],[437,3.3],[515,1.84]];
export function pitOffset(s){
  if(circuit.id==='daytona')return s<=570?smoothSeries(dayLane,s):-9.12+4.36*ramp(mergeStart,pitExit,s);
  if(circuit.id==='sarthe')return smoothSeries(leLane,s);
  if(s<0)return smoothSeries(spaEntry,s);
  const approach=pitLane-2.43*ramp(120,194,s);
  return lerp(approach,5.62,ramp(mergeStart,pitExit,s));
}
// All surface decisions use the same two-metre segments as the rendered mesh.
export function hasCurb(s){
  const i=mod(Math.floor(s/2)*2);
  if(circuit.id==='daytona')return false;
  if(circuit.id==='sarthe')return Math.abs(route[i].k)>.0013||corners.some(([apex])=>Math.abs(apex-i)<65);
  return !isPit(i)&&(Math.abs(route[i].k)>.0009||i%500<90||i<370||i>6460);
}
export function nextTurn(s){return corners.find(c=>c[0]>s+3)||corners[0]}
export const overview=id=>id==='spa'?survey:roads[id];

function profile(s){
  let i=0;
  while(heights[i+1][0]<s)i++;
  const [a,ya]=heights[i], [b,yb]=heights[i+1];
  const [c,yc]=heights[i-1]||[6540-LEN,408], [d,yd]=heights[i+2]||[LEN+220,424];
  const t=(s-a)/(b-a);
  return lerp(ya,yb,t*t*(3-2*t)) + (b-a)*t*(1-t)*((yb-yc)/(b-c)*(1-t)-(yd-ya)/(d-a)*t) - 418;
}
function lengths(pts){
  const out=[0];
  pts.forEach(([x,z],i)=>{
    const [a,b]=pts[(i+1)%pts.length];
    out.push(out[i]+Math.hypot(a-x,b-z));
  });
  return out;
}
function resample(pts,scale=1){
  const ds=lengths(pts);
  let i=0;
  return Array.from({length:LEN},(_,s)=>{
    const d=s*ds.at(-1)/LEN;
    while(ds[i+1]<=d&&i<pts.length-1)i++;
    const t=(d-ds[i])/(ds[i+1]-ds[i]), p=pts[i],q=pts[(i+1)%pts.length];
    return [lerp(p[0],q[0],t)*scale,lerp(p[1],q[1],t)*scale];
  });
}
// Smooth the sampled polyline before a second arc-length parameterization.
function sampleRoute(){
  // Leave space inside the hairpin for the separate, physically narrower pit exit.
  // Widen the apex arc about the intersection of the approach and exit tangents.
  const spa=circuit.id==='spa',oval=circuit.id==='daytona';
  const input=resample(spa?survey.map(([x,z],i)=>i>0&&i<6?
    [-137+1.46*(x+137),-238+1.46*(z+238)]:[x,z]):roads[circuit.id]);
  const smooth=input.map((_,i)=>{
    let r=oval?48:!spa?36:i<395||i>6450 ? 8: (i>760&&i<1600?19:13);
    if(!spa&&!oval){
      for(const [a,b] of [[475,820],[1265,1850],[3870,4160],[5840,6160],[7520,7710],[9480,10118],[11320,12390],[13098,13380]]){
        const dist=Math.max(a-i,i-b,0);
        if(dist<170)r=Math.min(r,lerp(a===13098||a===7520?10:14,36,ramp(0,170,dist)));
      }
      r=Math.round(r);
    }
    let x=0,z=0,w=0;
    for(let j=-3*r;j<=3*r;j++){
      const k=Math.exp(-.5*(j/r)**2),p=input[mod(i+j)];
      x+=k*p[0];z+=k*p[1];w+=k;
    }
    return [x/w,z/w];
  });
  const pts=resample(smooth,LEN/lengths(smooth).at(-1));
  const elevations=pts.map((_,i)=>{
    if(spa)return [profile(i),0];
    if(oval){
      const bank=ovalAngle(i)*Math.PI/180;
      return [halfRoad*Math.sin(bank),bank];
    }
    const j=Math.floor(i/40),f=i%40/Math.min(40,LEN-j*40);
    const next=(j+1)%roads.heights.length;
    const sample=(k,col)=>{
      const p=(k+roads.heights.length)%roads.heights.length;
      // A road crossing below a bridge and one roadside return in the IGN terrain model.
      if(p===295||p===61)return (roads.heights[p-1][col]+roads.heights[p+1][col])*.5;
      return roads.heights[p][col];
    };
    const cubic=(k,col)=>lerp(sample(k,col),sample(k+1,col),f)+
      .5*f*(1-f)*((1-f)*(2*sample(k,col)-sample(k+1,col)-sample(k-1,col))+
      f*(2*sample(k+1,col)-sample(k,col)-sample(k+2,col)));
    const angle=k=>clamp((clamp(sample(k-1,1),-5,5)+2*clamp(sample(k,1),-5,5)+clamp(sample(k+1,1),-5,5))*.25,-5,5);
    const bank=lerp(angle(j),angle(next),f);
    return [cubic(j,0)-roads.heights[0][0],bank*Math.PI/180];
  });
  return pts.map(([x,z],i)=>{
    const a=pts[mod(i-2)], b=pts[mod(i+2)], dx=b[0]-a[0],dz=b[1]-a[1];
    const n=Math.hypot(dx,dz);
    return {x,z,y:elevations[i][0],bank:elevations[i][1],dx:dx/n,dz:dz/n,
      grade:(elevations[mod(i+2)][0]-elevations[mod(i-2)][0])*.25,k:0};
  });
}
function ovalAngle(s){
  const d=Math.min(s,LEN-s);
  const tri=18-15*ramp(78,289,d);
  return tri+28*(ramp(467,714,s)*(1-ramp(1402,1668,s))+ramp(2310,2566,s)*(1-ramp(3220,3496,s)));
}
export let route;
const cache=new Map(),subscribers=[];
export function onCircuit(fn){subscribers.push(fn);fn()}
export function useCircuit(id='spa'){
  const next=Object.hasOwn(circuits,id)?circuits[id]:circuits.spa;
  if(route&&circuit===next)return;
  circuit=next;LEN=next.length;corners=next.corners;splits=next.splits;
  halfRoad=next.half;wall=next.fence;pitLane=next.lane;mergeStart=next.merge;pitExit=next.exit;
  if(!cache.has(next.id)){
    const samples=sampleRoute();
    for(let i=0;i<LEN;i++){
      const a=samples[mod(i-5)],b=samples[mod(i+5)];
      samples[i].k=Math.atan2(a.dx*b.dz-a.dz*b.dx,a.dx*b.dx+a.dz*b.dz)/10;
    }
    cache.set(next.id,samples);
  }
  route=cache.get(next.id);
  for(const fn of subscribers)fn();
}
useCircuit();
// Scalar queries on either side of a car need no pose allocations.
export function gradeAt(s){
  const d=mod(s),i=Math.floor(d);
  return lerp(route[i].grade,route[(i+1)%LEN].grade,d-i);
}
export function frame(s){
  const d=mod(s),i=Math.floor(d),f=d-i;
  const a=route[i],b=route[(i+1)%LEN];
  return {x:lerp(a.x,b.x,f),z:lerp(a.z,b.z,f),y:lerp(a.y,b.y,f),
    dx:lerp(a.dx,b.dx,f),dz:lerp(a.dz,b.dz,f),
    grade:lerp(a.grade,b.grade,f),bank:lerp(a.bank,b.bank,f),k:lerp(a.k,b.k,f)};
}
export function crossSection(p,x){
  const onBank=circuit.id==='daytona'?Math.max(x,-halfRoad):clamp(x,-halfRoad,halfRoad);
  return [x-onBank+onBank*Math.cos(p.bank),onBank*Math.sin(p.bank)];
}
export function point(s,x=0,y=0){
  const p=frame(s);
  const [l,h]=crossSection(p,x);
  return [p.x-p.dz*l,p.y+y+h,p.z+p.dx*l];
}

// Independent entry centreline for the Ford chicane bypass. Projecting this
// path onto the main track normals would fold the road back on itself.
const lePath=roads.sarthePit.slice(0,31);
const leDistances=lengths(lePath);
function lePitPosition(s){
  const meters=clamp((s+711)/560)*leDistances[lePath.length-1];
  let i=0;
  while(i<lePath.length-2&&leDistances[i+1]<meters)i++;
  const a=lePath[i],b=lePath[i+1];
  const f=(meters-leDistances[i])/Math.max(.001,leDistances[i+1]-leDistances[i]);
  return [lerp(a[0],b[0],f),lerp(a[1],b[1],f)];
}
export function pitCenter(s){
  const p=point(s,pitOffset(s));
  if(circuit.id==='sarthe'&&s>=-740&&s< -151){
    const raw=[lePitPosition(s-4),lePitPosition(s),lePitPosition(s+4)];
    const mix=ramp(-739,-681,s)*(1-ramp(-196,-151,s));
    for(const d of [0,1])p[2*d]=lerp(p[2*d],(raw[0][d]+2*raw[1][d]+raw[2][d])*.25,mix);
    p[1]=lerp(p[1],lerp(frame(-710).y,frame(-151).y,clamp((s+710)/559)),mix);
  }
  return p;
}
export function pitFrame(s){
  const pos=pitCenter(s),a=pitCenter(s-1),b=pitCenter(s+1);
  const m=Math.max(.001,Math.hypot(b[0]-a[0],b[2]-a[2]));
  return {x:pos[0],y:pos[1],z:pos[2],dx:(b[0]-a[0])/m,dz:(b[2]-a[2])/m,
    grade:(b[1]-a[1])/m,bank:0,k:0};
}
export function pitPoint(s,x=0,h=0){
  const p=pitFrame(s);
  return [p.x-p.dz*x,p.y+h,p.z+p.dx*x];
}
// Match both position and tangent when taking control of a car that is
// already inside the entry markings. This prevents a lateral jump from the
// independent pit coordinates, especially at the Sarthe bypass.
function joinFrame(c,p){
  const a=c.pit,s=mod(a.start)-LEN,n=a.join,t=clamp((c.s-a.start)/n);
  const start=frame(s),v=point(s,a.from),q=pitFrame(s+n);
  const length=Math.hypot(q.x-v[0],q.z-v[2]);
  const co=Math.cos(a.entryYaw),si=Math.sin(a.entryYaw);
  const u=start.dx*co-start.dz*si,w=start.dz*co+start.dx*si;
  const curve=(x,y,i,j)=>lerp(x,y,t*t*(3-2*t))+length*t*(1-t)*((1-t)*i-t*j);
  const speed=(x,y,i,j)=>6*t*(1-t)*(y-x)+length*((1-4*t+3*t*t)*i+(3*t*t-2*t)*j);
  const dx=speed(v[0],q.x,u,q.dx),dz=speed(v[2],q.z,w,q.dz),m=Math.max(.0001,Math.hypot(dx,dz));
  const dy=speed(v[1],q.y+.018,start.grade,q.grade);
  return {stationScale:Math.hypot(m,dy)/n,x:curve(v[0],q.x,u,q.dx),z:curve(v[2],q.z,w,q.dz),y:curve(v[1],q.y+.018,start.grade,q.grade),
    dx:dx/m,dz:dz/m,k:p.k,grade:dy/m,bank:start.bank*(1-t*t*(3-2*t))};
}
export function vehicleFrame(c){
  const p=frame(c.s),s=mod(c.s+1000)-1000;
  const offset=c.x;
  if(c.pit.stage==='entry'&&c.pit.join&&c.s-c.pit.start<c.pit.join)return joinFrame(c,p);
  if(c.pit.stage&&s>=-circuit.entry&&s<pitExit){
    const q=pitFrame(s),dx=offset-pitOffset(s);
    const f=ramp(-circuit.entry,-circuit.entry+32,s)*(1-ramp(pitExit-25,pitExit,s));
    const pos=point(s,c.x);
    return {...q,x:lerp(pos[0],q.x-q.dz*dx,f),z:lerp(pos[2],q.z+q.dx*dx,f),
      y:lerp(pos[1],q.y+.018,f),k:p.k,bank:p.bank*(1-f)};
  }
  const [lateral,height]=crossSection(p,offset);
  if(circuit.id==='daytona'&&offset< -halfRoad)p.bank=0;
  p.x-=p.dz*lateral;p.z+=p.dx*lateral;p.y+=height;return p;
}
