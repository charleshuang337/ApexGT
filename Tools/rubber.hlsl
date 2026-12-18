// Compute in the unrotated local wheel frame, in centimetres. Wheel.Top and
// Wheel.Front remain perpendicular to the steered, cambered axle.
float3 lateralAxis=normalize(Axle);
float3 longitudinal=normalize(cross(lateralAxis,Vertical));
float3 top=normalize(cross(longitudinal,lateralAxis));
float3 radial=longitudinal*Local.x+top*Local.z;
float r=max(0.01,length(radial));
float3 radialDir=radial/r;
float3 d=radial+lateralAxis*Local.y;
float side=sign(Local.y);
float bead=saturate((r/Radius-.62)/.38);
float pressureLoss=saturate(Deflation);
// Keep the metal rim and bead concentric. Sidewalls buckle outward while
// the belt drops to the effective rolling radius. No rotating star silhouette.
float buckle=4.*bead*(1.-bead);
float width=abs(Local.y);
float beltDrop=Radius*.267*bead*pressureLoss;
float panel=buckle*pressureLoss*(1.42+.32*cos(3.0*Local.x/Radius));
float bulge=side*smoothstep(3.,10.,width)*(pressureLoss*.054*width+panel);
float3 offset=-beltDrop*radialDir+lateralAxis*bulge;
float height=dot(d+offset,Vertical)+Radius*(1.-.267*pressureLoss);
float flex=1.-smoothstep(0.,5.1+Sink+pressureLoss*3.,height);
float shoulder=smoothstep(3.,11.,abs(Local.y))*side;
float flexion=flex*flex*(.35*Sink*shoulder+Lateral+.43*pressureLoss*shoulder);
float3 delta=offset+flexion*lateralAxis;
float touch=dot(d+delta,Vertical)+Radius*(1.-.267*pressureLoss);
return delta+Vertical*max(0.,Sink-touch);
