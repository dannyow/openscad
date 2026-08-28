// Two parts that are exact complements of one another across a shared
// boundary, the way a model splits itself into filament colours.
//
//   outer   a 10 mm cube with a 6 x 6 column cut clean through it
//   inner   that column
//
// Together they are the cube again, and the surface between them is the
// column's four sides: 4 x 6 x 10 = 240 mm2. Its ends are not contact -- they
// lie on the cube's own top and bottom, exposed on both parts.
//
// This is the case an intersection cannot answer by volume alone. Coordinates
// the two parts reached by different arithmetic leave a shell with faces but
// no thickness, whose volume comes back as float noise and can be negative,
// so the answer has to come from the shell being there at all. The reference
// miniature's white and black plates are this shape, at 2312 faces.

include <native-std.scad>

module block() cube([10, 10, 10]);
module column() translate([2, 2, -1]) cube([6, 6, 12]);

part("outer") difference() { block(); column(); }

part("inner") intersection() { block(); column(); }
