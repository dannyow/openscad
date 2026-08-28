// The same model as native/plain/inert.scad, annotated.
//
// Every dim() and part() here has to leave the exported mesh untouched: the
// two files share one expected output, so any geometry a tag leaves behind
// shows up as a failing diff rather than as a surprise in somebody's slicer.
//
// The tags sit on whole operands of the difference(), never on a run of
// children inside one -- that is the rule native-std.scad documents, and it
// is what keeps a stock binary's fallback agreeing with this one.

include <native-std.scad>

dim("plate width", 20, from = [-10, 0, -2], to = [10, 0, -2], units = "mm");

difference() {
    part("body") union() {
        cube([20, 12, 4], center = true);
        translate([0, 0, 4]) {
            dim("boss height", 4, from = [0, 0, -2], to = [0, 0, 2], units = "mm");
            cube([8, 8, 4], center = true);
        }
    }
    part("bore") translate([0, 0, -1]) cylinder(h = 10, r = 2, $fn = 16);
}
