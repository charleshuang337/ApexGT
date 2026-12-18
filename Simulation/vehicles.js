// The classes below are game presets. Units are km/h for shift points and RPM for the limiter.
// Body profiles are original interpretations, with simplified performance for keyboard play.
export const series={
  f1:{label:'F1',title:'一级方程式',event:'大奖赛',laps:3,body:'formula',engine:'V6 混动',gears:[96,139,177,216,251,284,313,360],redline:12500,idle:3600,hybrid:true,
    aero:1,grip:1,power:1,brake:1,drag:1,steering:1,tow:1,pace:1,wear:1,note:'开放座舱，八速变速箱，直道可用 ERS。'},
  lemans:{label:'Le Mans',title:'勒芒原型车',event:'耐力赛',laps:6,body:'prototype',engine:'混动原型车',gears:[88,131,176,216,256,300,345],redline:8700,idle:2050,hybrid:true,
    aero:.62,grip:.925,power:.82,brake:.86,drag:.86,steering:.94,tow:1.1,pace:.88,wear:.75,note:'宽体封闭座舱，耐力配方轮胎。比赛由白天逐渐进入黄昏。'},
  f2:{label:'F2',title:'二级方程式',event:'冲刺赛',laps:2,body:'formula2',engine:'V6 涡轮',gears:[88,136,184,228,273,330],redline:8750,idle:2750,hybrid:false,
    aero:.685,grip:.93,power:.826,brake:.88,drag:1.01,steering:.98,tow:1,pace:.888,wear:1.06,note:'统一规格单座赛车，六速变速箱，考验出弯节奏。'},
  nascar:{label:'NASCAR',title:'美式房车',event:'杯赛',laps:4,body:'stock',engine:'V8 自吸',gears:[95,156,212,264,313],redline:8700,idle:1450,hybrid:false,
    aero:.217,grip:.78,power:.675,brake:.733,drag:1.06,steering:.82,tow:1.53,pace:.743,wear:1.12,note:'正赛以 80 km/h 滚动发车，尾流更强，重刹需提前。'},
  road:{label:'超跑',title:'经典公路超跑',event:'超跑挑战',laps:2,body:'coupe',engine:'公路跑车',gears:[86,134,179,224,267,309,345],redline:8500,idle:1100,hybrid:false,
    aero:.183,grip:.758,power:.776,brake:.725,drag:.862,steering:.86,tow:.92,pace:.765,wear:.95,note:'三家车厂的九款经典车型，兼顾老派机械感与现代混动。'},
  sport:{label:'性能轿跑',title:'性能轿跑',event:'性能车杯',laps:2,body:'saloon',engine:'V8 双涡轮',gears:[65,106,152,193,236,277,305,312],redline:7200,idle:950,hybrid:false,
    aero:.063,grip:.626,power:.62,brake:.636,drag:.77,steering:.794,tow:.94,pace:.568,wear:1.13,note:'大排量双涡轮车型。直线加速强，车重对制动和连续变向影响更大。'},
  jdm:{label:'JDM',title:'日系轻跑',event:'JDM 挑战',laps:2,body:'jdm',engine:'直列四缸',gears:[57,98,139,171,204,226],redline:7500,idle:1000,hybrid:false,
    aero:.031,grip:.583,power:.36,brake:.584,drag:.863,steering:1.02,tow:1,pace:.49,wear:.81,note:'后驱轻跑，弯中保持速度比出弯补油更重要。'}
};
export const vehicles={};
function add(category,key,name,mark,color,accent,number,changes={}){
  const v={...series[category],category,key,name,mark,color,accent,number,...changes};
  // A hybrid powertrain alone does not imply driver-controlled deployment.
  v.manualERS=v.hybrid&&category==='f1';
  v.max=v.gears.at(-1);v.open=v.body==='formula'||v.body==='formula2';
  v.speedLimit=v.category==='f1'?93.3:(v.max-(v.hybrid?13:0))/3.6;
  vehicles[key]=v;
}
add('f1','ferrari','法拉利 Ferrari','FERRARI',0xe30a17,0xffce22,16);
add('f1','mclaren','迈凯伦 McLaren','McLAREN',0xff7005,0x162034,1);
add('f1','mercedes','梅赛德斯 Mercedes','MERCEDES',0x232c31,0x00dfc2,63);
add('f1','redbull','红牛 Red Bull Racing','RED BULL',0x13245e,0xff372c,3);
add('f1','aston','阿斯顿·马丁 Aston Martin','ASTON MARTIN',0x007668,0xccf232,14);
add('f1','williams','威廉姆斯 Williams','WILLIAMS',0x153bca,0x5bd2ff,23);
add('f1','alpine','阿尔派 Alpine','ALPINE',0x187ad9,0xfa83af,10);
add('f1','haas','哈斯 Haas','HAAS',0xe6e6ea,0xe42736,87);
add('f1','racingbulls','小红牛 Racing Bulls','RACING BULLS',0xf4f4f7,0x1443cb,30);
add('f1','audi','奥迪 Audi','AUDI',0xa7adb2,0xff3722,27);
add('f1','cadillac','凯迪拉克 Cadillac','CADILLAC',0x222225,0xf1ede1,11);

