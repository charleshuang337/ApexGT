// Layered atmospheric scattering around the solar disc. The photographic
// HDR sky supplies the large-scale cloud cover and reflected luminance.
float3 ray=normalize(-ViewToEye);
float h=saturate(ray.z);
float3 sun=normalize(SunVector.rgb);
float alignment=saturate(dot(sun,ray));
float dusk=saturate(Dusk),cloud=saturate(Overcast),rain=saturate(RainLevel);
float horizonHeight=exp(-6.7*h);
float3 zenith=lerp(float3(.078,.222,.484),float3(.077,.127,.286),dusk);
float3 horizon=lerp(float3(.905,1.078,1.255),float3(1.45,.718,.396),dusk);
float3 natural=lerp(zenith,horizon,horizonHeight);
float3 probe=min(5.3,max(CloudMap.rgb,.0001));
// A thin, moving high layer contributes only between the horizon mist and
// the zenith. The increasingly distant octaves fade before they alias.
float2 p=ray.xy*(1.81/(h+.125))+RaceSeconds*float2(.00185,.00091);
float f=0.,weight=.57;
[unroll]for(int j=0;j<4;j++){
    float2 cell=floor(p);
    float2 st=frac(p);st=st*st*(3.-2.*st);
    float4 z=cell.x+float4(0.,1.,0.,1.)+((cell.y+float4(0.,0.,1.,1.))*157.);
    float4 rnd=frac(z*.1031);rnd*=rnd+33.33;rnd=frac(rnd*(rnd+rnd));
    f+=weight*lerp(lerp(rnd.x,rnd.y,st.x),lerp(rnd.z,rnd.w,st.x),st.y);
    p=float2(1.69*p.x-1.25*p.y,1.25*p.x+1.69*p.y);
    weight*=.489;
}
float deck=smoothstep(.477-.13*cloud,.715-.11*cloud,f)*smoothstep(.025,.275,h);
// The moon and fainter stars remain fixed to world directions. Only the
// cloud layers advect with the simulation. Fade all small sources in rain.
if(NightLevel>.5){
    float az=atan2(ray.y,ray.x);
    float2 skyGrid=float2(az*(668.0/6.2831853),h*118.0);
    float2 gridCell=floor(skyGrid);
    float3 key=frac(float3(gridCell.xyx)*float3(.1031,.1030,.0973));
    key+=dot(key,key.yzx+33.33);
    float3 seeds=frac((key.xxy+key.yzz)*key.zyx);
    float2 starOffset=frac(skyGrid)-(.16+.68*seeds.xy);
    float starSize=.042+.061*seeds.z;
    float stars=(1.-smoothstep(.0,starSize,length(starOffset)))*smoothstep(.898,.999,seeds.z)*smoothstep(.028,.215,h);
    float horizonN=exp(-8.4*h);
    float veil=saturate(deck*.89+cloud*cloud*.9+rain*.66);
    float3 base=lerp(float3(.0023,.0055,.017),float3(.027,.047,.084),horizonN);
    float city=.47+.28*sin(az*3.21)+.18*cos(az*8.12);
    base+=float3(.079,.045,.016)*city*exp(-19.*h);
    float3 cloudyNight=float3(.013,.020,.039)+float3(.021,.023,.029)*horizonN;
    float structure=.61+f*.63+min(.38,dot(probe,float3(.23,.52,.25)));
    float3 cloudsAtNight=lerp(base,cloudyNight*structure,veil);
    float3 moonTint=float3(.72,.84,1.);
    float disc=1.-smoothstep(.010,.0118,length(ray-sun));
    float aura=.052*pow(alignment,42.)+.168*pow(alignment,976.)+.32*pow(alignment,10465.);
    float3 glow=moonTint*(aura*(1.-.83*veil)+(stars*1.8+disc*3.7)*(1.-veil));
    return (cloudsAtNight+glow)*lerp(.72,1.,smoothstep(-.05,.012,ray.z));
}
float3 whiteCloud=lerp(float3(1.38,1.46,1.48),float3(1.13,.618,.401),dusk);
float3 fair=lerp(natural,probe,smoothstep(.01,.27,h)*(.651-.139*dusk));
fair=lerp(fair,whiteCloud,deck*(.4+.11*alignment));
float3 shadow=lerp(float3(.72,.78,.88),float3(.295,.356,.453),sqrt(h));
shadow=lerp(shadow,probe,.73*smoothstep(.018,.265,h));
shadow*=.846+.321*f;
shadow=lerp(shadow,shadow*float3(.854,.734,.68),dusk*.58);
float3 combined=lerp(fair,shadow,cloud);
float disk=smoothstep(.999962,.999989,alignment);
float light=pow(alignment,9.)*.193+pow(alignment,46.)*.454+pow(alignment,269.)*.87+pow(alignment,1104.)*.92;
float3 solar=lerp(float3(1.09,.964,.842),float3(1.34,.493,.183),dusk);
float3 aura=solar*(light+disk*10.)*(1.-.968*cloud)*(1.-.535*deck);
float3 amber=lerp(float3(.413,.348,.456),float3(1.63,.598,.189),pow(alignment,5.7))*dusk*
   pow(alignment,2.4)*exp(-3.89*h)*(.61-.50*cloud);
float haze=(1.-smoothstep(.02,.21,h))*rain;
combined=lerp(combined,float3(.467,.518,.592),haze*.39);
return (combined+amber+aura)*lerp(.753,1.,smoothstep(-.05,.012,ray.z));
