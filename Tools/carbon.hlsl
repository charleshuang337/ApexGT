// Two-over-two tow weave in part space. Analytic footprint filtering avoids
// sparkling when a narrow element crosses the screen at race speed.
float2 p=float2(Local.x+.537*Local.z,Local.y+.782*Local.z);
p=float2(p.x+p.y,p.y-p.x)*1.69;
float fp=max(length(ddx(p)),length(ddy(p)));
float detail=1.-smoothstep(.18,.81,fp);
float2 q=floor(p);
float warp=step(.5,frac(.25*(q.x+q.y)));
float u=lerp(p.x,p.y,warp);
float f=frac(u);
float bundle=pow(max(0.,4.*f*(1.-f)),.42);
float strands=sin(37.69911*u)*(1.-smoothstep(.023,.104,fp));
float directional=lerp(.82,1.125,warp);
float value=.50+bundle*directional*.64+.095*strands;
float grazing=pow(1.-saturate(abs(dot(Normal,View))),3.);
float reflectance=lerp(.95,value,detail);
return Original*reflectance*(1.+.38*grazing)+float3(.004,.005,.006)*grazing;
