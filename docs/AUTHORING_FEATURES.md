# Authoring features: first iteration

This is an **additive first iteration**, not a full implementation of the proposed language roadmap. Existing `.anim` syntax remains supported. The three additions below use the existing interpreter, scene graph, updater DAG and seekable timeline.

Run the example after building:

```bash
make anim_dsl anim_dsl_hot
./build/bin/anim_dsl_hot examples/authoring_features.anim --watch
make check-authoring
```

## 1. Reactive properties

```anim
x := 0.0
leader = dot().pos(x, 0)
label = text("moving", 0.3)
label.pos := leader.center + UP * 0.4
label.opacity := x / 2
show(leader, label)
play(2s, rate: linear) { x -> 2 }
```

The supported `object.property := expression` properties are `pos`, `color`, `fill` and `opacity`. `object.pos` and `object.center` can be read as the object's world-space center in expressions. `pos` takes a vector or vector-like list, colors require a color value, and `opacity` is numeric. A property with no tracker or object dependency is set once.

Existing `.pos(...)`, `.color(...)`, `.fill(...)` and `.opacity(...)` now attach reactive updates when their arguments depend on a tracker or object. Both `.pos(vector)` and `.pos(x, y[, z])` work. For `.fill(color, opacity)`, either argument may be reactive.

Object dependency cycles and direct/indirect reactive variable cycles are rejected with a script error in the cases detected by the interpreter. A binding owns the property it updates: do not also animate that same property in a `play` block unless you deliberately want the updater to overwrite the animation. `unbind(object, "pos")` stops script-owned position bindings before a subsequent timeline step; `object.pos := expression` replaces the existing script-owned binding for that property. Supported unbind names are `pos`, `color`, `fill`, and `opacity`. `pos` also removes script-created `next_to` and scalar-position bindings. Since `color` writes both fill and stroke, unbinding or explicitly rebinding either `color` or `fill` removes both types of color binding. Unbinding does not clear unrelated or C-registered updaters. A nonreactive `:=` sets a value once and replaces the old binding. Fluent setters such as `.pos(...)` do not automatically unbind; use `unbind` or explicit `:=`. Timeline snapshots preserve earlier bindings on backward seeks. Bind or unbind between timeline blocks, never inside one. Not every constructor or property is reactive, and scale, rotation and stroke are not yet covered by this new binding syntax. Dependency scanning is static and limited to 64 expression/statement levels and the engine's `ANIM_MAX_DEPS` entries; exceeding either limit reports an error rather than truncating the scan. Object references introduced later through reassignment or unusual function calls may also be missed, so cycle detection is not exhaustive. Indirect reactive-variable recursion is bounded at runtime. Function calls and reactive-variable evaluation each have a maximum nesting depth of 24, producing an error instead of exhausting the C stack. Avoid dynamic expressions with side effects in bindings.

## 2. Keyframes and cues

```anim
ball = circle(0.5).fill(BLUE)
show(ball)
cue motion_start
keyframes(ball, rate: linear) {
    at(0s) { pos: (-2, 0), opacity: 1, color: BLUE }
    at(1s) { pos: (0, 1), opacity: 0.5 }
    at(2s) { pos: (2, 0), color: GOLD }
}
cue motion_end
at(motion_start + 0.5s, 0.5s) { indicate(ball) }
```

- `cue name` binds a numeric timestamp equal to the current timeline duration. `cue name at 3s` records an explicit timestamp **without moving the timeline**. Use `name` in later expressions such as `at(name + 0.5s, 1s)`. Names must be unique in the current visible scope. They are ordinary variables, not immutable markers.
- `keyframes(target, rate: linear) { ... }` adds **sequential** timeline steps starting at the current timeline cursor. The first key must be at `0s`; subsequent times must increase by at least `0.0001s`. At least two keys are required.
- Supported properties are `pos`, `color`, `opacity`. The first key sets the specified initial values; each later key interpolates its specified properties from the preceding scene state. An omitted property holds its current value; it is not interpolated across omitted keys.
- Rate is optional and defaults to `smooth`. An individual destination key may override the rate for its incoming interval with `at(2s, rate: linear) { ... }`. The first key has no incoming interval and cannot specify a rate. Values are evaluated when the timeline is built, not dynamically re-evaluated as keyframe targets. Keyframes do not add an object to the scene: call `show` or use an entrance animation.
- Keyframes may not be nested in a `play` block or component. They advance the timeline by the last key's relative timestamp. For overlapping clips continue to use `at(start, duration) { ... }`.

