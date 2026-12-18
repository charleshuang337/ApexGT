// Track the tread in turns. All high-frequency details fade to their
// circumferential average as angular travel exceeds the camera exposure.
float band=min(UV.x,1.-UV.x);
float side=1.-smoothstep(.155,.235,band);
float wet=saturate(Film);
float age=saturate(Wear);
// Micro-scuff follows the belt rather than the unrotated contact mesh.
float2 q=Rolled*float2(297.,914.);
float3 jitter=frac(floor(q).xyx*float3(.103,.113,.077));
jitter+=dot(jitter,jitter.yzx+33.33);
float grain=frac((jitter.x+jitter.y)*jitter.z)-.5;
float dissolve=(1.-smoothstep(.16,1.14,max(length(ddx(q)),length(ddy(q)))))*(1.-Angular);
float3 worn=min(Scuff*1.09,float3(.052,.052,.054));
float3 belt=lerp(Original,worn,.44*age*(1.-Angular));
belt=lerp(belt,Swept,Angular);
belt*=1.-.17*wet;
belt*=1.+grain*dissolve*(.16+.39*age);
float buff=smoothstep(.26,.36,band)*(1.-smoothstep(.441,.5,band));
belt*=1.-.11*age*buff;
float3 wall=lerp(belt,float3(.017,.018,.020),.76);
float cord=1.-smoothstep(.0012,.004,abs(band-.061));
float bead=1.-smoothstep(.001,.005,abs(band-.024));
wall*=1.-cord*.26+bead*.28;
float mark0=1.-smoothstep(.002,.006,abs(band-.086));
float mark1=1.-smoothstep(.002,.006,abs(band-.133));
float edge=1.-smoothstep(.001,.004,abs(band-.168));
float paint=saturate(mark0+mark1+edge*.28);
wall=lerp(wall,Stripe,paint*(1.-.91*Deflation)*(.92-age*.37));
wall*=1.-Deflation*.26;
float ribs=cos(753.9822*Rolled.y)*dissolve;
wall*=1.+.071*ribs*smoothstep(.035,.079,band)*(1.-smoothstep(.12,.161,band));
float texturePass=1.-.18*age*age*(1.-side)*(.25+abs(sin(294.*band)));
return lerp(belt,wall,side)*texturePass;
