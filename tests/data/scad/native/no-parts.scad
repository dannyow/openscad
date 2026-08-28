// The same shape with nothing tagged. --parts list has to answer with an
// empty list here, not with a name invented for the untagged geometry.

include <native-std.scad>

color("white") cube([20, 12, 4], center = true);

color("black") translate([0, 0, 4]) cylinder(h = 6, r = 2, $fn = 16);
