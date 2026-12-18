// Source of the verge cutouts for the UE mesh exporter and the runtime lookup.
// All longitudinal boundaries are evaluated at the start of the rendered strip.
export function edgeSection(c,s,side,kerb,pits,width,gravelStart=14.5){
  const day=c.id==='daytona',le=c.id==='sarthe',near=side===c.side;
  const pos=s>=c.length-1000?s-c.length:s;
  const diverge=le?-480:day?-269:-331;
  const entry=near&&pos>=-c.entry&&pos<diverge;
  const merge=near&&pos>=c.merge&&pos<c.exit;
  const inside=near&&pos>=-c.entry&&pos<c.exit;
  const curb=!day&&kerb&&!entry&&!merge;
  const base=day?(side<0?'apron':'track'):inside||(pits&&!le)?'apron':
    kerb||width>gravelStart?'concrete':'grass';
  return {pos,near,entry,merge,inside,curb,paint:!entry&&!merge,base};
}
