// Three parts whose pairwise relations are known by hand, so the answers this
// model produces can be checked rather than merely compared with themselves.
// One pair of each kind, which is the point of the model: two of the three
// share exactly 0 mm3, and it is not the volume that tells those two apart.
//
//   left      x in [ 0, 10]
//   right     x in [ 8, 18]   -- overlaps left over x in [8, 10]
//   abutting  x in [18, 28]   -- shares the plane x = 18 with right, and
//                                nothing at all with left
//
// All three are 10 mm square in y and z, so:
//
//   left / right      overlap.  2 x 10 x 10 = 200 mm3
//   left / abutting   clear.    8 mm of air, from x = 10 to x = 18
//   right / abutting  contact.  A shared face, 10 x 10 = 100 mm2, and no
//                               volume at all. The backend snaps the two
//                               coincident faces and hands back an EMPTY
//                               intersection -- by volume, indistinguishable
//                               from the disjoint pair above. This is the pair
//                               no boolean can answer, and the reason the
//                               distance query is there.

include <native-std.scad>

part("left") cube([10, 10, 10]);

part("right") translate([8, 0, 0]) cube([10, 10, 10]);

part("abutting") translate([18, 0, 0]) cube([10, 10, 10]);
