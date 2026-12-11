// C3 R11.1 — disconnected mechanical evaluation only. Units mm, M2a/M3 world frame.
// +X AC; +Y USB; +Z outward; brown board top Z=0.
part="assembly"; // [assembly,assembly_off,hood,collar_W,collar_E,usb_dust_cap,ec_flat_coupon,usb_guide_coupon,cap_release_proxy]
$fn=72;
e=.015;
x0=-7.86; x1=50.58; y0=-27.12; y1=4.98; corner=1.50;
wall=1.20; floor=-4.30; seam=-1.55;
// OLED and EC underside are independently referenced, not shifted old geometry.
face_oled=7.60; glass_top=6.05; glass_gap=.33; oled_lip_z=glass_top+glass_gap;
ec_top=5.05; ec_gap=.19; ec_seat=ec_top+ec_gap;
front_chamfer=.70; rear_chamfer=.60;
ec=[33.02,-15.24]; ec_bore=7.80;
// Flat encoder face, unchanged local underside and axial bore. No recessed seat.
ec_back_od=14.55;
leds=[[8.156,-2.781],[19.866,-2.599]]; led_d=1.45;
ap=[7.775,20.00,-18.44,-10.43]; // +0.066/+0.070/+0.086 mm nominal overlap at three glass edges (no bearing)
frame=[6.50,21.28,-19.73,-6.24];
// Glass pocket and nominal capture margin. Keep +Y room for FPC below ring.
pocket=[7.44,20.34,-18.80,-7.17];
// Candidate flat-underhead/pan-head pointed wood screw model. Measure actual lot, do not substitute M2 machine screws.
fast=[[-5.43,-21.45],[-5.43,-3.55],[48.23,-21.45],[48.23,-3.55]];
head_d=3.35; head_h=1.20; under_head=4.00; point_L=.65;
clear_d=2.25; recess_d=3.65; pilot_d=1.50; boss_d=4.52;
head_seat=-2.85; tip=head_seat+under_head; pilot_end=tip+.25; boss_top=pilot_end+.85;
// Registered M2a PSU yaw hypotheses; no rigid contact or PCB/PSU modification.
psu_L=48; psu_W=29; psu_clear=.32; psu_poses=[[1.8,1.8],[2,1.6],[1.6,2]];
ac_y=-11.295; ac_z=1.95; ac_w=8.60; ac_h=5.00; ac_in=46.90; ac_out=56;
// USB geometry below is nominal M3 proxy, not a receptacle or commercial dust-plug spec.
ux=14.135; usb_mouth=2.001;
// Mount and imported hardware datum remains R11/M3. +Y is pull/release.
bevel_d=.76; bevel_z=face_oled-bevel_d;
rail_in=6.03; rail_out=7.66; rail_relief=8.14;
stop_y=y1; cap_tip=1.48; arm_z0=6.26; arm_z1=7.08;

module b(a,c,d,f,z,t){translate([a,d,z])cube([c-a,f-d,t-z]);}
module range(v,z,t){b(v[0],v[1],v[2],v[3],z,t);}
module at(p,z) {translate([p[0],p[1],z])children();}
module evo(z,t){translate([0,0,z])linear_extrude(t-z)children();}
module rr(w,h,r){offset(r=r) square([w-2*r,h-2*r],center=true);}
module outer(o=0){translate([(x1+x0)/2,(y1+y0)/2])rr(x1-x0-2*o,y1-y0-2*o,corner-o);}
module xz(q,yfrom,yto){translate([0,yto,0])rotate([90,0,0])linear_extrude(yto-yfrom)polygon(q);}
module zc(p,z,t,d){at(p,z)cylinder(d=d,h=t-z);}
// No rigid overlap with PSU yaw limits during either half's lateral travel.
module psu_bore(){translate([21.25,-11.0895])rr(49.122,30.039,.18);}
module ac_profile(z){translate([ac_in,ac_y,z])rotate([90,0,90])linear_extrude(ac_out-ac_in)hull()
 for(s=[-1,1])translate([s*(ac_w-ac_h)/2,0])circle(d=ac_h);}
module ac_open(d){hull(){ac_profile(ac_z);ac_profile(ac_z+d);}}
module ac_key(z,t,clear=0){b(ac_in-clear,ac_out,ac_y-5.38-clear,ac_y+5.38+clear,z,t);}
// Same arc centres at each Z: 45 degrees along sides AND rounded corners.
module bevel(z,c,top=true){hull(){
  if(top){evo(z-c-e,z-c)outer();evo(z-e,z)outer(c);}
  else{evo(z,z+e)outer(c);evo(z+c,z+c+e)outer();}
}}
module skin(){difference(){union(){evo(seam,face_oled-front_chamfer)outer();bevel(face_oled,front_chamfer);}
 evo(seam-e,face_oled-1.03)outer(wall);
 // Lower only the keyed-in encoder annulus underside; no broad EC step.
}}
module ec_annulus_blank(){zc(ec,ec_seat,face_oled-.20,ec_back_od);}
module ec_cuts(){zc(ec,ec_seat-.22,face_oled+.1,ec_bore);}
module oled_frame(){difference(){range(frame,5.98,face_oled-.90);range(pocket,5.90,oled_lip_z);range(ap,oled_lip_z-e,face_oled+.1);
 // Independent raised underside over FPC; does not open the upper closed frame loop.
 b(9.81,18.26,-7.46,-6.17,5.85,6.16);}}
