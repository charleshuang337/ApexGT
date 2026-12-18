// Taper the exposure at both ends. Preserve width when seen edge-on.
float y=UV.y;
float profileWidth=1.-smoothstep(.23,.50,abs(UV.x-.50));
float head=smoothstep(.0,.27,y)*(1.-smoothstep(.64,1.,y));
return float3(profileWidth*head,.82+.29*y,1.);
