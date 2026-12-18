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
float coverage=RainStrength*.91;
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
if(coat<.0008)return Scene.rgb;
float2 driftUV=clamp(uv-deflect/float2(aspect,1),.0001,.9999)-uv;
float3 light=SceneTextureLookup(st+scale*driftUV,14,true).rgb;
float3 glow=SceneTextureLookup(st+scale*driftUV*.54,14,true).rgb;
float3 water=lerp(light,glow,.23)*(1.-saturate(shade));
return lerp(Scene.rgb,water,saturate(coat*1.7))+float3(.73,.87,.97)*spec;
