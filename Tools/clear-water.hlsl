// Local coordinates, in centimetres. A sparse distribution of clear water
// beads changes microfacet spread on the painted surface. Avoid world-space
// noise sliding over the vehicle as it moves.
if(Wetness<.006)return float3(1.,0.,0.);
float2 q=float2(LocalPoint.x+.42*LocalPoint.y,LocalPoint.y+.86*LocalPoint.z);
float lod=1.-smoothstep(.27,.83,max(length(ddx(q)),length(ddy(q))));
float2 p=q*float2(1.59,1.95);
float2 cell=floor(p);
float3 h=frac(float3(cell.xyx)*float3(.1031,.103,.0973));
h+=dot(h,h.yzx+33.33);
float2 random=frac((h.xx+h.yz)*h.zy);
float2 delta=frac(p)-(.18+.64*random);
float r=.065+.104*random.x;
float bead=(1.-smoothstep(.013,.121,abs(length(delta)-r)))*step(random.y,.56*Wetness);
float streak=smoothstep(.88,.992,sin(q.y*1.9+.32*sin(q.x*.45)))*.15;
float spec=lod*(.17*bead+streak*random.x)*Wetness;
return float3(1.-Wetness*.057,spec,lod*bead*Wetness);
