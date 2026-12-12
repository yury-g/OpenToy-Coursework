// Saddle R4. Coordinates in mm. Hinge Z is the real U1 build axis.
use <../../revisions/r2-folding/cad/folding_deck.scad>
use <../../revisions/r3-stand/cad/stand_deck.scad>
$fn=56;
part="base";
gap=0.45;
module box(x,y,z,w,d,h,r=1) {
    translate([x,y,z]) linear_extrude(height=h)
        offset(r=r) square([w-2*r,d-2*r],center=true);
}
module foot() {difference(){ hinge_base_body(gap,""); translate([0,-13.8,21.6])linear_extrude(height=1) text("S4",size=3.4,halign="center",valign="center");}}
module moving(side=1) {
    // Reuse the provenanced R2 conical bearing, retire its lid bore.
    union(){
        intersection(){ hinge_lid_body(0,gap); translate([-10,-10,-1])cube([24,20,25]); }
        box(17.45,0,0,9.3,6,22,0.6);
        // 25.3 mm mouth and two spreading cheeks. The foot seats at u=25.
        box(23.2,0,0,3.6,29.8,22,0.8);
        for(s=[-1,1]) box(29,s*13.95,0,14,2.6,22,0.8);
        // Side fences locate the outer ends without bearing on the glass.
        translate([0,0,side>0 ? 0 : 19.8])
          box(31,0,0,11,27.6,2.2,0.85);
    }
}
module control(x,y,w,d,hx,hy,pilot) {
    translate([x,y,0]){
        for(s=[-1,1]){
            // Two short guides, with ends open for Qwiic cable access.
            if(w>40) for(t=[-1,1]) box(s*(w/2+1.42),t*9,1.3,2.04,5,7.8,0.7);
            else box(s*(w/2+1.42),0,1.3,2.04,d-8,7.8,0.7);
            for(t=[-1,1]) {
                translate([s*hx,t*hy,1.3])difference(){
                    cylinder(h=5.1,d1=7.2,d2=5.6);
                    translate([0,0,-0.5]) cylinder(h=6,d=pilot);
                }
            }
        }
    }
}
module deck(){
    difference(){
        union(){
            difference(){
                box(0,86,0,238,172,12,15);
                box(0,86,1.6,234.4,168.4,18,13.2);
                box(0,172,3.5,117,10,12,2);
            }
            for(x=[-37,18,73])control(x,85,25.36,41,8,16,2.75);
            control(18,31,50.8,22.86,22.86,8.89,2.2);
            for(s=[-1,1]){
                // Hollow gusseted pedestals with 0.35 mm flange side allowance.
                translate([s*93.8,0,0]){
                    difference(){
                        box(0,153.5,1.2,27,33,45,3);
                        box(0,156,40,22.7,32.8,10,0.8);
                        translate([0,144.2,33.5])cylinder(d=2.75,h=8);
                    }
                }
                box(s*97.5,29,1,8,17,43.8,3);
                box(s*97.5,82,1.1,2,106,3,0.6);
            }
            for(y=[57,116])box(15,y,1.1,182,2,3,0.6);
            translate([0,137,1.5])linear_extrude(height=0.7)text("SADDLE  R4",size=5,halign="center");
        }
        for(s=[-1,1]){
            // Arched pedestal window supported by 45 degree roof and side posts.
            translate([s*93.8,171,0]) rotate([90,0,0]) linear_extrude(height=36)
                polygon([[-10.8,-1],[10.8,-1],[10.8,20],[0,30.8],[-10.8,20]]);

            box(s*97.5,29,-1,4.4,13,43,1.9);
        }
        // Large open underside for wire ties and lightening. Keep perimeter web.
        for (x=[-37,18,73]) box(x,85,-1,18,22,5,4);
        box(-41,33,-1,55,34,5,7);
        box(67,33,-1,34,34,5,7);
        box(18,31,-1,35,14,5,4);
        box(-86,65,-1,22,44,5,4);
        for(x=[-105,-70,-35,0,35,70,105])box(x,10,-1,28,7,5,3);
        for(x=[-107,107])box(x,87,-1,12,74,5,4);
        for(x=[-58,-30,30,58])box(x,132,-1,23,19,5,5);
        for (x=[-9.5,45.5])box(x,85,-1,21,46,5,6);
        for (x=[-50,-22,6,34,62])box(x,156,-1,21,15,6,4);
        for(x=[-105,-67])for(y=[43,79])box(x,y,-1,4,13,5,1.5);
    }
}
if(part=="base")deck();
if(part=="fixed")foot();
if(part=="leaf")moving(1);
if(part=="left") {foot();rotate(98)moving(-1);}
if(part=="right") {foot();rotate(98)moving(1);}
if(part=="leafL") moving(-1);
if(part=="board") ref_abx00107_pcb_local();
if(part=="knob") ref_abx00107_cap_local();
if(part=="shaft") ref_abx00107_shaft_local();
if(part=="reserve"){ref_com15168_pcb_local();translate([0,-12.7,11.6])cylinder(d1=22,d2=46,h=22);}