## 3. Components

```anim
component Marker(radius = 0.5, tint = BLUE) {
    body = circle(radius).fill(tint)
    center = dot(r: 0.1).fill(WHITE)
    return group(body, center)
}

left  = Marker(0.5, BLUE).pos(-2, 0)
right = Marker(tint: GOLD, radius: 0.8).pos(2, 0)
play(1s) { create(left); create(right) }
```

A component is a reusable object factory with isolated per-instance local names; it must explicitly return one mobject, such as `return group(...)`. Calls accept positional and/or named parameters. Positional arguments must precede named arguments; named arguments may be in any order. Each parameter may appear once. Defaults are written `name = expression`, must follow required parameters, and are evaluated for each call in declaration order, with earlier parameter values and globals visible. An unknown, missing, repeated or extra argument is an error. Components have at most eight parameters. Defaults return values, not automatically reactive expressions; passing a tracker directly preserves that tracker. Component methods, nested function declarations and timeline statements inside component bodies are not supported.

Reactive bindings created inside a component capture a snapshot of its per-instance local environment at the point the binding is attached; later local reassignments do not change that snapshot. Global variables and tracker values remain live. Dynamic reassignment of dependency names after binding is not supported: dependency edges are collected once when the binding is attached. Pass an actual tracker when a parameter should remain reactive: an already-evaluated arithmetic argument is a value, not a reactive expression passed by reference. Keep the `AnimScript` alive for as long as its scene's reactive updaters run.

## Tests and limitations

`make check-authoring` exercises time seeking, object and tracker bindings, component isolation and captured parameters, and invalid inputs including dependency cycles. `make check` runs these tests as well as the existing engine suite. The example can be rendered with `./build/bin/anim_dsl examples/authoring_features.anim --shot /tmp/example.png --time 1.5`.

This first iteration does not yet provide arbitrary property expressions, nested keyframe timelines, component-specific animation methods, automatic algebraic equation matching, audio synchronization, a language server or every feature in the longer roadmap.

## Concise collections and reliability improvements

A `play` with one statement can omit braces (this form was already supported):

```anim
items = [circle(0.4).pos(-2, 0), circle(0.4), circle(0.4).pos(2, 0)]
style(items, fill: BLUE, stroke: GOLD, stroke_width: 3, opacity: 0.9)
play(1s, linear) create(items)
```

`style(target, ...)` accepts one mobject or a flat list and named `fill`, `stroke`, `stroke_width`, `opacity` options. It modifies all targets immediately, recursively for groups, and returns the original target. If `stroke` is supplied without `stroke_width`, the width is 2 points; `stroke_width` alone changes width without changing color. Options are static, not reactive: use property bindings for live updates. It is not a timeline animation.

These target-only animations accept lists (including nested lists) as well as individual mobjects: `create`, `uncreate`, `write`, `unwrite`, `draw_border_then_fill`, `draw_stroke`, `draw_fill`, `draw_stroke_and_fill`, `fill_fade`, `grow`, and `grow_arrow`. Their `rate` and `lag` options apply to every resulting animation. Other animation commands do not yet have general list support. Inside play, `.shift`, uniform `.scale`, and `.rot` also accept per-animation `rate` and `lag`; nonuniform `.scale(x, y[, z])` is supported only outside play and is now rejected within it instead of silently changing the scene immediately.

Diagnostics now reject duplicate named call arguments, unknown options on these target-only effects and timeline blocks, nested timeline blocks, and overflow instead of silently dropping arguments, animation specs, or reactive dependencies. A call accepts at most 64 arguments (a method can have 63 explicit arguments plus its receiver); a play block accepts at most 256 specs; a reactive expression can track at most 8 distinct objects and 8 distinct trackers. Some existing scripts which exceeded these limits and were silently truncated now fail with a line-numbered error. This is intentional, but is a compatibility change for invalid/ambiguous scripts. Named argument consistency has not yet been implemented across every builtin.

