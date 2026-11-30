# mu_anim Animation Skill

A production-grade C11 + Vulkan + Slang mathematical animation engine with a declarative `.anim` DSL. This skill covers the full API surface, DSL syntax, and patterns for creating mathematical/technical animations.

## Quick Reference

### Build Commands
```bash
make -j4 all examples          # Build lib + all demos + anim_dsl
make check                     # Run unit tests
./build/bin/anim_dsl examples/foo.anim --video out.mp4  # Render script to MP4
./build/bin/anim_dsl examples/foo.anim                # Interactive preview
./build/bin/mu_anim --video demo.mp4 --preset 1080p --blur 2
```

### Core Architecture
- **AnimScene**: Generational handle-based scene graph (AnimId), hot/cold DOD separation
- **AnimTimeline**: Snapshot-backed seekable timeline with overlapping clips
- **AnimScript**: Standalone `.anim` DSL interpreter (anim_script.h/c + anim_dsl CLI)
- **ValueTracker + Updater DAG**: Reactive bindings via topological sort
- **Reveal System**: Composable geometric reveals (geometry ⊕ reveal ⊕ appearance ⊕ timeline)

## .anim DSL Syntax

### Scene Config
```anim
scene {
    bg: #030712 -> #0C142B,     // gradient bg (linear)
    tonemap: agx,                // soft|aces|agx|reinhard|hable|neutral|uchimura|aces_full|none
    fps: 60,
    blur: 2,                     // temporal motion blur samples
    aberration: 0.35,            // chromatic aberration (px)
    grain: 0.001                 // film grain
}
```

### Reactive Bindings (`:=`)
```anim
x := 1.0
y := sin(x) * 2.0
f(x) = x * x - 0.5  // function literal
```

### Loops & Control Flow
```anim
// for/var in range, list, or vector; range() ends are exclusive
for i in range(5) { }
for i in range(-2, 3) { }
for i in range(-2, 3, 2) { }
for i in 0..10:2 { }        // literal range syntax
for x in [1, 2, 3] { }
for c in (1.0, 2.0, 3.0) { }

// nested loops, break/continue, compound assignment
total := 0
for row in range(3) {
    for col in range(4) {
        if (col == 2) { continue }
        if (row == 2) { break }
        total += row * col
    }
}

// play blocks inside loops generate timeline beats
for i in range(3) {
    d = dot(r: 0.1).pos(i, 0)
    play(0.5s) { grow(d) }
}
```
Loop variables shadow outer bindings; reverse ranges (`range(3, 0, -1)`) count down. Float steps (`0..1:0.05`) are supported with an end-exclusive, step-scaled tolerance. See `examples/loop_patterns.anim`.

### Geometry Constructors
```anim
// 2D primitives
circle(radius)
rect(width, height)
rounded_rect(w, h, corner_r)
polygon(points...)
regular_polygon(sides, radius)
star(points, r_outer, r_inner)
ellipse(w, h)
annulus(r_inner, r_outer)
arc(radius, start_angle, angle)
sector(r_inner, r_outer, start, angle)

// Lines & arrows
line(a, b)
dashed_line(a, b, dash, gap)
arrow(a, b, tip_len, tip_width)
double_arrow(a, b, tip_len, tip_width)
curved_arrow(start, end, angle, tip_len)

// Text & math
text("string", height)
paragraph(font, utf8, line_h, spacing, align)
code(font, code_utf8, font_height, line_numbers)
tex(backend, expr, height)  // $...$ inline also works
svg_from_file(path, world_h)

// 3D
sphere(radius, u_steps, v_steps)
torus(r_major, r_minor, u, v)
cube(side)
cylinder(radius, height, slices)
cone(radius, height, slices)
polyhedron(kind, radius)
surface3d(fn, color_fn, u_min, u_max, v_min, v_max, u_steps, v_steps)
parametric_curve(fn, t_min, t_max, samples)
axes3d(x_range, y_range, z_range)

// Graphing
axes { x: min..max:step, y: min..max:step, size: (w,h), ticks, tips, grid, numbers }
plot(axes_id, x => f(x), x: min..max, samples: N)
area_under_curve(axes_id, x => f(x), x: min..max, samples)
vector_field(axes_id, fn, x_step, y_step, max_len)
stream_lines(axes_id, fn, bounds, x_step, y_step, max_steps)
contour_plot(axes_id, fn, bounds, nx, ny, levels, c_low, c_high)
implicit_plot(axes_id, fn, bounds, nx, ny)
polar_plane(max_r, r_step, azimuth_divs, size)
plot_polar(plane_id, theta => r(theta), theta_min, theta_max, samples)
```

