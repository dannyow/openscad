// The reference mesh for the inertness test: the model as it would be written
// without any native annotation at all.
//
// Its counterpart native/tagged/inert.scad is the same model with dim() and
// part() added, and shares this file's expected output -- so the tests fail
// the moment an annotation starts changing the mesh it annotates.

difference() {
    union() {
        cube([20, 12, 4], center = true);
        translate([0, 0, 4]) cube([8, 8, 4], center = true);
    }
    translate([0, 0, -1]) cylinder(h = 10, r = 2, $fn = 16);
}
