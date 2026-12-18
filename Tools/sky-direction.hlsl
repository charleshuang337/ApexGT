// The source probes include track buildings and trees. Sample only sky elevations
// here, preserving the complete HDRI for local reflections and sky lighting.
float3 ray = normalize(-ViewToEye);
float height = saturate(ray.z);
float z = lerp(ProbeFloor,1.,height);
return normalize(float3(ray.xy*sqrt(max(1.-z*z,.00001)/max(1.-height*height,.00001)),z));
