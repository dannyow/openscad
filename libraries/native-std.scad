// native-std.scad -- pure-OpenSCAD fallbacks for the authoring extensions.
//
// Include this and a model that calls dim() or part() renders anywhere. On a
// stock OpenSCAD the definitions below are what runs: dim() degrades to the
// echo("dim: ...") convention, and part() is a passthrough that costs nothing
// and means nothing. On a binary that implements them natively, the
// declaration below waives these definitions and the builtins run instead, so
// the same source yields structured records with anchors resolved into export
// coordinates and one named object per part -- see --export-meta and --parts.
//
// Include this file rather than relying on the builtins being there. A model
// that calls part() without it renders on a binary that has part() and quietly
// loses that geometry on one that does not: OpenSCAD prints "Ignoring unknown
// module 'part'", drops the whole subtree, and exits 0. A green exit code and a
// mesh with a piece missing is exactly the failure this file exists to prevent.

// The waiver. It says: the modules defined below are portability fallbacks, so
// a binary that implements any of these names natively should use its own and
// leave mine unbound.
//
// It speaks only for the definitions in this scope. A part() of your own, in
// your own model, is untouched -- it keeps its body and runs it, on every
// binary. Nothing here reserves a name.
//
// On a stock OpenSCAD this is an unused variable and does nothing at all. A
// name listed here that a binary does not implement is simply ignored, so this
// list may safely name channels an older binary has never heard of.
__native_fallbacks__ = ["dim", "part"];

// Keep each parameter list accepting the same call the builtin accepts.
// Nothing is gated on it -- the waiver above is what switches the channel, and
// renaming a parameter no longer turns it off silently -- but a fallback that
// will not accept the call the model writes breaks the stock render, which is
// the whole reason this file exists.

module dim(label, value, from = undef, to = undef, units = undef) {
    echo(str("dim: ", label, " = ", value,
             is_undef(units) ? "" : str(" ", units),
             is_undef(from) || is_undef(to) ? "" : str(" | ", from, " -> ", to)));
}

module part(name) { children(); }

// One thing the fallbacks cannot reproduce: a plain-OpenSCAD module always
// leaves a node behind, empty though it is.
//
// For dim(), that means a dim() call written as a child of intersection()
// empties the intersection on a stock binary. Write it outside the
// intersection and both binaries agree.
//
// For part(), it means a stock binary groups the children, and a group of
// several children handed to difference() or intersection() is one operand
// where the untagged source had several. The union is the same solid either
// way, but the booleans run in a different order and the mesh comes out
// written differently. Tag whole operands, not runs of children, and the two
// binaries agree.
//
// The builtins leave no node at all and are safe anywhere.
