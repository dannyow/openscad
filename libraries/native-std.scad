// native-std.scad -- pure-OpenSCAD fallbacks for native's authoring extensions.
//
// Include this and a model that calls part() renders anywhere. On a stock
// OpenSCAD the definition below is what runs, and part() is a passthrough that
// costs nothing and means nothing. On a binary with part tagging built in, the
// definition is recognised and the builtin stands in for it, so the same
// source yields one named object per part -- see --parts list and the
// multi-object 3MF export.
//
// Include this file rather than relying on part() being there. A model that
// calls part() without it renders on a native binary and quietly loses that
// geometry on a stock one: OpenSCAD prints "Ignoring unknown module 'part'",
// drops the whole subtree, and exits 0. A green exit code and a mesh with a
// piece missing is exactly the failure this file exists to prevent.
//
// Keep the parameter name exactly as it is, and keep the definition in a file
// called native-std.scad: the substitution is gated on both, so renaming
// either quietly turns the tagging back off. Nothing outside this file is
// affected -- a part() of your own, defined in your own model, keeps its body
// and runs it.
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
