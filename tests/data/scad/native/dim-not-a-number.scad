// A dimension whose value is not a number.
//
// The record is still worth keeping -- the label and the source line say where
// the mistake is -- but the value has to go out as null. Zero would be a
// number a studio would happily draw, and a wrong measurement drawn
// confidently is worse than no measurement at all.

include <native-std.scad>

dim("width", "twenty");

dim("height", 6, units = "mm");

// Some geometry, so this is an export like any other and the metadata is
// written on the ordinary path rather than on the empty-model bail-out.
cube([20, 12, 6], center = true);
