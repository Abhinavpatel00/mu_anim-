# Composable Reveal System

A reveal answers one question: *which part of this geometry is visible right
now?* It never owns colour, stroke, or opacity. Appearance stays on the
mobject; timing stays on the timeline. That split lets one reveal description
drive any shape, be reused, composed, and evaluated deterministically at any
time.

```
geometry  ⊕  reveal  ⊕  appearance  ⊕  timeline
```

## 1. Operations and their semantics

| Operation | Kind | What moves |
| --- | --- | --- |
| Classic create / fill follows the pen | `PATH` (both channels) | Stroke trims at constant arc-length speed; fill is the wedge between the contour's pivot and the drawn boundary. |
| Stroke reveal | `PATH` (stroke channel) | Only the stroke is drawn; the fill channel is untouched by this layer. |
| Outline then fill | `PATH(stroke, end=.55)` + `FILL_FADE(fill, start=.55)` | Border completes, then the whole fill fades in. |
| Draw and fade together | `PATH(stroke)` + `FILL_FADE(fill)` | The stroke is cut by an arc-length mask in the shader while the whole fill fades; the fill is **not** clipped by the pen. |
| Grow | `GROW` | Geometry scales about an anchor (`origin`), fill and stroke together. |
| Radial / elliptical | `RADIAL`, `ELLIPTICAL` | One screen-space mask expands from `origin`; `speed` sets the ellipse aspect/rotation via `angle`. |
| Directional wipe | `WIPE` | A linear edge sweeps along `direction`. |
| Distance-field growth | `DISTANCE` | Same mask family, tight softness; use for centre-out fills. |
| Wavefront | `WAVEFRONT` | Radial mask plus a deterministic angular ripple along the front. |
| Noise dissolve | `NOISE` | Deterministic hash threshold per cell; `seed` fixes the pattern. |
| Custom | `CUSTOM` | CPU callback (see §6). Never reported as a GPU operator. |

Legacy names (`create`, `write`, `draw_stroke`, `draw_fill`,
`draw_stroke_and_fill`, `fill_fade`, `draw_border_then_fill`) remain and map to
the corresponding single-layer descriptions, so old scripts keep their timing.

## 2. Composition rules

Layers on one mobject compose per channel:

* Every layer contributes a visibility mask for the channels it names
  (`stroke`, `fill`, or `both`).
* The channel's visibility is the **maximum** over the layers that address it
  (union of revealed area), so composition is order independent.
* A channel no layer addresses settles to its natural appearance over the last
  15 % of the play, so a stroke-only reveal still ends in the shape's authored
  fill instead of snapping on the final frame.
* `start`/`end` are normalized play progress; they are how layers are sequenced
  or overlapped inside one `play(...)`.
* Up to `ANIM_MAX_REVEAL_LAYERS` (3) layers per effect. Layer 0 may be a path
  or opacity/scale layer; up to two region masks are uploaded to the GPU.

## 3. Fill correctness (why create does not cut a chord)

A partially drawn contour is closed through the contour's **pivot** (the mean
of its cubic endpoints), producing the wedge from the centre out to the pen.
This is a valid interior at every progress value, avoids self-intersecting
chord polygons, and has monotone area — no flicker, no pop.

Defined behaviour for the awkward cases:

* **Source-closed contour, partially drawn** → pivot wedge (above).
* **Open curve, partially drawn** → no fill at all; the renderer skips open
  contours instead of inventing a region. When the contour completes, the chord
  is the documented closure and the fill appears; for a smooth finish give the
  fill layer a late window (`start >= 0.9`) or reveal open curves stroke-only.
* **Compound path / holes** → never partially filled: the wedge of an outer
  contour would cover its holes, so a compound contour stays unfilled until it
  is complete (with `sequential: true` each contour completes in turn).  The
  recommended reveal for holes is a **region mask on the whole geometry**
  (`reveal_radial`/`reveal_wavefront`) composed with a path stroke reveal — see
  the last row of the gallery.  The same applies to a simple path: at most one
  contour is wedge-filled, so a multi-contour path is never over-filled.
* **Split effects** (stroke-only path layer plus a fill layer) → geometry stays
  whole; only the **stroke** is masked, by arc length, in the fragment shader.
  The fill therefore fades over the full shape, which is what
  "draw and fade together" means.

Path reveals are arc-length parameterized:

```
s(t) = ∫₀ᵗ |P'(u)| du,   u(t) = s(t) / s(1)
```

