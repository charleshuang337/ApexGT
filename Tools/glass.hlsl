// Post-tonemap visor refraction. PPI_PostProcessInput0 is bound by the Scene input.
// All animation is driven by the simulation clock so pausing also stops runoff.
if(RainStrength<.005)return Scene.rgb;
float2 uv=GetViewportUV(Parameters);
float2 st=GetDefaultSceneTextureUV(Parameters,14);
float2 scale=View.ViewSizeAndInvSize.xy*View.BufferSizeAndInvSize.zw;
if(ClosedCar>.5 && SceneTextureLookup(st,1,false).r < 102.) return Scene.rgb;
float aspect=View.ViewSizeAndInvSize.x/View.ViewSizeAndInvSize.y;
float2 p=(uv-.5)*float2(aspect,1);
float edge=smoothstep(.135,.54,length(p*float2(1.,1.41)));
float visor=1.-smoothstep(.71,.97,uv.y);
float2 deflect=0;
float spec=0,shade=0,coat=0;
float t=RaceSeconds;
float breeze=clamp(VehicleSpeed*.013,0.,1.);
float coverage=saturate(RainStrength*.89+.25*ScreenData.x);
float screenSpeed=saturate(VehicleSpeed*.014);
float wipe=0,film=0;
if (ClosedCar>.5) {
    // Intersect the camera ray with the blade plane. The blade sweeps about
    // the normal, so the angle remains correct when the driver's head leans.
    float3 ray=GlassForward.xyz*aspect+GlassRight.xyz*p.x-GlassUp.xyz*p.y;
    float3 axis=normalize(float3(.938,0,.345));
    float3 pos=ray*dot(GlassPivot.xyz,axis)/max(dot(ray,axis),.0001)-GlassPivot.xyz;
    float2 radial=float2(-pos.y,dot(pos,float3(-axis.z,0,axis.x)));
    float radius=length(radial);
    float ang=atan2(radial.x,radial.y);
    float2 range=float2(-.944,1.26);
    float now=BladePhase;
    float swept=acos(clamp(1.-2.*(ang-range.x)/(range.y-range.x),-1.,1.))*.15915494;
    float dryTime=min(frac(now-swept),frac(now-(1.-swept)));
    float band=smoothstep(.148,.181,radius)*(1.-smoothstep(.772,.814,radius));
    band*=smoothstep(range.x,range.x+.022,ang)*(1.-smoothstep(range.y-.014,range.y,ang));
    wipe=band*(1.-smoothstep(.046,.64,dryTime));
    float striation=sin(radius*417.)*.56+sin(radius*710.+sin(ang*8.))*.26;
    film=band*exp(-dryTime*8.)*coverage;
    deflect+=film*striation*float2(.0007,.0005);
    spec+=film*(.016+.011*striation);
    coat+=film*.5;
}
[unroll]for(int j=0;j<3;j++){
    float cells=j==0?28.:j==1?48.:84.;
    float2 q=p*cells+float2(38.71*j,7.13*j);
    q.x+=.16*sin(q.y*1.7+t*.08);q.y+=.12*cos(q.x*3.1);
    float2 grid=floor(q);
    float3 n=frac(float3(grid.xyx)*float3(.1081,.11369,.13787));
    n+=dot(n,n.yxz+33.33);
    float3 h=frac((n.xxy+n.yzz)*n.zyx);
    float life=frac(t*(.41+h.y*.64)+h.x);
    float appear=smoothstep(.015,.115,life)*(1.-smoothstep(.74,1.,life));
    float drift=life*life*life;
    float size=(.049+.127*h.z)*(.42+.58*edge);
    float2 pos=frac(q)-.5-(h.zy-.5)*.43;
    pos-=float2(sign(p.x)*.16*breeze,.255-.39*breeze)*drift;
    pos.y/=1.+drift*(.4+screenSpeed*1.39);
    pos.x/=1.+abs(p.x)*drift*breeze*2.;
    float d=length(pos)/max(size,.001);
    float mask=(1.-smoothstep(.86,1.08,d))*appear*visor*(.21+.79*edge)*(1.-wipe);
    mask*=smoothstep(h.x-.042,h.x+.065,coverage);
    float streak=smoothstep(.03,.51,life)*(1.-smoothstep(.77,.99,life))*smoothstep(.08,.02,abs(pos.x))*smoothstep(.39,.035,abs(pos.y+.14));
    float2 normal=pos/max(.001,size);
    deflect.x+=streak*.0013*sign(pos.x)*edge*coverage*(1.-wipe);
    deflect+=normal*(mask*(.59+.5*d)*size/cells*1.53);
    spec+=mask*(.75*exp(-31.*dot(normal+float2(.25,.56),normal+float2(.25,.56)))+
       .224*pow(saturate(d),7.)*saturate(.5+normal.y));
    shade+=mask*(.26*saturate(.61-normal.y)+.24*pow(saturate(d),6.));
    coat+=mask;
}
// Aspect and depth are in camera space. Layers: sliding connected rivulets,
// finer moving drops, in-wake particles and a drying wipe film left behind the blade.
float2 Rill=0;
float gather=0;
float loading=saturate(ScreenData.x);
float progress=ScreenData.y;

