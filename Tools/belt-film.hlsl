// Continuous grooves survive the shutter integral. Only the finer diagonal
// ribs are suppressed at high angular speed.
float x=min(UV.x,1.-UV.x);
float band=smoothstep(.215,.258,x);
float wet=saturate(Water);
float tread=smoothstep(.5,1.,Kind);
float depth=saturate(Kind*.5);
float a=abs(x-.331),b=abs(x-.429);
float footprint=max(.0012,min(.012,fwidth(x)));
float slit=1.-smoothstep(.003,.006+footprint,a);
slit+=depth*(1.-smoothstep(.002,.006+footprint,b));
float u=frac(52.*Rotated.y+sign(.5-UV.x)*.86+.76*(x-.35));
float channel=1.-smoothstep(.014,.096,abs(u-.47));
float waste=slit+channel*(1.-Shutter);
float shade=saturate(waste)*tread*band;
float rough=.735-.34*wet-.062*band*wet+.112*shade;
float dark=1.-.35*shade;
float seal=1.-smoothstep(.008,.026,abs(x-.246));
return float3(rough,dark,seal*.016*wet);
