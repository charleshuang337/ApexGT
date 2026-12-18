// Water remains tied to the simulated road cells. The macro texture only controls
// how a cell fills at aggregate scale. The game does not add water on a dry cell.
float volume=saturate(Depth);
float2 q=TrackUV*float2(2.33,.88);
float fine=sin(4.13*q.x+1.5*sin(q.y))+sin(q.y*3.22+sin(q.x*2.81));
float hollow=saturate((.87-Micro)*1.25+.063*fine);
float gloss=smoothstep(.38,.96,volume*(.77+.66*hollow));
float amount=lerp(volume,saturate(volume*.88+gloss*.25),volume);
float pooled=lerp(.277,.047,gloss);
float normal=lerp(.29,.09,gloss);
return float3(amount,pooled,normal);
