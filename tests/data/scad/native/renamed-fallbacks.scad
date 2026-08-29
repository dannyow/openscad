// The waiver works from a file with any name.
//
// Same shape as parts.scad, but the fallbacks come from own-fallbacks.scad
// rather than the shipped library. A pass says the builtin ran -- the names
// below are on stdout -- and therefore that the declaration is what switched
// the channel, not the filename it was written in.

include <own-fallbacks.scad>

part("bracket") cube([10, 10, 4]);

part("pin") translate([20, 0, 0]) cylinder(h = 8, r = 2, $fn = 16);
