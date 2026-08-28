// Three parts whose pairwise overlaps are known by hand, so the numbers this
// model produces can be checked rather than merely compared with themselves.
//
//   left      x in [ 0, 10]
//   right     x in [ 8, 18]   -- overlaps left over x in [8, 10]
//   abutting  x in [18, 28]   -- shares the plane x = 18 with right, and
//                                nothing at all with left
//
// All three are 10 mm square in y and z, so:
//
//   left / right      2 x 10 x 10 = 200 mm3, and a clash
//   left / abutting   disjoint,   0 mm3, not a clash
//   right / abutting  a shared face with no thickness: 0 mm3, and NOT a
//                     clash. That pair is the reason the threshold exists --
//                     two solids that touch are the normal state of an
//                     assembly, and reporting them as interference would make
//                     the channel useless.

include <native-std.scad>

part("left") cube([10, 10, 10]);

part("right") translate([8, 0, 0]) cube([10, 10, 10]);

part("abutting") translate([18, 0, 0]) cube([10, 10, 10]);