Each cubic carries a 17-sample arc-length table and its inverse, so the pen
moves at constant speed regardless of Bézier parameterization, and the same
inverse is used for multi-contour windows.

## 4. Using effects from `.anim` (no C required)

Reveal layers are first-class values. Construct them anywhere, name them,
reuse them, parameterize them with ordinary functions.

```anim
// A reusable, parameterized preset: a "user-defined effect".
fn ink(speed, softness) {
    return compose(
        reveal_path(channels: "stroke"),
        reveal_wavefront(origin: (0, 0), channels: "fill", speed: speed, softness: softness)
    )
}

ink_slow = ink(0.8, 0.05)     // values, not state: no shared mutable animation
outline  = compose(reveal_path(channels: "stroke", end: 0.55),
                   reveal_fade(channels: "fill", start: 0.55))

circleA = circle(1.0).fill(BLUE).stroke(WHITE, 2.0)
squareA = square(1.4).fill(GOLD).stroke(WHITE, 2.0)

play(2s)          { apply_effect(ink_slow, circleA, squareA) }
play(1.6s, linear) { apply_effect(outline, circleA) }
```

Constructors (all accept the same keyword set):

| DSL | Kind |
| --- | --- |
| `reveal_path(...)` / `reveal_stroke(...)` | `PATH` (arc-length, optional `sequential: true`) |
| `reveal_fade(...)` / `reveal_fill(...)` | `FILL_FADE` |
| `reveal_grow(...)` | `GROW` |
| `reveal_radial(...)`, `reveal_elliptical(...)`, `reveal_wipe(...)` | region masks |
| `reveal_distance(...)`, `reveal_wavefront(...)`, `reveal_noise(...)` | region masks |
| `reveal("wipe", ...)` | generic form of the above |
| `reveal_operator("my_op")` | a C operator registered by the host |
| `compose(a, b, c)` | merged layer list |

Keywords: `channels:` (`"stroke"`, `"fill"`, `"both"`), `origin:`, `direction:`,
`softness:`, `speed:`, `angle:`, `start:`, `end:`, `seed:`, `sequential:`.
`apply_effect(effect, mob, mob, ..., rate: linear, lag: 0.1)` accepts the same
`rate`/`lag` keywords as every other play animation, and a `compose(...)` result
can be applied to many shapes in one call; each shape gets its own evaluation
state, so presets never leak state between shapes.

Effect values work anywhere a value works: assign them, pass them to functions,
return them, index into lists.

## 5. Timeline integration

Effects are ordinary `AnimSpec`s (`ANIM_KIND_REVEAL_LAYERS`), so they use the
existing `play` / `play_at` / `play_lagged` / `play_sequence` machinery:

* independent per-layer `start`/`end` windows,
* sequential and parallel composition (separate `play` calls vs one `play`),
* staggering (`lag:` or `play_lagged`), reverse (`uncreate`/`unwrite`),
* custom easing (`rate:`, `AnimRateFn`), property-specific timing (the layer
  window, not the whole play),
* deterministic evaluation: state is a pure function `S(t) = F(D, t)` of the
  description and the timeline time, so seeking, scrubbing, reversing and
  video export all agree.

## 6. Registering a C reveal operator (Level 3)

```c
static float my_mask(const AnimRevealContext *ctx, void *user)
{
    const MyParams *p = user;
    return ctx->path_position <= p->cut ? 1.0f : 0.0f;
}

uint32_t id = anim_reveal_register_operator("my_mask", my_mask, &params,
                                            ANIM_REVEAL_CAP_CPU);  /* report only */
...
anim_reveal_unregister_operator(id);
```

Contract:

* **Execution:** the callback runs on the **CPU**, once per sample of the
  contour the renderer keeps (a per-subpath clip). It is reported as
  `ANIM_REVEAL_CAP_CPU`; it is not a shader and never claims GPU support. The
  context (`progress`, `position`, `origin`, `distance`, `path_position`,
  `tangent`) is valid only for the duration of the call.
* **Ownership:** `user` is borrowed, never freed or copied; it must outlive the
  registration. Register static/persistent data, not a stack frame.
* **Lifetime:** the registry is process-global; `id` stays valid until
  unregistered. Re-registering the same name replaces the callback in place.
* **Thread safety:** registration and unregistration are **not** thread safe.
  Register once at startup (before rendering/timeline threads start); after
  that, evaluation is read-only and safe to run concurrently.
* **Determinism:** the callback must be a pure function of the context and
  `user`. No time source, no globals, no RNG unless seeded by `ctx`/`user`.
