// Dense contact ribbon. UV.x spans from the inner shoulder to the outside.
// UV.y is the fraction of the life of a droplet after contact.
float Segment=floor(UV.x*.5);
float2 p=float2(UV.x-2.*Segment,UV.y);
float age=p.y;
float k=saturate(1.-age);
float width=.68+.28*age;
float air=RaceTime;
float salt=frac(sin(floor(Segment)*71.839)*4651.24);
float rise=.5-.5*cos(6.28318*(2.67*age-air*.88+salt));
float radial=p.x+sin(3.8*age+salt*54.+air*4.4)*.035*age;
float2 q=float2(radial*23.,age*12.8-air*5.1+salt*6.);
float2 ij=floor(q);
float3 v=frac(ij.xyx*float3(.103,.1031,.11369));
v+=dot(v,v.zyx+33.33);
float2 seeds=frac((v.xy+v.yz)*v.zx);
float2 local=frac(q)-.12-.76*seeds;
float jet=1.-smoothstep(.038,.244,length(local*float2(1.73,.55)));
float rays=pow(saturate(.5+.5*sin(38.*radial+3.1*salt+sin(2.4*p.y-air*.73))),2.);
float cloud=smoothstep(.14,.94,seeds.x+seeds.y*.21);
float shred=saturate((1.-2.*age)+.69*cloud);
float shoulder=1.-smoothstep(width-.35,width,abs(2.*p.x-1.));
float glaze=smoothstep(.0,.046,age)*k*k*shoulder;
float froth=glaze*(.27+.205*rays+.135*rise+jet*.43)*(.36+.64*shred);
return float3(saturate(froth),.69+.31*rays+.6*jet,1.);
