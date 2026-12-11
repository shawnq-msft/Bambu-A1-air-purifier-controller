// R11.7 front: four additive 1:1 boss undersides. Print face-down as before.
// World Z=2.25 is the old horizontal leading face of each screw boss;
// blind pilot ends at world Z=1.40 (print Z=6.20), so its floor is left intact.
use <source/r11_3_reference.scad>
use <source/r11_2_hood_source.scad>
$fn=72;
axes=[[-5.43,-21.45],[-5.43,-3.55],[48.23,-21.45],[48.23,-3.55]];
module boss_ramp(p){
 west=p[0]<0;
 // Exact original clipped cylindrical plan. The bevel rises by 1 mm for each
 // mm inward from the root; 0.02 mm overlap links it to both wall and boss.
 xwall=west?-6.66:49.38; root=xwall+(west?-.02:.02);
 toe=west?-4.03:46.88; heel=west?-7.78:50.50;
 ztop=2.25; zroot=ztop+abs(toe-root);
 intersection(){
  translate([p[0],p[1],ztop-.02])cylinder(d=4.52,h=zroot-ztop+.04);
  xz([[heel,ztop-.02],[toe,ztop-.02],[toe,ztop],[root,zroot],[heel,zroot]],p[1]-3,p[1]+3);
 }
}
face_pose()union(){
 hood_r113();
 for(p=axes)boss_ramp(p);
}
