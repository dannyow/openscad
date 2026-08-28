// native-std.scad -- pure-OpenSCAD fallbacks for native's authoring extensions.
//
// Include this and a model that calls dim() renders anywhere. On a stock
// OpenSCAD the definitions below are what runs, and dim() degrades to the
// echo("dim: ...") convention the studio has always read. On a binary with the
// metadata channel built in, the definition is recognised and the builtin
// stands in for it, so the same source yields structured records with anchors
// resolved into export coordinates -- see --export-meta.
//
// Keep the parameter list exactly as it is: the substitution matches on it, so
// renaming a parameter quietly turns the channel back off.
//
// One thing the fallback cannot reproduce: a plain-OpenSCAD module always
// leaves a node behind, empty though it is, so on a stock binary a dim() call
// written as a child of intersection() empties the intersection. The builtin
// leaves no node at all and is safe anywhere. Write dim() outside the
// intersection and both binaries agree.

module dim(label, value, from = undef, to = undef, units = undef) {
    echo(str("dim: ", label, " = ", value,
             is_undef(units) ? "" : str(" ", units),
             is_undef(from) || is_undef(to) ? "" : str(" | ", from, " -> ", to)));
}
