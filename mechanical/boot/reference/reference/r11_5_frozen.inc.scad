// Free, uncompressed jacket; width is the long dimension of the section.
jacket_w=7.00;
jacket_h=3.40;
jacket_corner=1.70; // 1.70 = stadium; smaller gives flatter ends/sharper corners
clearance=.15;      // radial, beyond the modeled jacket profile
bore_min_w=0;        // optional minimum free stadium length; 0 = jacket + clearance
bore_min_h=0;        // optional minimum free thickness; 0 = jacket + clearance
neck_w=8.30;
neck_h=4.70;
slit=1.14;
// Axial x datum is R11.3 assembly; +X faces out.
inner_end=46.74;
hood_wall_in=49.38;
wall_out=50.58;
inner_shoulder=49.21;
outer_shoulder=50.76;
outer_end=52.02;
inner_lip=.66;  // installed +Z only, captures inner face of hood
outer_lip=.77;  // installed +Z and -Z, captures both outside faces
flare=.10;     // radial relief of both exits (short eased bevel)
roof_slope=.65; // dZ/dY in PRINT frame (short upper lip above throat)
base_slope=.75; // dZ/dY in PRINT frame (underside tangents)
land_z=-4.10;  // aligned flat landing along the back of the seam
land_half=.625; // corner relief, avoids a broad landing clipping the original capsule
center_y=-11.295; center_z=1.95;
N=24; e=.006;
function mulclip(t)=max(0,min(1,t));
function smooth(t)=let(q=mulclip(t))q*q*(3-2*q);
// A rounded rectangle in print section: transverse half-extent T,
// long half-extent U, corner radius R. z is the long coordinate.
function hw(T,U,R,z)=T-R+sqrt(max(0,R*R-pow(max(0,abs(z)-(U-R)),2)));
// Right bottom is the intersection of a rounded capsule and a defined flat/ramps.
// A sampled profile uses whichever is narrower; one transition may be faceted.
function low_half(T,U,R,z)=min(hw(T,U,R,z),land_half+(z-land_z)/base_slope);
function flank(extra)=let(T=neck_h/2,U=neck_w/2,R=T,
 zs=concat([for(i=[0:2*N]) land_z+(R-U-land_z)*i/(2*N)], [0,U-R],
 [for(i=[1:N]) U-R+R*sin(90*i/N)]))
 [for(z=zs) [(z<0?low_half(T,U,R,z):hw(T,U,R,z))+extra*smooth((z+3.38)/1.85)*smooth((U-z)/.83),z]];
function contour(p,n)=let(a=flank(p),b=flank(n))concat(a,[for(i=[len(b)-2:-1:0])[-b[i][0],b[i][1]]]);
// 2D bore is union of jacket offset and a dZ/dY roof tangent; the roof is never
// allowed to cut inward into the specified jacket clearance. Slit removes apex.
function rounded(T,U,R)=concat([for(q=[0:3],i=[0:N])let(a=q*90+i*90/N,
 s=q==0||q==3?1:-1,t=q<2?1:-1) [s*(T-R)+R*cos(a),t*(U-R)+R*sin(a)]]);
bore_w=max(bore_min_w,jacket_w+2*clearance);
bore_h=max(bore_min_h,jacket_h+2*clearance);
function bore(d)=let(T=bore_h/2+d,U=bore_w/2+d,R=jacket_corner+clearance+d)
 // Hull of rounded rectangle and upper tangent apex. Same true bottom and max width.
 // Upper tangent reduces overhang without requiring any bridge across the seam.
 concat(rounded(T,U,R),[[0,U-R+R*sqrt(1+roof_slope*roof_slope)+roof_slope*(T-R)]]);
module axis(){multmatrix([[0,0,1,0],[1,0,0,0],[0,1,0,0],[0,0,0,1]])children();}
module s2(x,delta){translate([0,0,x])linear_extrude(e)hull()for(v=bore(delta))translate(v)square(.00042,center=true);}
module jacket2(){hull() for(v=rounded(jacket_h/2,jacket_w/2,jacket_corner))translate(v)square(.00042,center=true);}
module zone(a,b,n,p){translate([0,0,a])linear_extrude(b-a)polygon(contour(p,n));}
module go(){axis()difference(){
 union(){
  zone(inner_end,outer_shoulder+e,0,0);
  // Thin upper internal lip. Small radiused/chamfered axial toe via narrow steps
  // is intentionally omitted: two straight lands and the rolled bore do the work.
  zone(inner_shoulder-1.02,inner_shoulder,0,inner_lip);
  zone(outer_shoulder,outer_end,outer_lip,outer_lip);
 }
 union(){
  hull(){s2(inner_end-e,flare);s2(inner_end+.24,0);}
  hull(){s2(inner_end+.23,0);s2(outer_end-.25,0);}
  hull(){s2(outer_end-.26,0);s2(outer_end+e,flare);}
  translate([-slit/2,2.0,inner_end-.1])cube([slit,8,outer_end-inner_end+.2]);
 }
}}
module in_world(){translate([0,center_y,center_z])rotate([90,0,0])children();}
assert(jacket_w>=jacket_h && jacket_corner>0 && jacket_corner<=jacket_h/2);
assert(bore_w>=bore_h && bore_w<=neck_w-.82 && bore_h<=neck_h-.83,"A larger jacket leaves too little wall in this unchanged aperture; do not squeeze it.");
assert(jacket_corner>=jacket_h/2-.32,"Corner profile too square for this fixed capsule; recheck with measured profile and mesh audit.");
assert(slit>=1.05 && slit<=1.65 && inner_shoulder<hood_wall_in && outer_shoulder>wall_out);