### Existing particles

`particle_system(count: 32, origin: (0, 0), vel_min: (-1, 1), vel_max: (1, 3), gravity: (0, -2), life: 2, c_start: GOLD, c_end: RED, r: 0.05)` supports positional or named arguments, with duplicate and unknown arguments rejected. Count must be an integer from 1–256, life must exceed 0.05, radius must be positive, and all vectors finite with ordered velocity bounds. These checks replace the old silent count/lifetime/radius clamping. Values are fixed at creation; this is validation and testing of the existing particle system, not a new particle engine.

## Lifecycle of engine-created updater data

The existing particle system, variable display, and animated stream-line helper allocate updater context owned by the live scene. Those contexts are freed when the scene is destroyed, not when an object or updater is removed or `anim_scene_clear` is called, because timeline snapshots can still reference them. A retained timeline and its snapshots must not be evaluated after their originating scene is destroyed. This fix addresses these three builders, not every allocation in the engine.

## Reactive tuple microbenchmark

`make bench-reactive` measures 100,000 CPU-only seeks of a scene with `a.pos := (x, 0)` and prints elapsed time and peak resident memory. Numeric two- and three-element tuple evaluation no longer retains a temporary list allocation for every frame. This is a narrowly targeted optimization; dynamic list and bag values may still allocate until the `AnimScript` is destroyed. Results vary with hardware and build flags and do not measure GPU rendering.

## Explicit-ID mathematical matching

`math_parts` is an initial semantic-matching tool based on **author-supplied identities**, not algebraic inference. Example (Typst syntax):

```anim
before = math_parts([{id: "left", tex: "x"}, {id: "plus", tex: "+"}, {id: "right", tex: "x"}], backend: "typst")
after  = math_parts([{id: "right", tex: "y"}, {id: "plus", tex: "+"}, {id: "left", tex: "x"}], backend: "typst")
math_part(before, "left").color(BLUE)
show(before)
play(2s) { match_math(before, after) }
```

Each fragment is a bag with string `id` and `tex`; the first argument is a list of 1–128 fragments, and optional named arguments are `size` (positive finite height, default 0.65) and `backend` (`"auto"`, `"typst"`, or `"latex"`). IDs must be nonempty, unique within an equation and shorter than 48 bytes. Even repeated identical text can have distinct IDs. Every fragment must render identifiable glyphs; whitespace-only fragments fail. The selected backend must be installed: the DSL reports a compile error rather than silently using the plain-text fallback.

`math_part(equation, "id")` returns a tagged fragment for styling, and errors for unknown IDs. `match_math(source, target, rate: ..., lag: ...)` is a checked shorthand for the existing `transform_matching_tex`: tagged groups with the same IDs morph together; unmatched leaves fade. The engine’s existing morph algorithm pairs geometry within each tagged group; it does **not** prove that two formulas are equivalent, handle arbitrary one-to-many algebra, or infer identities. As with the underlying transform, the source is morphed and the target is removed at the end. Give structurally complete, independently valid fragments (not an unbalanced piece of a fraction or brace). IDs are local to the equation; give the same ID to corresponding parts in each equation. Test with `make check-math` (requires Typst on `PATH`); run `examples/semantic_math.anim` for a complete scene. The C API also exposes `anim_tex_parts_tagged`.

## Named 3D primitives

The following accept positional or named numeric arguments, in any order, and reject unknown, duplicate and invalid arguments:

```anim
a = sphere(radius: 1.2, u_steps: 24, v_steps: 16)
b = torus(major_radius: 1.2, minor_radius: 0.4, u_steps: 32, v_steps: 18)
c = cube(size: 1.5)
d = cylinder(radius: 0.6, height: 1.8, slices: 24)
e = cone(radius: 0.7, height: 1.8, slices: 24)
```

Sphere and torus subdivisions are integers from 4–256; cylinder/cone slices are integers from 6–96. Sphere radius must be at least 0.001; torus radii at least 0.05 and 0.02; other sizes must be positive and finite. These inputs are sampled once at creation, not reactive mesh bindings. `examples/named_3d.anim` demonstrates a camera and rotation. Other 3D builders do not yet share this strict argument interface. Some previously silently clamped or ignored invalid arguments now error.
