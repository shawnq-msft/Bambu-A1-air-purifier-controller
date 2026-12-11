// C3 R11.3. World mm: +Y USB / insertion from outside; +Z control face; +X AC.
// The printed USB insertion interface is ONLY for the disconnected HW675 dummy.
use <r11_2_hood_source.scad>
part="assembly"; // [assembly,assembly_off,hood,usb_L_cap_DUMMY_TPU,cap_world,cap_compressed,cap_leaf_world,collar_W,collar_E]
$fn=72;
X=14.135267; NX=14.100; F=2.0014; Y0=5.08; Y1=6.28;
Z=6.40; TOP=9.24; BASE=8.20; TIP=F-2.20;
// The narrow parallel walls preserve both LED lands. One smooth widening near
// the edge clears the existing 11.4 mm cable body without adding shoulders.
function smooth(t)=t*t*(3-2*t);
function flank(w,k,ya,yb)=[for(i=[0:24]) let(t=i/24) [w+(k-w)*smooth(t),ya+(yb-ya)*t]];
module rounded_u(w,k,r,yback,ya,yb,yend){
 right=concat([for(i=[0:12])let(a=-90+90*i/12)[w-r+r*cos(a),yback+r+r*sin(a)]],flank(w,k,ya,yb),[[k,yend]]);
 polygon(concat(right,[for(i=[len(right)-1:-1:0])[-right[i][0],right[i][1]]]));
}
module notch(){
 // Top sill below cable gauge, never a cap holder. Lower edge of the cutter
 // is uniform; below the notch is the original +Y wall.
 translate([NX,0,3.33])linear_extrude(4.52)rounded_u(4.62,5.95,.58,-6.03,-1.42,2.21,5.45);
}
module hood_r113(){difference(){
 union(){skin();/* R11.10: no printed encoder washer under skin */oled_frame();for(p=[[-5.43,-21.45],[-5.43,-3.55],[48.23,-21.45],[48.23,-3.55]])hood_boss(p);}
 oled_optic_cutter();
 for(p=[[8.156,-2.781],[19.866,-2.599]])zc(p,5.38,7.70,1.45);
 ec_cuts();
 translate([-.60,-11.43,.61])linear_extrude(7.11)rr(7.78,12.80,.50); // inherited J1 relief
 notch();
 ac_key(-1.565,1.95,.16);ac_open(-4.00);
}}
module leaves(){
 // Two flat leaves, no snap arms, feet, tabs or skirt step. A small top and
 // lower overlap masks the notch without touching or engaging the hood.
 translate([NX,0,BASE])linear_extrude(TOP-BASE)rounded_u(4.70,6.16,.60,-6.19,-1.42,2.21,Y1);
 translate([NX-6.16,Y0,3.08])cube([12.32,Y1-Y0,TOP-3.08]);
}
module pill(w,h,a,b){translate([X,b,Z])rotate([90,0,0])linear_extrude(b-a)hull()
 for(s=[-1,1])translate([s*(w-h)/2,0])circle(d=h);
}
module soft_plug(compressed=false){difference(){
 union(){
  // Shoulder bears against the dummy's metal face at Y=F. The hollow backing
  // merely spans the fixed recess; it is entirely behind the flat front leaf.
  pill(9.10,3.48,F,Y0+.16);
  hull(){pill(7.94,2.30,TIP,TIP+.04);
    pill(compressed?8.15:8.48,compressed?2.46:2.49,TIP+.48,TIP+.54);}
  pill(compressed?8.15:8.48,compressed?2.46:2.49,TIP+.50,F+.12);
 }
 pill(6.86,1.56,TIP-.03,Y0+.20); // open tongue/contacts relief, not a solid pin
}}
module cap(compressed=false){union(){leaves();soft_plug(compressed);}}
if(part=="hood")face_pose()hood_r113();
if(part=="usb_L_cap_DUMMY_TPU")translate([0,0,Y1])rotate([-90,0,0])cap();
if(part=="cap_world")cap();
if(part=="cap_compressed")cap(true);
if(part=="cap_leaf_world")leaves();
if(part=="collar_W"||part=="collar_E")translate([0,0,4.30])collar(part=="collar_W");
if(part=="assembly"||part=="assembly_off"){
 color("#285e73"){hood_r113();collar(true);collar(false);}
 if(part=="assembly")color("#f1c72c")cap();
}
