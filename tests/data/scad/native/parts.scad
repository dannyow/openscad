// A two-part assembly, used both to ask a model for its parts and to check
// that a 3MF export carries one named object per part.
//
// The shim is included the way a real model includes it: that also makes this
// a test of the guarded dispatch, because the builtin has to be the thing that
// runs here. If native-std.scad's fallback ever shadowed it again, part()
// would go back to being a bare passthrough -- no names to list, and one fused
// object in the 3MF instead of two.

include <native-std.scad>

part("shell") color("white") cube([20, 12, 4], center = true);

part("pin") color("black") translate([0, 0, 4]) cylinder(h = 6, r = 2, $fn = 16);
