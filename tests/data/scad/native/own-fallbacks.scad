// A shim under a name of its own choosing.
//
// Nothing about the substitution depends on what this file is called, so this
// carries the same waiver and the same definitions as the shipped one under a
// different filename and from a different directory. If the dispatch ever goes
// back to recognising a definition by where it was written, the model that
// includes this stops tagging and renamed-fallbacks fails.

__native_fallbacks__ = ["dim", "part"];

module dim(label, value, from = undef, to = undef, units = undef) {
    echo(str("dim: ", label, " = ", value));
}

module part(name) { children(); }