* **Parameters:** pass a pointer to your parameter struct as `user`; expose it
  to scripts with `anim_reveal_from_operator(name)` (C) or
  `reveal_operator("name")` (DSL). The DSL builds the layer's `start`, `end`,
  channels and timing; the callback only supplies the mask.
* **Errors:** unknown names set `anim_last_error()` and return a layer whose
  `custom` is `NULL`; the DSL reports "not registered" and rejects the play
  rather than silently rendering nothing.

A GPU extension point is reserved (`ANIM_MAX_REVEAL_LAYERS` region slots upload
to the shader) but there is **no** public shader-plugin API yet; a GPU operator
would have to be added to `shaders/anim.slang` and the shape uniform, and must
not be advertised through the CPU registry.

## 7. Cost model

| Work | Cost |
| --- | --- |
| `PATH` / `FILL_FADE` / `GROW` | CPU state only; geometry trimmed per frame with the existing arc table |
| `RADIAL`/`ELLIPTICAL`/`WIPE`/`DISTANCE`/`WAVEFRONT`/`NOISE` | one or two `float4` triples per shape, mask evaluated in the fragment shader |
| `CUSTOM` | one CPU clip per shape per frame |
| Plain `create()` | unchanged path; no mask upload, no extra geometry |

Measured on the reference scene (`./build/tests/bench_snapshot`, 64 circles, 600 random
seeks, three runs):

```
reveal_seek_us create=36.5 compose3=36.9 overhead_x=1.01
reveal_seek_us create=35.1 compose3=40.5 overhead_x=1.16
reveal_seek_us create=20.3 compose3=21.9 overhead_x=1.08
```

A three-layer effect costs about the same seek time as `create()` (0.97x-1.18x
across runs - a few microseconds for 64 shapes, inside run-to-run noise). Simple animations pay
nothing extra: unused masks and layers are never built, and `create()` keeps
its single-layer path.

## 8. Frame-level verification

`tools/verify_reveals.py` renders a gallery script at the canonical times
`t ∈ {0, 0.01, 0.25, 0.5, 0.72, 0.99, 1.0}` and, with `--scan-row`, every frame
of a row. It measures per-cell ink energy relative to the finished frame and
reports

* non-monotone reveals (energy shrinking), and
* per-frame steps above `--max-step` (a fill pop).

```bash
make anim_dsl
tools/verify_reveals.py examples/reveal_gallery.anim --rows 6 --cols 3 \
    --row-duration 2.2 --scan-row 0 --scan-fps 30
```

Both checks are intentionally metric-based (energy, not a binary ink
threshold) so a legitimate opacity fade is not mistaken for a pop. Unit tests
cover the analytic side: per-frame alpha continuity, wedge closure, contour
completion, and that the timeline state is a pure function of time.

## 9. Extending

New geometric operations should be added as small layer kinds:

1. add the enum value and its default parameters (`anim_reveal_default`),
2. evaluate it in the `ANIM_KIND_REVEAL_LAYERS` branch (CPU mask) or upload a
   mask slot (GPU),
3. add a DSL constructor and a line in `dsl_reveal_name_kind`,
4. add a unit test pinning the intermediate frames, and a gallery cell so
   `tools/verify_reveals.py` covers it.

Avoid growing one mega-function: each operator is a small mask function, and
composition is handled by the per-channel union, not by special cases.

## 10. Scope: what is implemented, what is not

Implemented and covered by tests/gallery: arc-length path reveal (constant
speed), contour-by-contour reveal, outline-then-fill, draw-and-fade (shader
arc mask), grow, radial, elliptical, directional wipe, distance-field-style
radial growth, wavefront with ripple, deterministic noise dissolve, two
simultaneous region masks, per-channel composition, custom CPU operators,
DSL presets/composition, and deterministic seek evaluation.

Not implemented yet (deliberately, rather than faked):

* GPU shader plugins for custom operators - the registry is CPU-only and says
  so; a GPU operator needs a new entry in `shaders/anim.slang`.
* Ink diffusion, particle deposition, boundary erosion, Voronoi expansion,
  gravity-driven fill, branching wavefronts, multiple independent seeds beyond
  the two region slots, and curvature-aware pen speed.  The layer model and the
  `subpath_pivot`/arc-length helpers are the intended building blocks; each new
  operator should be a small mask function plus a test, not a branch inside one
  giant evaluator.
* Constraint-driven construction sequences - these are expressible today as
  ordinary timeline compositions (reveal lines, then the interior); no dedicated
  operator is hardcoded.
