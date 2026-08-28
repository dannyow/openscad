// Somebody else's model, which happens to define modules called dim() and
// part() of its own.
//
// Both definitions are written with exactly the signature native-std.scad's
// fallbacks use, which is the worst case on purpose: the only thing telling
// them apart from the shim is the file they were defined in. If the guarded
// dispatch ever went back to matching on the shape of the definition, the
// builtins would stand in for these and the bodies below would never run --
// this model would silently stop doing what it says.
//
// The echoes are the whole assertion. They appear if and only if these
// definitions kept their bodies.

module dim(label, value, from = undef, to = undef, units = undef) {
    echo(str("user dim() ran: ", label, "=", value, " units=", units,
             " from=", from, " to=", to));
}

module part(name) {
    echo(str("user part() ran: ", name));
    children();
}

dim("width", 20, from = [0, 0, 0], to = [20, 0, 0], units = "mm");

part("shell") cube([20, 12, 4], center = true);
