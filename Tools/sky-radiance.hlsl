// A continuous horizon, solar aureole and low-angle transmission. All structures
// at the horizon are meshes in the world and move with parallax.
float3 ray=normalize(-ViewToEye);
float h=saturate(ray.z);
float3 sun=normalize(SunVector.rgb);
float alignment=saturate(dot(sun,ray));
float atmosphere=exp(-h*5.);
float sunset=saturate(Dusk);
float cloud=saturate(Overcast);
float3 horizon=lerp(float3(.78,.982,1.21),float3(1.24,.633,.364),sunset);
float3 skyHigh=lerp(float3(.121,.285,.533),float3(.116,.158,.286),sunset);
float3 natural=lerp(skyHigh,horizon,atmosphere);
float3 evening=lerp(float3(.551,.527,.576),float3(1.6,.807,.326),pow(alignment,4.5));
float3 source=min(float3(4.6,4.6,4.6),max(CloudMap.rgb,0.));
float3 weather=lerp(float3(.59,.67,.811),float3(.325,.398,.509),h);
weather*=lerp(float3(1.,1.,1.),float3(.858,.717,.656),sunset*.6);
float3 clear=lerp(natural,source,smoothstep(.002,.289,h)*(.771-.145*sunset));
float3 wet=lerp(weather,source,.81*smoothstep(0.,.302,h));
float3 combined=lerp(clear,wet,cloud);
float light=pow(alignment,18.)*.37+pow(alignment,120.)*.91+pow(alignment,782.)*1.03;
float3 solar=lerp(float3(1.014,.942,.829),float3(1.,.486,.215),sunset);
float disc=smoothstep(.999968,.999986,alignment);
float3 aura=solar*(light+disc*8.)*(1.-.965*cloud);
float3 amber=evening*sunset*pow(alignment,3.8)*exp(-3.*h)*(.55-.45*cloud);
return (combined+amber+aura)*lerp(.735,1.,smoothstep(-.056,.01,ray.z));