module hood_boss(p){difference(){intersection(){zc(p,seam,boss_top,boss_d);
  b(p[0]<0?x0:46.88,p[0]<0?-4.03:x1,y0,y1,seam-e,boss_top+e);}
  zc(p,seam-e,pilot_end,pilot_d);
  at(p,seam-e)cylinder(d1=pilot_d+.27,d2=pilot_d,h=.25);}}
module hood(){difference(){union(){skin(); ec_annulus_blank(); oled_frame(); usb_guide_blanks(); for(p=fast)hood_boss(p);}
  oled_optic_cutter();
  for(p=leds)zc(p,5.38,face_oled+.1,led_d);
  ec_cuts();
  evo(.61,face_oled+.12)translate([-.60,-11.43])rr(7.78,12.80,.50); // J1/outside-left-guide; exterior tongue removed only here
  usb_face_cuts();
 ac_key(seam-e,ac_z,.16); ac_open(-4.00);
}}
module collar_core(){difference(){
 union(){evo(floor+rear_chamfer,seam)outer(); bevel(floor,rear_chamfer,false);
  intersection(){evo(seam-e,ac_z)outer(); ac_key(seam-.1,ac_z+.1);}}
 evo(floor-.1,-2.17)psu_bore(); // below top of PSU: wide non-clamping bore
 evo(-2.17,ac_z+.1)translate([21.25,-11.09])rr(47.08,27.87,.49); // returns above top can cover overhang
 ac_open(3.70);
 for(p=fast){zc(p,floor-e,head_seat,recess_d);zc(p,head_seat-e,seam+e,clear_d);}
}}
// Internal scarf seam under hood. Two halves can slide off opposing X ends without
// crossing the PCB or PSU. No flexure or projecting geometry.
module collar(west){intersection(){collar_core();
 z1=floor-.1;z2=ac_z+.15;a=26.2;g=.16;
 xz(west?[[x0-1,z1],[a-g/2,z1],[a+(z2-z1)*.52-g/2,z2],[x0-1,z2]]:
 [[a+g/2,z1],[x1+1,z1],[x1+1,z2],[a+(z2-z1)*.52+g/2,z2]],y0-1,y1+1);
}}
// Cut only above Z6.84, away from the R11 four-side support frame (Z<=6.70).
// The expanded corner follows both 45-degree faces; no vertical corner pillar.
module oled_optic_cutter(){
 range(ap,oled_lip_z-e,face_oled+.12);
 w=ap[1]-ap[0]; h=ap[3]-ap[2]; d=bevel_d+.12;
 translate([(ap[1]+ap[0])/2,(ap[3]+ap[2])/2,bevel_z])
  linear_extrude(height=d,scale=[1+2*d/w,1+2*d/h])square([w,h],center=true);
}
module side2(){for(s=[-1,1])translate([ux,0,0])mirror([s<0?1:0,0,0])children();}
module usb_guide_blanks(){
 // Pair of ribs on the INSIDE of the original roof, not a collar above it.
 side2() b(5.89,9.18,.63,4.72,5.19,7.30);
}
module guide_segment(x,z,ya,yb){
 // Triangular lower closure for face-down printing, slope 1:1 per side.
 xz([[rail_in,7.28],[x,7.28],[x,6.18],[x-.78,5.40],
     [rail_in+.78,5.40],[rail_in,6.18]],ya,yb);
}
module usb_face_cuts(){
 // ~0.25 mm radial on the CAD body; independently clear the inherited plug overmold.
 b(ux-4.72,ux+4.72,-5.82,2.35,4.51,face_oled+.12);
 b(ux-5.95,ux+5.95,2.30,y1+.22,3.35,face_oled+.12);
 side2(){
  guide_segment(rail_out,0,1.02,y1+.20);
  guide_segment(rail_relief,0,1.35,2.52);
 }
}
function flex(z,y,bend)=bend*min(1,max(0,(4.56-y)/2.00));
module cap_arm(bend){
 p=[[6.61,cap_tip],[7.40,cap_tip],[7.42,1.58],[7.97,2.02],
    [7.97,2.16],[7.41,2.43],[7.41,4.57],[7.41,5.10],[6.61,5.10],[6.61,4.57],[6.61,2.42]];
 evo(arm_z0,arm_z1) polygon([for(v=p)[v[0]-flex(0,v[1],bend),v[1]]]);
}
module dust_cap(bend=0){
 // A thin shadow plate only; no roof, skirt, insertion tip, or engagement with the metal port.
 hull(){b(ux-4.85,ux+4.85,stop_y,stop_y+.84,4.58,8.22);
        b(ux-4.57,ux+4.57,stop_y+1.15,stop_y+1.20,4.84,7.96);}
 side2(){
  b(4.73,8.79,stop_y,stop_y+.84,6.26,6.88); // plastic face stop / pull ears
  cap_arm(bend);
 }
}
module face_pose(){translate([0,0,face_oled])rotate([0,180,0])children();}
if(part=="hood")face_pose()hood();
if(part=="collar_W"||part=="collar_E")translate([0,0,-floor])collar(part=="collar_W");
if(part=="usb_dust_cap")translate([0,0,stop_y+1.20])rotate([-90,0,0])dust_cap();
if(part=="ec_flat_coupon")face_pose()intersection(){hood();zc(ec,ec_seat-.1,face_oled+.1,ec_back_od+2.0);}
if(part=="usb_guide_coupon")face_pose()intersection(){hood();b(ux-10.4,ux+10.4,-6.65,y1+.1,2.95,face_oled+.1);}
if(part=="cap_release_proxy")dust_cap(.40);
if(part=="assembly"||part=="assembly_off"){
 color("#285e73"){hood();collar(true);collar(false);}
 if(part=="assembly")color("#f1c72c")dust_cap();
}
