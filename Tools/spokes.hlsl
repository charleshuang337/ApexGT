// Integrate the coverage of a periodic spoke over a rectangular shutter.
// A complete pitch always has the same coverage, independent of frame time.
float2 q=float2(UV.x*2.-1.,1.-2.*UV.y);
float r=max(length(q),.1);
float theta=atan2(q.x*Face,q.y);
float sweep=lerp(.011,.119,saturate((r-.24)*1.39));
float cycles=(theta+sweep-Angle)*Count*.159154943;
float pitch=clamp(Shutter,.074,1.);
float coverage=saturate(Count*(.021-.005*r)/max(.17,1.244*r));
coverage=clamp(coverage+.067+.143*smoothstep(.72,.94,r),.14,.83);
float a=cycles+.5*coverage-.5*pitch;
float b=a+pitch;
float area=(floor(b)-floor(a))*coverage+min(frac(b),coverage)-min(frac(a),coverage);
float spokes=saturate(area/pitch);
float hub=1.-smoothstep(.27,.38,r);
float lip=smoothstep(.926,.995,r);
float mask=lerp(spokes,.95,saturate(hub+lip));
float light=.36+.38*exp(-pow(abs(r-.915)*12.,2.))+.21*hub+.064*cos(6.28*r);
return float3(mask,light,0.);
