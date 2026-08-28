# Provenance of the script-evaluation performance series

The 28 commits on this branch that touch script evaluation are **not original
work in this fork**. They were written by **Stocko** ([@Stocko-2073], X:
[@_Stocko_]) on 2026-08-27, on the `dev` branch of
<https://github.com/Stocko-2073/openscad>, and are reproduced here unchanged in
authorship: `git log` shows Stocko as the author of every one, and each carries
a `(cherry picked from commit …)` trailer naming its source commit in that
repository.

`doc/journals/2026-08-25-script-eval-performance.md` is his work journal, also
his, and is the authoritative account of what was measured and why.

## What was taken, and what was not

Taken: the 08-27 performance series only — allocator routing, identifier
interning, context-frame flattening, cheaper function lookup, the call-site
function-resolution cache, argument binding, loop-context reuse, the script
profiler, and per-phase render timing.

Not taken: everything else on that branch. His `dev` also carries a 2D
constraint solver (`solve2d`, ~35 new builtins), a Jolt-based `physics()`
builtin, an interference-check GUI and animation prefetch. Those are his own
features for his own projects and are unrelated to performance. This branch
therefore registers **no builtins that upstream does not** — a model that
renders here renders on stock OpenSCAD.

## Deviations from his commits

Three judgment calls were needed to land the series on current upstream
(`121b48e8`) rather than on his base, which is 125 commits behind:

- `polyhedron()`: upstream has since removed the deprecated `triangles`
  parameter. Upstream's semantics were kept, in his interned-`Identifier` form.
- `Builtins`: upstream changed the singleton from returning a pointer to
  returning a reference, and made `initialize()` static. His Identifier-keyed
  tables were re-expressed against that API.
- GUI hunks that conflicted with features not taken were dropped, and
  `SolutionType.cc` was excluded from the build; his `ScriptProfile.cc` was kept.

## Status

Ported but **not yet built or benchmarked**. The claims in his journal
(~2.5x on script evaluation, ~1.8x on total render, regression suite
2800/2803 with three pre-existing failures) are his measurements on his
machine and model, and have not been reproduced here.

[@Stocko-2073]: https://github.com/Stocko-2073
[@_Stocko_]: https://x.com/_Stocko_