add('lemans','499p','法拉利 499P','FERRARI',0xd80b18,0xffdb23,51,{engine:'V6 混动',motif:'bar'});
add('lemans','963','保时捷 963','PORSCHE',0xf1f2f4,0xe22332,6,{engine:'V8 混动',motif:'blade',redline:8100,power:.81,drag:.836});
add('lemans','gr010','丰田 GR010 Hybrid','TOYOTA',0x24252a,0xe61a2c,7,{engine:'V6 混动',motif:'split',redline:8200,grip:.94});
add('f2','prema','PREMA Racing','PREMA',0xd52026,0xf6f6fb,9);
add('f2','art','ART Grand Prix','ART GP',0xe9eaed,0xe02c37,8);
add('f2','mp','MP Motorsport','MP SPORT',0xff7911,0x243b50,17);
add('f2','dams','DAMS','DAMS',0x17306c,0xfad03c,18);
add('nascar','mustang','福特 Mustang','MUSTANG',0x174ed2,0xffffff,22,{motif:'stripes'});
add('nascar','camaro','雪佛兰 Camaro','CAMARO',0xf6b50a,0x1e2025,24,{motif:'split'});
add('nascar','camry','丰田 Camry','CAMRY',0xe31425,0xf7f8f7,20,{motif:'blade'});

add('road','f40','法拉利 F40','FERRARI',0xe01517,0x301f1b,40,{engine:'V8 双涡轮',gears:[87,151,209,268,324],redline:7750,
  aero:.117,grip:.69,power:.615,drag:.778,brake:.653,wing:'bridge',motif:'round',pace:.705});
add('road','enzo','法拉利 Enzo','FERRARI',0xffc10c,0x111216,12,{engine:'V12 自吸',gears:[94,148,200,254,308,350],redline:8350,
  aero:.205,grip:.74,power:.74,drag:.755,wing:'lip',motif:'round'});
add('road','laferrari','法拉利 LaFerrari','FERRARI',0xe90922,0x22252a,50,{engine:'V12 混动',gears:[88,136,185,230,276,317,350],redline:9250,
  hybrid:true,power:.89,brake:.78,aero:.247,grip:.784,wing:'lip',motif:'twin',pace:.806});
add('road','mcf1','迈凯伦 F1','McLAREN',0xb9bdc3,0x363a41,1,{engine:'V12 自吸',gears:[101,158,211,267,322,386],redline:7600,
  aero:.137,grip:.71,power:.77,drag:.59,brake:.66,wing:'lip',motif:'round',pace:.748});
add('road','p1','迈凯伦 P1','McLAREN',0xff7405,0x11151b,75,{engine:'V8 混动',gears:[86,134,183,233,282,320,350],redline:8500,
  hybrid:true,power:.875,brake:.789,aero:.261,grip:.79,wing:'active',motif:'arc',pace:.809});
add('road','senna','迈凯伦 Senna','McLAREN',0x08a6d6,0xff6116,65,{engine:'V8 双涡轮',gears:[86,130,178,223,263,300,335],redline:8250,
  power:.839,drag:.956,brake:.795,aero:.37,grip:.82,wing:'high',motif:'blade',pace:.813});
