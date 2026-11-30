# `.anim` development roadmap and current status

This records the agreed direction, not a claim that all phases are complete. For the currently implemented syntax and compatibility notes, see [Authoring features](AUTHORING_FEATURES.md).

## 1. Reliability — in progress

Implemented: hot-reload candidate/recovery, tests for file save/atomic replacement/signal/daemon control, line-numbered errors for the limits and options listed in the authoring guide. Remaining: standardize argument parsing, type validation and diagnostics across the whole builtin API; audit other silent truncation/clamping; expand hot-reload and cross-platform coverage; audit lifecycle/memory ownership beyond the three engine-created updater contexts now owned by their scenes, and continue testing long-running reload sessions. The existing tests are not a proof of general correctness.

## 2. Conciseness — in progress

Implemented: single-statement `play` (already existed), a static `style` helper, and list targets for the documented simple effects. Remaining: generalized collection operations, consistent options for the rest of the effects, shorter forms where they preserve unambiguous semantics, and reactive/batch styling.

## 3. Reactivity — first iteration

Implemented: position/color/fill/opacity bindings, explicit property rebinding/unbinding, tracker/object dependency checks including bag fields, common cycle diagnostics, and detection of scanned dependency/depth limits. Remaining: full dependency analysis (especially functions, scopes, hierarchy and dynamic reassignment), additional property replacement/unbinding support and more general conflict rules, more properties and consistent behavior across all builders. Static scanning is not complete and must not be treated as proof that all cycles are rejected.

## 4. Composition — first iteration

Implemented: per-instance object-factory components with named and default arguments, current/explicit numeric cues, and sequential keyframes with per-interval easing for position, color and opacity. Remaining: more properties, nested and overlapping keyframe clips, richer component instance interfaces, stronger lexical closure behavior and composition-focused tests.

## 6. Advanced — mostly future work

Existing 3D primitives/camera, `tex_diff`/matching shapes, and particle builders are present. The current work adds explicit-ID equation fragment matching (not automatic algebraic inference), validated named arguments for several existing 3D primitives, particle argument validation, a particle forward/reverse seek regression test, scene-lifetime ownership of particle/variable/stream updater contexts, and a narrow reactive-vector allocation optimization with a CPU microbenchmark; it does **not** introduce automatic algebraic matching, a complete 3D authoring system, a new particle engine, or general performance optimizations. Future work needs a concrete semantic-math model, 3D/material/camera API design, particle ownership and deterministic seeking audit, profiling baselines, and benchmarks before optimization claims.
