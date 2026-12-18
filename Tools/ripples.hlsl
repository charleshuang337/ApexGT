float2 xy=AsphaltUV*2.;
float2 disturbance=0;
[unroll] for(int i=0;i<2;i++){
    float2 q=xy*float2(7.4+i*4.,6.2+i*5.3)+i*.47;
    float2 cell=floor(q);
    float3 seed=frac(float3(cell.xyx)*float3(.123,.1589,.117));
    seed+=dot(seed,seed.yzx+19.2);
    float3 val=frac((seed.xxy+seed.yzz)*seed.zxy);
    float progress=frac(TimeSeconds*(2.3+val.z)+val.x);
    float2 dist=frac(q)-.5-(val.yz-.5)*.26;
    float d=length(dist);
    float r=d-.32*progress;
    float slope=sin(96.*r)*exp(-800.*r*r)*(1.-progress);
    disturbance+=slope*dist/max(.0001,d)*step(val.y,RainAmount);
}
return float3(disturbance*.125*FilmDepth,0.);
