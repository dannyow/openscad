// native-std.scad -- pure-OpenSCAD fallbacks for native's authoring extensions.
//
// Include this and a model that calls part() renders anywhere. On a stock
// OpenSCAD the definition below is what runs, and part() is a passthrough that
// costs nothing and means nothing. On a binary with part tagging built in, the
// definition is recognised and the builtin stands in for it, so the same
// source yields one named object per part -- see --parts list and the
// multi-object 3MF export.
//
// Keep the parameter name exactly as it is: the substitution matches on it, so
// renaming it quietly turns the tagging back off. The match runs the other way
// too -- any module part(name) is taken for this one, so if you have a part()
// of your own that does something, give it another name before running it
// through this binary.
//
// One thing the fallback cannot reproduce: a plain-OpenSCAD module always
// leaves a node behind, so on a stock binary part() groups its children, and a
// group of several children handed to difference() or intersection() is one
// operand where the untagged source had several. The union is the same solid
// either way, but the booleans run in a different order and the mesh comes out
// written differently. The builtin leaves no node at all, so a tagged model
// exports the identical mesh. Tag whole operands, not parts of them, and the
// two binaries agree.

module part(name) { children(); }
