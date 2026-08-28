// Measurements of every shape --export-meta has to be able to write: a bare
// label and value, a value carrying units, and an anchored measurement.
//
// The last one is the point of the file. Its anchors are written in the local
// frame of the translate() they sit inside, and have to come out resolved into
// root coordinates -- a studio drawing them over an exported mesh has no way
// to recover the transform stack, so the record must already be in the frame
// the mesh is in.

include <native-std.scad>

dim("count", 4);

dim("plate width", 20, units = "mm");

translate([100, 0, 0]) {
    rotate([0, 0, 90]) {
        dim("boss height", 6, from = [0, 0, 0], to = [0, 0, 6], units = "mm");
        dim("boss span", 4, from = [-2, 0, 0], to = [2, 0, 0], units = "mm");
    }
    cube([4, 4, 6]);
}
