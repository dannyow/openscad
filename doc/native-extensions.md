# Native extensions and the fallback waiver

This build adds four read-only channels on top of stock OpenSCAD:

| Flag | Answers |
|---|---|
| `--export-meta` | the `dim()` records: label, value, units, anchors in export coordinates, source location, per-phase timings |
| `--parts` | the `part()` names; with 3MF, one named object per part |
| `--export-metrics` | what the geometry backend measured, per part |
| `--export-clashes` | where two parts overlap, touch, or are clear of each other |

Two of them introduce language surface — the `dim()` and `part()` builtins —
and that is what this document is about.

## The rule the design answers to

**An extension must not change what a model means.** A `.scad` written against
this build has to render identically on a stock OpenSCAD, or the premise is
gone: a model nobody else can print is not a model.

That rule is why `dim()` and `part()` are observers. Neither contributes
geometry; `part()` tags a subtree and `dim()` records a measurement, and on
every export format but 3MF both are taken back out without a trace. The
regression suite pins this directly — `plain/inert.scad` and
`tagged/inert.scad` describe the same solid, one annotated and one not, and
they share a single expected export.

## Why a fallback is needed, and why it needs a waiver

The rule creates a problem in two steps.

**Step one.** On a stock OpenSCAD a call to `part()` is an unknown module.
OpenSCAD's response is the dangerous one: it prints `Ignoring unknown module
'part'`, drops the whole subtree, and **exits 0**. A green exit code beside a
mesh with a piece missing is precisely the failure these channels exist to
remove. So a model that calls `part()` must ship a plain-OpenSCAD definition of
it, and `libraries/native-std.scad` is that file.

**Step two.** A user module shadows a builtin. So the definition added to
survive stock OpenSCAD also overrides the builtin *here* — and including the
shim would quietly switch the feature off. Portability and no channel: the
worst of both.

The shim therefore says what it is:

```scad
__native_fallbacks__ = ["dim", "part"];

module dim(label, value, from = undef, to = undef, units = undef) { echo(...); }
module part(name) { children(); }
```

Every declared name this binary implements natively is left unbound, so calls
reach the builtin. The same source runs both places: stock uses the fallbacks,
this build uses the builtins.

## What the declaration is, and is not

It is a **waiver, not a reservation**. It says "the modules I define here are
fallbacks; if you have your own, use yours." Three consequences:

- **Scope-local.** It speaks only for definitions in the scope that declares
  it. It cannot reach into a caller, and it reserves nothing globally.
- **A `part()` of your own is untouched.** If you did not declare it, nothing
  stands aside for it — your body binds and runs, on every binary. `dim` and
  `part` are ordinary words and yours to use.
- **Forward-compatible.** Naming a channel this binary does not implement is
  harmless: the definition binds normally and behaves as plain OpenSCAD. A shim
  written for a later build keeps working on an earlier one.

Read off the AST at parse time, not evaluated, so it must be a literal list of
strings. It is resolved once the scope is complete, which is why it may be
written above or below the definitions it speaks for. On a stock OpenSCAD it is
an unused assignment and does nothing at all.

Nothing is keyed to a filename or to a parameter list. Call the file what you
like; `tests/data/scad/native/renamed-fallbacks.scad` pins exactly that.

## When a shadow is reported

A user module bound over a native name is legal, and **silent** — until
somebody asks for the channel that name carries. Then the request and the
source contradict each other, and the contradiction is reported:

```
WARNING: --export-clashes was requested, but part() is defined as a user module
here and shadows the native implementation, so no part() calls were recorded.
If that definition is a portability fallback, declare it with
__native_fallbacks__ = ["part"]; in file shadowed-part.scad, line 12
```

Reported per channel, so a model with its own `part()` can still be asked for
its dimensions. It is a warning rather than an error: the run may well have
been meant, and a caller that needs certainty has something better than stderr.

## Asserting it from a tool

`--export-meta` reports which channels actually fired:

```json
{
  "dims": [],
  "channels": { "dim": false, "part": false },
  "phases": { ... }
}
```

An empty `dims` and a displaced `dim()` look identical in the records; here they
do not. A tool driving this binary should assert on `channels` rather than
infer health from a count — checking that the flag exists says nothing about
whether the channel fired.

## The one thing a fallback cannot reproduce

A plain-OpenSCAD module always leaves a node behind; the builtins leave none.

- `dim()` as a child of `intersection()` empties the intersection on a stock
  binary. Write it outside the intersection and both agree.
- `part()` groups its children on a stock binary, so a group handed to
  `difference()` or `intersection()` is one operand where the untagged source
  had several. The union is the same solid either way, but the booleans run in
  a different order and the mesh is written differently. **Tag whole operands,
  not runs of children**, and the two binaries agree.

Keep each fallback's parameter list accepting the same call the builtin
accepts. Nothing is gated on it — renaming a parameter no longer turns a
channel off — but a fallback that will not accept the call the model writes
breaks the stock render, which is the whole reason the file exists.