add('road','cgt','保时捷 Carrera GT','PORSCHE',0xc4c5bd,0x24282e,5,{engine:'V10 自吸',gears:[88,139,190,243,287,330],redline:8400,
  power:.695,grip:.725,aero:.17,brake:.7,wing:'active',motif:'split',pace:.745});
add('road','918','保时捷 918 Spyder','PORSCHE',0x42484f,0xabef24,18,{engine:'V8 混动',hybrid:true,
  power:.882,grip:.79,aero:.236,brake:.768,wing:'active',motif:'blade',pace:.808});
add('road','gt3rs','保时捷 911 GT3 RS','PORSCHE',0xf6f7f2,0xc31530,92,{engine:'水平对置六缸',gears:[75,118,165,206,247,277,296],redline:9000,
  power:.65,drag:1.18,grip:.824,aero:.348,brake:.807,wing:'high',motif:'bar',pace:.776});
add('sport','c63','Mercedes-AMG C 63 S','AMG',0xbfc8d1,0xffff48,63,{gears:[66,104,149,188,229,263,290],motif:'split',redline:7000,power:.566,pace:.559});
add('sport','m5','BMW M5 Competition','BMW M5',0x1654ad,0xb4e5ff,5,{motif:'blade',power:.67,grip:.649,redline:7200,gears:[65,104,151,190,231,268,290,305],awd:true,pace:.585});
add('sport','rs7','Audi RS 7 Sportback','AUDI',0x555968,0xe82832,7,{gears:[64,104,151,193,232,266,291,305],motif:'bar',redline:6900,awd:true});
add('jdm','gt86','Toyota GT86','TOYOTA',0xf36c19,0x262526,86,{engine:'水平对置四缸',power:.323,motif:'twin'});
add('jdm','mx5','Mazda MX-5 ND','MAZDA',0x9c0020,0xd8dfe8,55,{power:.35,gears:[55,96,133,167,196,219],motif:'twin',roadster:true});
add('jdm','s2000','Honda S2000 AP2','HONDA',0xf0c51b,0x222425,20,{power:.386,gears:[63,106,149,187,218,241],redline:8200,grip:.616,pace:.515,motif:'round',roadster:true});
add('jdm','rx7','Mazda RX-7 FD','MAZDA',0xfbf4e7,0xd51524,77,{engine:'双转子涡轮',gears:[68,114,164,214,251],redline:8000,power:.423,grip:.637,aero:.075,pace:.545,wing:'bridge',motif:'round'});
export const street=v=>['road','sport','jdm'].includes(v.category);
export const roadClasses=['road','sport','jdm'];
// Effective wheel power per tonne, launch target, dry tyre factor and aero factor.
// Values include driveline losses. They are game tuning values, not catalogue output.
const performance={
  f40:[259,4,.65,.11],enzo:[286,3.6,.708,.164],laferrari:[404,2.85,.786,.235],
  mcf1:[350,3.25,.68,.115],p1:[411,2.8,.796,.235],senna:[414,2.73,.835,.342],
  cgt:[264,3.55,.692,.153],'918':[374,2.65,.79,.233],gt3rs:[231,3.15,.86,.41],
  c63:[193,3.93,.627,.059],m5:[223,3.0,.649,.062],rs7:[202,3.5,.636,.06],
  gt86:[101,6.9,.572,.025],mx5:[106,6.45,.584,.015],s2000:[122,6.1,.599,.032],rx7:[149,5.3,.627,.07]
};
for(const [key,[kw,launch,grip,aero]] of Object.entries(performance)){
  const v=vehicles[key];
  Object.assign(v,{kw,launch,grip,aero,thrust:kw/(v.max/3.6)});
  if(key==='918')v.awd=true;
}
// Calibrate engines, brakes and usable lateral grip separately. A heavier road
// car on a track day does not get the same brake pressure as a prototype.
const roadSetup={
  f40:[212,.537,.78],enzo:[220,.563,.81],laferrari:[354,.597,.704],
  mcf1:[271,.545,.756],p1:[360,.594,.72],senna:[354,.608,.806],
  cgt:[217,.544,.8],'918':[315,.584,.732],gt3rs:[213,.614,.844],
  c63:[176,.53,.82],m5:[225,.562,.853],rs7:[179,.546,.828],
  gt86:[94,.49,.88],mx5:[106,.494,.884],s2000:[115,.526,.89],rx7:[110,.531,.893]
};
for(const v of Object.values(vehicles)){
  if(roadSetup[v.key]){
    const [kw,brake,attack]=roadSetup[v.key];
    Object.assign(v,{kw,brake,attack,thrust:kw/(v.max/3.6)});
  }
  if(v.category==='f1'){
    const relative={mercedes:1.009,redbull:1.005,mclaren:1.003,ferrari:1,racingbulls:.995,
      audi:.987,alpine:.976,williams:.972,haas:.972,cadillac:.963,aston:.947}[v.key];
    v.power=relative;v.grip=1+(relative-1)*.48;v.attack=.936*relative;
  }
  if(v.category==='lemans'){
    v.power={'499p':.746,'963':.73,gr010:.727}[v.key];v.attack=.964;
    v.aero=.561;v.brake=.827;v.grip=v.key==='499p'?.901:.889;
  }
  if(v.category==='f2')v.attack=.983;
  if(v.category==='nascar'){v.attack=.902;v.brake=.647;v.power=.617}
}
export const entries=Object.fromEntries(Object.keys(series).map(k=>[k,Object.values(vehicles).filter(v=>v.category===k)]));
// Keep the registration list in display order even for numeric model names.
entries.lemans.sort((a,b)=>['499p','963','gr010'].indexOf(a.key)-['499p','963','gr010'].indexOf(b.key));
const order=['f40','enzo','laferrari','mcf1','p1','senna','cgt','918','gt3rs'];
entries.road.sort((a,b)=>order.indexOf(a.key)-order.indexOf(b.key));
export const spec=c=>vehicles[c.vehicle]||vehicles.ferrari;
// 2026 team number presets. Driver names are registration labels only.
export const drivers={
  ferrari:[[16,'勒克莱尔'],[44,'汉密尔顿']],
  mclaren:[[1,'诺里斯'],[81,'皮亚斯特里']],
  mercedes:[[63,'拉塞尔'],[12,'安东内利']],
  redbull:[[3,'维斯塔潘'],[6,'哈贾尔']],
  aston:[[14,'阿隆索'],[18,'斯特罗尔']],
  williams:[[23,'阿尔本'],[55,'塞恩斯']],
  alpine:[[10,'加斯利'],[43,'科拉平托']],
  haas:[[87,'贝尔曼'],[31,'奥康']],
  racingbulls:[[30,'劳森'],[41,'林德布拉德']],
  audi:[[27,'霍肯伯格'],[5,'博托莱托']],
  cadillac:[[11,'佩雷兹'],[77,'博塔斯']]
};
export const driverName=c=>drivers[c.vehicle]?.find(([n])=>n===c.number)?.[1]||'';
export function selection(raw={}){
  const v=typeof raw.vehicle==='string'&&Object.hasOwn(vehicles,raw.vehicle)?vehicles[raw.vehicle]:vehicles.ferrari;
  const n=Number(raw.number);
  return {vehicle:v.key,number:Number.isInteger(n)&&n>=1&&n<=99?n:v.number};
}
export function roster(options,size){
  const player=spec(options),models=entries[player.category].filter(v=>v!==player);
  models.unshift(player);
  const used=new Set();
  const entriesForRace=Array.from({length:size},(_,i)=>{
    const v=models[i%models.length];
    let number=i?v.number:options.number;
    if(i&&used.has(number)&&drivers[v.key])number=drivers[v.key].find(([n])=>!used.has(n))?.[0]??number;
    while(used.has(number))number=number%99+1;
    used.add(number);
    return {vehicle:v.key,number};
  });
  if(options.level==='ace'){
    const strength=c=>{const v=spec(c);return v.power*v.grip*(v.attack||1)};
    const rivals=entriesForRace.slice(1).sort((a,b)=>strength(a)-strength(b));
    return [entriesForRace[0],...rivals];
  }
  return entriesForRace;
}
export const cssColor=n=>'#'+n.toString(16).padStart(6,'0');
export const lightPaint=n=>((n>>16)*.32+((n>>8)&255)*.58+(n&255)*.1)>158;
