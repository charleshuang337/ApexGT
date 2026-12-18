// UE axes are centimetres. The attachment along U=0 stays on the mast.
// Two travelling folds with a slowly varying gust separate adjacent flags.
float u=saturate(FlagUV.x);
float v=saturate(FlagUV.y);
float source=dot(LocalPoint.xy,float2(.0021,.00163));
float phase=source - WindTime*6.35 + u*8.47 + v*.78;
float puff=.83+.17*sin(WindTime*1.81+source*.44);
float wave=sin(phase)+.30*sin(phase*1.81+v*1.32);
float pitch=cos(phase*.84+v*1.7);
return float3(13.5*wave,-6.5*wave-4.9*pitch,5.7*pitch+2.8*wave)*WindLoad*puff*u;
