// Two parts held apart by a gap that is the design, not an accident.
//
//   fixed     z in [ 0, 10]
//   floating  z in [10.5, 20.5]
//
// 0.5 mm between them: the clearance a print-in-place mechanism runs on, and
// the reason "clear" has to be its own answer rather than "not overlapping".
// The pair shares no volume, exactly like a pair in contact does, and only the
// distance tells the two apart -- so this pins the distance.

include <native-std.scad>

part("fixed") cube([10, 10, 10]);

part("floating") translate([0, 0, 10.5]) cube([10, 10, 10]);
