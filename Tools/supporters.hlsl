// The same spatial ripple crosses nearby seats, but individuals keep
// different resting movement and rhythms. Weights and lengths are authored
// on the limbs and are independent of mesh simplification level.
float phase = Seed * 6.2831853;
float3 dist = PositionWS - PassingCar;
float nearEvent = saturate(1.0 - dot(dist,dist) * (1.0/225000000.0));
float vigour = 0.28 + 0.35*nearEvent + (0.2+nearEvent)*Excitement;
float body = sin(RaceTime*(1.35+0.95*Seed) + phase * 4.7);
float hands = sin(RaceTime*(4.1+2.5*Seed) + phase*7.1);
float roll = sin(RaceTime*(2.87+0.45*Seed) + phase*2.58);
float pulse = sin(RaceTime*5.3 + PositionWS.x*.0016 - PositionWS.y*.0013);
float upper = saturate(FlexWeight * 1.7);
float reach = saturate((FlexWeight-0.17)*1.22);
float3 delta = float3(body*3.7,roll*4.9,1.9*body)*upper;
delta += float3(3.0*roll,6.9*hands,6.*hands+2.55*pulse)*reach;
return delta * vigour;
