// C3 R11.8 optional one-piece lower. OpenSCAD 2021.01; units mm.
// R11.7 straight print pose unchanged. R11.7 front is not rebuilt.
// Match the pre-split R11.7 native core except both bore cutters are replaced
// by one constant profile. No lip, spring, rigid preload or new split.
// The frozen R11.7 outer, bevel, holes and AC cutter helpers below are
// retained verbatim in this standalone edit; no external include is needed.
$fn=72;
x0=-7.86; x1=50.58; y0=-27.12; y1=4.98; corner=1.50;
ac_y=-11.295; ac_w=8.60; ac_h=5.00; ac_in=46.90; ac_out=56;
module b(a,c,d,f,z,t){translate([a,d,z])cube([c-a,f-d,t-z]);}
module at(p,z) {translate([p[0],p[1],z])children();}
module evo(z,t){translate([0,0,z])linear_extrude(t-z)children();}
module rr(w,h,r){offset(r=r) square([w-2*r,h-2*r],center=true);}
module outer(o=0){translate([(x1+x0)/2,(y1+y0)/2])rr(x1-x0-2*o,y1-y0-2*o,corner-o);}
module zc(p,z,t,d){at(p,z)cylinder(d=d,h=t-z);}
module ac_profile(z){translate([ac_in,ac_y,z])rotate([90,0,90])linear_extrude(ac_out-ac_in)hull()
 for(s=[-1,1])translate([s*(ac_w-ac_h)/2,0])circle(d=ac_h);}
module ac_open(d){hull(){ac_profile(ac_z);ac_profile(ac_z+d);}}
module ac_key(z,t,clear=0){b(ac_in-clear,ac_out,ac_y-5.38-clear,ac_y+5.38+clear,z,t);}
module bevel(z,c,top=true){hull(){
 if(top){evo(z-c-e,z-c)outer();evo(z-e,z)outer(c);}
 else{evo(z,z+e)outer(c);evo(z+c,z+c+e)outer();}
}}
// Convex hull vertices of the actual three M2a reference PSU STL-equivalent
// mesh projections; mm in the assembled datum. offset() rounds outward only.
// Select 0.10, 0.125 or 0.15 mm per side outside the three-pose hull.
// A single fixed-pose contour would require measurements from the real unit.
psu_allowance=0.15;
assert(psu_allowance>=.10 && psu_allowance<=.15);
module r118_bore() {
    offset(r=psu_allowance) polygon([
        [45.007500,-25.788993],[-2.507500,-25.788993],
        [-2.750000,-25.590000],[-2.990833,-25.388993],
        [-2.749167,3.610000],[45.249167,3.610000],
        [45.490833,-25.388993],[45.250000,-25.590000]]);
}
floor=-4.30; seam=-1.55; rear_chamfer=.60; ac_z=1.95; e=.015;
fast=[[-5.43,-21.45],[-5.43,-3.55],[48.23,-21.45],[48.23,-3.55]];
head_seat=-2.85; recess_d=3.65; clear_d=2.25;
translate([0,0,-floor]) difference() {
    union() {
        evo(floor+rear_chamfer,seam) outer();
        bevel(floor,rear_chamfer,false);
        intersection() { evo(seam-e,ac_z) outer(); ac_key(seam-.1,ac_z+.1); }
    }
    evo(floor-.1,ac_z+.1) r118_bore();
    ac_open(3.70);
    for(p=fast) {
        zc(p,floor-e,head_seat,recess_d);
        zc(p,head_seat-e,seam+e,clear_d);
    }
}
