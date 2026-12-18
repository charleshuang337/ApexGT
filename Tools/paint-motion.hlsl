// The supplied atlas consists of consecutive rows of six 64 px cube faces.
// Work in world directions, matching UE's non-rotating scene capture basis.
if(Enabled<.5)return SkyLight;
float3 dir=normalize(Ray);
float row=floor(Station.x),w=frac(Station.x);
float3 gathered=0;
[unroll] for(int j=0;j<2;j++){
    float distanceFade=1.-smoothstep(.27,.86,abs(dir.z));
    float3 p=normalize(dir+TrackAxis*((w-(float)j)*Station.z*distanceFade));
    float3 a=abs(p);
    float2 plane;
    float face;
    if(a.x>=a.y && a.x>=a.z){
       plane=float2(-p.z*sign(p.x),-p.y)/a.x;
       face=p.x>0.?0.:1.;
    }else if(a.y>=a.z){
       plane=float2(p.x,p.z*sign(p.y))/a.y;
       face=p.y>0.?2.:3.;
    }else{
       plane=float2(p.x*sign(p.z),-p.y)/a.z;
       face=p.z>0.?4.:5.;
    }
    float2 coord=(saturate(.5+.5*plane)*63.+.5)/64.;
    float band=(row+j>=Station.y)?0.:row+j;
    float2 uv=(coord+float2(face,band))/float2(6.,Station.y);
    float3 coded=Texture2DSampleLevel(RoadField,RoadFieldSampler,uv,0).rgb;
    float3 power=coded*coded;
    float3 response=power/max(.03,1.-power);
    float blend=w*w*(3.-2.*w);
    gathered+=response*(j?blend:1.-blend);
}
float sky=smoothstep(.105,.56,dir.z);
float cloud=Air.x,wet=Air.y,dusk=Air.z;
float lum=dot(gathered,float3(.2126,.7152,.0722));
float3 station=lerp(gathered,lum*float3(.84,.96,1.08),.61*cloud);
station*=lerp(float3(1.,1.,1.),float3(1.07,.636,.445),dusk*(1.-cloud*.7));
station*=1.-.28*cloud-.17*dusk;
float3 base=lerp(station,SkyLight,.06+.83*sky*max(cloud,dusk));
return lerp(SkyLight,base*float3(1.16,1.17,1.18),.87+.08*wet);
