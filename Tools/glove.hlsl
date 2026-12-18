// Fine knitted glove material in centimetres. Stitches are locked to each
// moving segment. Average high frequencies at distance rather than aliasing.
float2 p=float2(Local.y+.56*Local.x,Local.z-.76*Local.x);
float fp=max(length(ddx(p)),length(ddy(p)));
float visibility=1.-smoothstep(.041,.16,fp);
float2 cell=floor(p*7.);
float3 h=frac(cell.xyx*float3(.1031,.1030,.0973));
h+=dot(h,h.yzx+33.33);
float nap=frac((h.x+h.y)*h.z);
float variegation=sin(34.8*p.y+.77*sin(23.*p.x))*.044+cos(40.3*p.x-.8*p.y)*.047;
float thread=(.19*(nap-.5)+variegation)*visibility;
float folds=.013*sin(4.67*p.x+cos(5.55*p.y))+.009*cos(7.14*p.y);
float x=Bind.x,y=Bind.y,z=-Local.x*10.;
float r=length(float2(ddx(x),ddy(y)));
float fade=1.-smoothstep(1.7,4.2,r);
float edge=x-(178.2+.026*y+.161*(z-70.)+.00129*y*y);
float seam=smoothstep(30.,52.,z)*smoothstep(-68.,-44.,y)*(1.-smoothstep(22.,52.,y));
float band=(1.-smoothstep(.58,.92+.41*r,abs(edge)))*seam;
float puncture=(1.-smoothstep(.4,.93+.28*r,abs(edge-2.56)))*smoothstep(.21,.5,frac(.21*y-.092*z))*seam;
float3 material=Original*(.86+thread+folds);
material=lerp(material,float3(.575,.615,.649),saturate((band+.44*puncture)*fade));
// Small original woven chevron and stitching on the thumb. Bind carries the
// rest surface before the pose transform so embroidery moves with the fabric.
float2 s=float2(x-137.,y-15.);
float2 mark=float2(s.x*.93+s.y*.376,s.y*.93-s.x*.376);
float logo=abs(mark.y-(2.72-.60*abs(mark.x)));
float sew=(1.-smoothstep(.76,1.19+.28*r,logo))*(1.-smoothstep(4.9,6.42,abs(mark.x)));
float dot0=(1.-smoothstep(.53,1.05+.21*r,abs(3.43+mark.y)))*(1.-smoothstep(.86,2.16,abs(mark.x)));
material=lerp(material,float3(.69,.72,.74),saturate(sew+dot0)*fade*smoothstep(2.,13.,z));
float inset=1.-smoothstep(2.4,3.7,abs(edge+6.8));
float knit=pow(.5+.5*cos((y-x*.6)*1.75),2.);
material*=1.+.14*seam*knit*inset*fade;
return material+.0014;
