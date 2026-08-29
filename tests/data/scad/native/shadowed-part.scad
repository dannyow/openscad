// Somebody's own part(), and a request for the channel it displaces.
//
// No waiver here: this module is not a portability fallback, it is a module
// that happens to be called part(), and it keeps its body on every binary.
// Asking for --parts anyway is a contradiction between the request and the
// source, and the warning in the golden is the whole point -- an empty list
// beside a zero exit code is the failure these channels exist to remove.
//
// Without --parts this file is unremarkable and says nothing, which is the
// other half of the rule: the name is theirs until they ask for the channel.

module part(name) { translate([0, 0, 1]) children(); }

part("mine") cube([5, 5, 5]);