### Fluent Styling (pipe-chaining)
```anim
mob = circle(1.0)
    .pos(2, 3)              // position
    .fill(BLUE, 0.8)        // fill color + opacity
    .stroke(WHITE, 2.5)     // stroke color + width
    .dash(10, 5, 0)         // dash, gap, offset
    .glow(0.5)              // bloom glow
    .scale(1.2)
    .rotate(PI/4)
    .z_index(10)
```

### Animation Primitives
```anim
create(mob)
uncreate(mob)
write(mob)           // stroke reveal + fill fade
unwrite(mob)
draw_border_then_fill(mob)
draw_stroke(mob)
draw_fill(mob)
draw_stroke_and_fill(mob)
fill_fade(mob)
grow(mob)
grow_from_center(mob)
grow_from_edge(mob, dir)
grow_arrow(mob)
shrink_to_center(mob)
fade_in(mob, shift, scale)
fade_out(mob, shift, scale)
indicate(mob, scale_factor, color)
circumscribe(mob, color, buff)
show_passing_flash(mob, width)
wiggle(mob, scale, angle)
flash(mob)
focus_on(mob)
broadcast(mob)
transform(src, dst)
replacement_transform(src, dst)
transform_matching_tex(src, dst)
move_to(mob, pos)
shift(mob, delta)
scale(mob, factor)
rotate(mob, angle, axis)
set_color(mob, color)
set_opacity(mob, opacity)
tracker_to(tracker_id, target_value)
camera_to(camera)
camera_orbit(d_azimuth, d_elevation, zoom_mul)
follow_path(mob, path_mob, rotate_along)
dash_flow(mob, delta_offset_px)
move_arc(mob, dst_pos, arc_height)
apply_warp(mob, warp_fn)
homotopy(mob, homotopy_fn)
apply_wave(mob)
type_with_cursor(mob)
show_increasing_subsets(mob)
spin_in(mob)
spiral_in(mob)
zoom_inset_to(enable, camera, rect, border)
```

### Timeline Blocks
```anim
// Sequential
play(2s) { create(a); write(b) }

// Parallel (all in same block run together)
play(2s) { create(a); create(b) }

// With rate function
play(2s, rate: smooth) { x -> 5.0 }

// Lagged (staggered starts)
play(2s, lag: 0.1) { create(a); create(b); create(c) }

// Sequence (serial)
sequence(1s) { play(0.5s) { create(a) } play(0.5s) { create(b) } }

// At specific time
at(3.5s) { create(mob) }

// Wait
wait(1s)

// Tracker animation
play(2s, rate: smooth) { tracker_name -> 5.0 }
```

### Composable Reveals (First-Class Effects)
```anim
// Built-in reveal constructors
reveal_path(channels: "stroke", end: 0.55, sequential: true)
reveal_fade(channels: "fill", start: 0.55)
reveal_grow()
reveal_radial(origin: (0,0), softness: 0.05, channels: "fill")
reveal_elliptical(origin: (0,0), softness: 0.05, speed: 1.8, angle: 0.3, channels: "fill")
reveal_wipe(direction: (1,0), softness: 0.06, channels: "fill")
reveal_distance(origin: (0,0), softness: 0.02, channels: "fill")
reveal_wavefront(origin: (0,0), softness: 0.09, speed: 1.4, channels: "fill")
reveal_noise(seed: 7, softness: 0.09, channels: "fill")
reveal_stroke()  // PATH stroke-only
reveal_fill()    // FILL_FADE

// Composition
ink = compose(
    reveal_wavefront(origin: (0,0), softness: 0.12, speed: 1.4, channels: "fill"),
    reveal_stroke(),
    reveal_fade(start: 0.2)
)

outline = compose(
    reveal_path(channels: "stroke", end: 0.55),
    reveal_fade(channels: "fill", start: 0.55)
)

// Application
play(2s) { apply_effect(ink, circleA, squareA, rate: smooth) }
```

### Parameterized Effect Functions
```anim
fn ink(speed, softness) {
    return compose(
        reveal_path(channels: "stroke"),
        reveal_wavefront(origin: (0, 0), channels: "fill", speed: speed, softness: softness)
    )
}

my_ink = ink(1.2, 0.06)
play(2s) { apply_effect(my_ink, shape1, shape2) }
```

## C API Patterns (for embedding)

### Minimal C Program
```c
#include <mu_anim/anim.h>
#include <mu_anim/anim_script.h>

int main(void) {
    AnimContext  *ctx = anim_context_create(1280, 720, "app", true, false);
    AnimScene    *sc  = anim_scene_create();
    AnimTimeline *tl  = anim_timeline_create();
    AnimScript   *dsl = anim_script_create();
    AnimScriptOpts opts = {0};

    anim_script_exec_file(dsl, sc, tl, "examples/calculus_tangent.anim", &opts);
    anim_export_mp4(anim_context_renderer(ctx), tl, sc, &opts.render, "out.mp4");

    anim_script_destroy(dsl);
    anim_timeline_destroy(tl);
    anim_scene_destroy(sc);
    anim_context_destroy(ctx);
    return 0;
}
```

