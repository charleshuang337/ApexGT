// Fine flake response follows the panel and converges to a uniform finish
// as sub-pixel flakes merge. A slight darkening off the pigment normal keeps
// the base hue visible while the separate clear coat catches the environment.
float2 p=float2(Local.x-.622*Local.y,Local.z+.863*Local.y)*5.2;
float fp=max(length(ddx(p)),length(ddy(p)));
float3 cell=frac(floor(p).xyx*float3(.1031,.1030,.0973));
cell+=dot(cell,cell.yzx+33.33);
float seed=frac((cell.x+cell.y)*cell.z);
float flake=(seed-.5)*(1.-smoothstep(.18,.95,fp));
float nv=abs(dot(normalize(Normal),View));
float diffuse=1.-.14*pow(1.-nv,1.65)+flake*.085;
float3 fleck=pow(saturate(seed),12.)*(1.-smoothstep(.15,.85,fp))*float3(.021,.021,.017);
return Original*(diffuse*Film.x)+fleck;
