// Clouds drift on two layers at different heights. Integrate in view
// direction so the horizon stays fixed across large banking transitions.
float3 dir=normalize(-ViewToEye);
float h=saturate(dir.z);
float rate=0.00067*RaceSeconds*(1.0+0.66*CloudAmount);
float2 wind=normalize(float2(.894,.447));
float2 direction=dir.xy-wind*(sin(rate)*.30)*(h+.06);
float2 xy=normalize(direction+float2(1e-6,1e-6));
float z=lerp(ProbeFloor,1.0,h);
return float3(xy*sqrt(max(.000001,1.-z*z)),z);