### Reactive Updaters (ValueTracker DAG)
```c
AnimTrackerId t = anim_tracker_create(scene, 0.0f);
AnimId dot = anim_dot(scene, ANIM_ORIGIN, 0.1f);

anim_add_updater(scene, dot, updater_fn, NULL,
    NULL, 0, &t, 1);  // depends on tracker t

// Updater callback
void updater_fn(AnimScene *s, AnimId target, float dt, void *user) {
    float val = anim_tracker_get(s, t);
    AnimVec3 pos = { cosf(val), sinf(val), 0 };
    anim_set_pos(s, target, pos);
}
```

## Color System (Oklab default)
```anim
// Constants
WHITE, BLACK, GREY_A..D, BLUE_A..E, TEAL, GREEN_A..E, YELLOW_A..C, GOLD, RED_A..E, MAROON, PURPLE, PINK

// Helpers
#RRGGBB          // sRGB hex
#RRGGBBAA        // with alpha
fill(#38BDF8)    // sRGB -> linear conversion automatic
```

## Rate Functions
```
linear, smooth, double_smooth, rush_into, rush_from,
there_and_back, there_and_back_pause, wiggle, lingering,
running_start, ease_out_back, ease_in_out_cubic, spring,
sigmoid (Manim smooth), smootherstep, ease_in_out_back
```

## 3D Camera
```anim
camera(pos: (x,y,z), target: (x,y,z), fov: 45, zoom: 1.0, ortho_blend: 0.0)
camera -> camera(pos: (0,0,10), target: (0,0,0))
camera -> default
```

## Common Patterns

### Secant → Tangent (Calculus)
```anim
f(x) = 0.35*x*x - 0.4*x + 0.6
x0 := 0.8
dx := 1.6
p0 := ax(x0, f(x0))
p1 := ax(x0 + dx, f(x0 + dx))
unit := norm(p1 - p0)
ln = line(p0 - unit*2.2, p0 + unit*2.2)

play(2.4s, rate: smooth) { dx -> 0.02 }
```

### Uniform Circular Motion
```anim
C = (-3.35, -0.22)
R = 1.92
th := 0.55
u := (cos(th), sin(th))
t := (-sin(th), cos(th))
p := C + R * u
vt := p + 1.46 * t
a_t := p - 1.12 * u

play(2.4s) { grow(p_dot); show(trail); th -> 1.45 }
```

### Morphing via Homotopy
```anim
homotopy_fn(p, t) {
    return mix(circle_pos(p), square_pos(p), t)
}
play(3s) { homotopy(circle_mob, homotopy_fn) }
```

### Particle System
```anim
particles = particle_system(500, (0,0,0), (-1,-1,-1), (1,1,1), (0,-9.8,0), 3.0, RED, BLUE, 0.05)
play(5s) { /* particles auto-animate */ }
```

## Shader Pipeline
- **2D Band Rasterizer**: Quadratic Bézier fill/stroke with SDF AA (64 bands/shape)
- **3D Surface Pass**: Cook-Torrance GGX PBR + UV wireframe + billboards
- **Post**: HDR accumulation (motion blur), 4-mip Karis bloom, tone mapping, aberration, grain
- **PIP Zoom Inset**: Timeline-animatable GPU picture-in-picture

## File Structure
```
mu_anim/
├── anim.h / anim.c           # Core engine
├── anim_extra.c              # CSG, geometry, graphing, 3D solids
├── anim_pcs.c                # Physics & CS toolkit
├── anim_script.h / anim_script.c  # DSL interpreter
├── anim_render.c + shaders/anim.slang  # GPU pipeline
├── examples/*.anim           # DSL scripts
├── examples/*.c              # C showcase programs
└── docs/REVEALS.md, SCRIPT_DESIGN_BRIEF.md
```

## Verification
```bash
make anim_dsl
tools/verify_reveals.py examples/reveal_gallery.anim --rows 6 --cols 3 --row-duration 2.2 --scan-row 0 --scan-fps 30
```

## Key Insights for Animation Design
1. **Reveals are values** - compose, parameterize, reuse across shapes
2. **Reactive bindings** (`:=`) auto-wire into topological updater DAG
3. **Timeline is snapshot-backed** - exact seeking, scrubbing, reversal
4. **Oklab color interpolation** - perceptually uniform by default
5. **GPU band rasterizer** - resolution-independent, no tessellation artifacts
6. **3D + 2D unified** - surfaces, curves, text all in one coordinate space
7. **Physics/CS primitives** - springs, pendulums, sorting, graphs, FSMs, neural nets built-in