float velocity=saturate(VehicleSpeed/87.);
float zone=visor*(.11+.89*edge)*(1.-wipe);
if(zone>.01){
    [unroll] for(int m=0;m<2;m++){
        float cols=m==0?16.:23.;
        float2 rp=p*float2(cols,cols*.52)+float2(16.37*m,45.73*m);
        float2 cell=floor(rp);
        float3 hash=frac(cell.xyx*float3(.1031,.11369,.13787));
        hash+=dot(hash,hash.yzx+34.29);
        float3 seed=frac((hash.xxy+hash.yzz)*hash.zyx);
        float life=frac(progress*(.56+.28*seed.y)+seed.z);
        float shedding=smoothstep(.21,.96,life);
        float avail=smoothstep(0.,.11,life)*(1.-smoothstep(.83,1.,life));
        float2 ripple=frac(rp)-(.24+seed.zx*.489);
        float along=velocity*.34-.14;
        float2 dir=float2((p.x+.14*(seed.y-.5))*.31*velocity,-along);
        ripple-=dir*(shedding-.36);
        ripple.x+=.018*sin(17.*ripple.y+seed.y*27.6);
        float lens=.044+.078*seed.y;
        float2 ellipse=ripple*float2(.82,1.48-.65*shedding);
        float d=length(ellipse)/lens;
        float select=smoothstep(seed.x-.13,seed.x+.02,.64*coverage+.2*loading)*avail*zone;
        float rim=1.-smoothstep(.85,1.23,d);
        float trail=saturate(-dot(ripple,dir)/max(.0001,dot(dir,dir)));
        float2 stretch=ripple+dir*trail;
        float track=(1.-smoothstep(.013,.046,length(stretch)))*smoothstep(.08,.24,trail)*(1.-smoothstep(.73,1.,trail));
        track*=shedding*select;
        float power=rim*select;
        Rill+=ripple*power*.083+stretch*track*.038;
        spec+=power*.17*pow(saturate(ellipse.y/lens+.11),2.)+track*.039;
        spec+=select*.57*exp(-25.*dot(ellipse/lens+float2(.39,.44),ellipse/lens+float2(.39,.44)));
        shade+=power*(.11+.25*saturate(.37-ellipse.y/lens))+.045*track;
        gather+=power+.51*track;
    }
}
deflect+=Rill;
coat+=gather;
// The plume lays a fine film across the line of sight, thinning rapidly after
// moving away from the car ahead. Do not veil the dashboard or move the HUD.
float veil=loading*visor*(1.-.84*wipe)*smoothstep(67.,215.,SceneTextureLookup(st,1,false).r);
float2 grains=p*132.;
float rt=progress*5.21;
grains+=float2(sin(grains.y*.12)*.24,rt);
float2 gr=frac(grains)-.5;
float noise=frac(dot(floor(grains),float2(.7133,.5432)));
float small=(1.-smoothstep(.05,.183,length(gr)))*step(noise,.184*loading);
deflect+=gr*small*veil*.0014;
coat+=veil*(.17+.33*small);
spec+=veil*.043*small;
if(coat<.0008)return Scene.rgb;
float2 driftUV=clamp(uv-deflect/float2(aspect,1),.0001,.9999)-uv;
float3 light=SceneTextureLookup(st+scale*driftUV,14,true).rgb;
float3 glow=SceneTextureLookup(st+scale*driftUV*.54,14,true).rgb;
float3 water=lerp(light,glow,.23)*(1.-saturate(shade));
float3 finalColor=lerp(Scene.rgb,water,saturate(coat*1.7))+float3(.73,.87,.97)*spec;
return lerp(finalColor,float3(.62,.69,.74),veil*(.065+.032*small));
