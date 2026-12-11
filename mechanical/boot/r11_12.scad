// C3 R11.12 | unpowered mechanical prototype ONLY. mm. +X exits housing.
include <reference/reference/r11_5_frozen.inc.scad>
part="print"; // [print,installed,dummy]
root=50.83; start=52.45; span=2.70; pitch=3.85; turns=6;
finish=start+(turns-1)*pitch+span;
wall=1.00; gauge_pad=.0006; gap=.70; spine_half=2.65;
// Local [u,v] = [short cable dimension, long]. Clamping planes are 0.6u+0.8v=D.
// A capsule with straight-spine half length a has exact support r + a*abs(n_v).
u0=jacket_h/2+clearance+gauge_pad; v0=jacket_w/2+clearance+gauge_pad;
a=(jacket_w-jacket_h)/2; nu=.60; nv=.80; d0=u0+nv*a;
function section2(t)=let(u=u0+t,v=v0+t,d=d0+t, k=(d-nv*v)/nu, h=(d-nu*u)/nv)
   [[-k,-v],[k,-v],[u,-h],[u,h],[k,v],[-k,v],[-u,h],[-u,-h]];
module stamp(x,pts){translate([0,0,x])linear_extrude(e)polygon(pts);}
module prism(a,b,pts){translate([0,0,a])linear_extrude(b-a)polygon(pts);}
module legacy_slit(x,edge){stamp(x,[[-edge/2,1.99],[edge/2,1.99],[edge/2,4.04],
 [edge/2+.04,4.16],[edge/2+.04,9],[-edge/2-.04,9],[-edge/2-.04,4.16],[-edge/2,4.04]]);}
module new_slit(x){stamp(x,[[-gap/2,1.99],[gap/2,1.99],[gap/2,9],[-gap/2,9]]);}
module shape(){difference(){
 union(){
  zone(inner_end,outer_shoulder+e,0,0);
  zone(inner_shoulder-1.02,inner_shoulder,0,inner_lip);
  zone(outer_shoulder,outer_end,outer_lip,outer_lip);
  hull(){stamp(root,contour(outer_lip,outer_lip));stamp(start-e,section2(wall));}
  for(i=[0:turns-1])let(x=start+i*pitch)prism(x-(i==0?e:0),x+span,section2(wall));
  // Ring-gap backbone uses only the central lower part of the existing annulus.
  // Milling the same lumen AFTER union keeps identical wall normals at every ring.
  intersection(){
   prism(start-e,finish,section2(wall));
   translate([-spine_half,-12,start-1])cube([2*spine_half,9.9,finish-start+2]);
  }
 }
 union(){
  hull(){s2(inner_end-e,flare);s2(inner_end+.24,0);}
  hull(){s2(inner_end+.23,0);s2(root,0);}
  hull(){s2(root,0);stamp(start-e,section2(0));}
  // Keep the exact locating outside. Compensate only the old inscribed bore's
  // chordal deficit: circumscribed capsule with 0.15 mm true radial free space.
  // Maximum extra radius 0.00044 mm over the ideal 0.15 mm clearance capsule.
  translate([0,0,inner_end-e])linear_extrude(start-inner_end+e)
   hull()for(v=[-a,a])translate([0,v])circle(r=(jacket_h/2+clearance+.00004)/cos(180/160),$fn=160);
  prism(start-e,finish+e,section2(0));
  hull(){legacy_slit(inner_end-.03,.70);legacy_slit(inner_end+.24,.62);}
  hull(){legacy_slit(inner_end+.23,.62);legacy_slit(root,.62);}
  hull(){legacy_slit(root,.62);new_slit(start-e);}
  translate([-gap/2,1.99,start-e])cube([gap,10,finish-start+2*e]);
 }
}}
module assembly_local(){axis()shape();}
module long_dummy(){axis()translate([0,0,45.8])linear_extrude(finish+8-45.8)jacket2();}
assert(pitch-span>1 && root>outer_shoulder && root<outer_end && outer_end<start-e);
assert((d0-nv*v0)/nu>gap/2);
if(part=="print") translate([-inner_end,0,v0+wall]) assembly_local();
if(part=="installed") in_world()assembly_local();
if(part=="dummy") in_world()long_dummy();
