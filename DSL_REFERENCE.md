# mu_anim .anim DSL — Complete Reference

> For the new reactive properties, cues, keyframes, and components, see [Authoring features](docs/AUTHORING_FEATURES.md). This older reference may describe APIs that differ from the current interpreter; use the new guide and implementation when in doubt.

> **Version:** 1.0  
> **Engine:** mu_anim (C11 + Vulkan + Slang)  
> **CLI:** `./build/bin/anim_dsl script.anim [options]`

---

## Table of Contents

1. [File Structure](#file-structure)
2. [Scene Configuration](#scene-configuration)
3. [Variables & Trackers](#variables--trackers)
4. [Functions](#functions)
5. [Geometry Primitives](#geometry-primitives)
6. [3D Primitives](#3d-primitives)
7. [Graphing & Data](#graphing--data)
8. [Text & Math](#text--math)
9. [Fluent Styling](#fluent-styling)
10. [Animation Primitives](#animation-primitives)
11. [Timeline Control](#timeline-control)
12. [Composable Reveals](#composable-reveals)
13. [Camera](#camera)
14. [Colors](#colors)
15. [Rate Functions](#rate-functions)
16. [Operators & Expressions](#operators--expressions)
17. [CLI Reference](#cli-reference)
18. [Complete Examples](#complete-examples)

---

## File Structure

```anim
// Comments: // or /* ... */

scene {                    // REQUIRED: scene configuration
    bg: ...,
    tonemap: ...,
    fps: ...,
    ...
}

// Global variables & trackers
name := value              // Tracker (animatable)
name = value               // Regular variable
fn name(params) { ... }    // Function

// Object definitions (executed immediately)
obj = primitive().style().style()

// Animation timeline
play(duration) { ... }
play(duration, rate: ...) { ... }
at(time) { ... }
wait(duration) { ... }
```

---

## Scene Configuration

```anim
scene {
    // Background: solid or gradient (linear, top→bottom)
    bg: #030712,                    // solid
    bg: #000000 -> #050812,         // gradient
    
    // Tone mapping (default: agx)
    tonemap: agx,                   // agx | aces | reinhard | hable | neutral | uchimura | aces_full | soft | none
    
    // Rendering
    fps: 60,                        // frames per second (default: 30)
    blur: 2,                        // motion blur samples (default: 0)
    aberration: 0.35,               // chromatic aberration in pixels (default: 0)
    grain: 0.001,                   // film grain amount (default: 0)
    bloom: 0.5,                     // bloom intensity (default: 0)
    
    // Depth of field
    dof_aperture: 5.5,
    dof_focus: 7.0,
    dof_range: 1.9,
    
    // Fog
    fog: #060B19, 6.0, 22.0, 0.06,  // color, start, end, density
}
```

**All scene options are optional** — defaults shown above.

---

## Variables & Trackers

### Regular Variables (`=`)
```anim
PI = 3.14159
WIDTH = 10.0
color = #FF0000
```
- Evaluated once at parse time
- Cannot be animated

### Trackers (`:=`)
```anim
t := 0.0                    // Main time
angle := 0.0                // Angle in radians
scale := 1.0                // Scale factor
color_tracker := #FF0000    // Color tracker

// Reactive expressions (auto-update when dependencies change)
x := cos(angle) * radius
y := sin(angle) * radius
pos := (x, y)
color_mix := mix(#FF0000, #0000FF, t)
```
- **Animate with:** `play(2s) { tracker -> target_value }`
- **Read in expressions:** `pos.x`, `pos.y`, `tracker_name`
- **Decimal display:** `decimal(tracker, 2).pos(0,0).fill(WHITE)`

### Complex Numbers
```anim
z := 1.0 + 2.0i             // Not directly supported, use (re, im) tuples
re := 1.0
im := 2.0
```

---

## Functions

```anim
// Basic function
fn name(param1, param2) {
    return param1 + param2
}

// With local variables
fn lerp(a, b, t) {
    return a + (b - a) * t
}

// Math helpers
fn rotate(x, y, angle) {
    return (x*cos(angle) - y*sin(angle), x*sin(angle) + y*cos(angle))
}

fn length(x, y) {
    return sqrt(x*x + y*y)    // Note: sqrt not available, use (x*x+y*y)^0.5
}

// Usage
result = lerp(0, 10, 0.5)
pos = rotate(1, 0, PI/4)
```

**Limitations:** No loops, no conditionals, no arrays, single return statement.

---

## Geometry Primitives (2D)

### Basic Shapes
```anim
circle(radius)
rect(width, height)
rounded_rect(w, h, corner_r)
ellipse(w, h)
annulus(r_inner, r_outer)
arc(radius, start_angle, angle)
sector(r_inner, r_outer, start_angle, angle)
regular_polygon(sides, radius)
star(points, r_outer, r_inner)
polygon((x1,y1), (x2,y2), ...)    // arbitrary polygon
```

### Lines & Arrows
```anim
line((x1,y1), (x2,y2))
dashed_line((x1,y1), (x2,y2), dash_len, gap_len)
arrow((x1,y1), (x2,y2), tip_len, tip_width)
double_arrow((x1,y1), (x2,y2), tip_len, tip_width)
curved_arrow(start, end, angle, tip_len)
```

### Dots & Markers
```anim
dot(pos: (x,y), r: radius)        // circle at position
```
**Note:** `dot` requires `pos:` and `r:` named parameters.

### Special Shapes
```anim
brace(target_obj, direction, buff)      // brace annotation
right_angle(p1, vertex, p2, length)     // right angle mark
angle(p1, vertex, p2, radius)           // angle arc
surrounding_rect(target, buff, corner_r)
background_rect(target, buff, color)
underline(target, buff)
cross(target, stroke_width)
```

---

## 3D Primitives

```anim
// Basic solids
sphere(radius, u_steps, v_steps)
torus(R, r, u_steps, v_steps)
cube(side)
cylinder(radius, height, slices)
cone(radius, height, slices)

// Platonic solids (index: 0=tetra, 1=cube, 2=octa, 3=dodec, 4=icosa)
polyhedron(index, radius)

// Parametric
parametric_curve(t => (x,y,z), t_min, t_max, samples)
surface3d((u,v) => (x,y,z), u: min..max, v: min..max, nu: N, nv: N)

// Axes
axes3d(x_range, y_range, z_range)
```

---

## Graphing & Data

### Axes
```anim
axes {
    x: -2..2:1,           // min..max:step
    y: -1..3:1,
    size: (10, 5),        // world units
    ticks: true,
    tips: true,
    grid: true,
    numbers: true,
    font: "path/to/font.ttf"
}.pos(x, y)
```

### Plots
```anim
// Function plot
ax.plot(x => sin(x), x: -PI..PI, samples: 200)
    .stroke(BLUE, 3)
    .fill(BLUE, 0.2)

// Area under curve
ax.area_under_curve(x => f(x), x: 0..5, samples: 100)

// Riemann rectangles
ax.riemann_rectangles(x => f(x), x: 0..5, dx: 0.2, c_left: RED, c_right: BLUE)

// Tangent/secant
ax.tangent_line(curve_obj, alpha, length)
ax.secant_slope_group(x => f(x), x, dx, length, ...)

// Vector field
ax.vector_field((x,y) => (vx, vy), x_step, y_step, max_arrow_len)

// Streamlines
ax.stream_lines((x,y) => (vx, vy), bounds, step, max_steps)
ax.animated_stream_lines((x,y) => (vx, vy), bounds, step, max_steps, flow_speed)
```

### Implicit & Contour
```anim
ax.implicit_plot(f(x,y), x_min, x_max, y_min, y_max, nx, ny)
ax.contour_plot(f, x_min, x_max, y_min, y_max, nx, ny, levels, c_low, c_high)
```

### Polar
```anim
polar = polar_plane(max_r, r_step, azimuth_divs, size)
polar.plot(theta => r(theta), theta_min, theta_max, samples)
```

### Data Plots
```anim
ax.scatter_plot(xs, ys, radii, colors, count, default_radius)
ax.bar_plot(values, categories, series, stacked, colors, bar_width)
ax.box_plot(box_stats, count, box_width, colors)
ax.heatmap(values, cols, rows, v_min, v_max, c_low, c_mid, c_high)
```

---

## Text & Math

### Basic Text
```anim
text("Hello World", height)
paragraph(font, utf8, line_height, line_spacing, align)
code(font, code_utf8, font_height, line_numbers)
bulleted_list(items, text_height, line_spacing)
```

### Math (Typst / LaTeX)
```anim
// Inline (Typst syntax)
$E = mc^2$
$x = \frac{-b \pm \sqrt{b^2-4ac}}{2a}$

// Block math
tex(`\int_{-\infty}^{\infty} e^{-x^2} dx = \sqrt{\pi}`, size)

// With parts for TransformMatchingTex
tex(parts: ["a", "b", "c"], size)
```

### Numbers
```anim
decimal(tracker, decimals)    // Live-updating number
integer(value, font, height)
```

---

## Fluent Styling

Chain methods on any object:

```anim
obj = circle(1.0)
    .pos(x, y)                    // position (2D or 3D)
    .pos((x, y, z))               // 3D position
    .fill(color, opacity)         // fill color
    .fill(color)                  // fill, opacity=1
    .stroke(color, width)         // stroke
    .stroke(color)                // stroke, width=default
    .dash(dash, gap, offset)      // dashed stroke
    .glow(amount)                 // bloom glow
    .scale(factor)                // uniform scale
    .scale((sx, sy, sz))          // non-uniform
    .rotate(angle)                // 2D rotation (radians)
    .rotate(angle, axis)          // 3D rotation
    .z_index(value)               // layer order
    .opacity(value)               // 0..1
    .visible(true/false)          // visibility
    .set_cap_join(cap, join)      // stroke caps/joins
    .set_fill_rule(rule)          // nonzero | even_odd
```

### Gradients
```anim
.fill_gradient_linear(c0, c1, p0, p1)
.fill_gradient_radial(c_inner, c_outer, center, radius)
.fill_gradient_stops(stops[], count, p0, p1, radial, radius)
```

### Shadows & Effects
```anim
.set_shadow(shadow_px)
.set_clip_rect(min, max)
.set_glow(amount)
.set_sheen(amount, angle)
.set_billboard(true)            // face camera (3D)
.set_depth_test(true)           // z-test (3D)
```

---

## Animation Primitives

### Reveals (Creation)
```anim
create(obj)                     // stroke draws, fill follows
uncreate(obj)                   // reverse
write(obj)                      // stroke reveal + fill fade
unwrite(obj)
draw_border_then_fill(obj)      // stroke 55%, then fill 45%
draw_stroke(obj)                // stroke only
draw_fill(obj)                  // fill only (stroke fades at end)
draw_stroke_and_fill(obj)       // both together
fill_fade(obj)                  // fill alpha only
```

### Transforms
```anim
fade_in(obj, shift, scale)      // fade + optional shift/scale
fade_out(obj, shift, scale)
grow(obj)                       // scale from center
grow_from_center(obj)
grow_from_edge(obj, direction)  // direction: LEFT, RIGHT, UP, DOWN
grow_arrow(obj)
shrink_to_center(obj)
move_to(obj, (x,y))
shift(obj, (dx, dy))
scale(obj, factor)
rotate(obj, angle, axis)
set_color(obj, color)
set_opacity(obj, opacity)
```

### Camera
```anim
camera -> camera(pos: (x,y,z), target: (x,y,z), fov: 45, zoom: 1, ortho_blend: 0)
camera -> default               // reset to initial
```

### Special
```anim
indicate(obj, scale, color)     // pulse
circumscribe(obj, color, buff)  // rectangle around
show_passing_flash(obj, width)  // line sweep
wiggle(obj, scale, angle)
flash(obj)
focus_on(obj)
broadcast(obj)                  // radial wave
transform(src, dst)             // morph
replacement_transform(src, dst)
transform_matching_tex(src, dst)
follow_path(obj, path, rotate)
dash_flow(obj, delta_offset)
move_arc(obj, dst, arc_height)
apply_warp(obj, warp_fn)
homotopy(obj, homotopy_fn)
apply_wave(obj)
type_with_cursor(obj)
show_increasing_subsets(obj)
spin_in(obj)
spiral_in(obj)
```

---

## Timeline Control

### Basic Blocks
```anim
// Sequential
play(1s) { create(a) }
play(1s) { create(b) }

// Parallel (all run together)
play(2s) { 
    create(a); 
    create(b); 
    write(c) 
}

// With easing
play(2s, rate: smooth) { t -> 1.0 }

// Staggered (lag between each)
play(2s, lag: 0.1) { 
    create(a); 
    create(b); 
    create(c) 
}
```

### Advanced
```anim
// Sequence (serial)
sequence(1s) { 
    play(0.5s) { create(a) } 
    play(0.5s) { create(b) } 
}

// At specific time
at(3.5s) { create(obj) }

// Wait
wait(1s)

// Loop (via play with rate: linear)
play(4s, rate: linear) { t -> 4*PI }
```

### Tracker Animation
```anim
play(2s, rate: smooth) { 
    tracker_name -> target_value 
    // Can animate multiple
    angle -> 2*PI
    scale -> 2.0
    color_tracker -> #FF0000
}
```

---

## Composable Reveals

Reveals are **first-class values** — compose, reuse, parameterize.

### Built-in Reveal Constructors
```anim
reveal_path(channels: "stroke", end: 0.5, sequential: true)
reveal_stroke()                          // PATH stroke-only
reveal_fade(channels: "fill", start: 0.5) // FILL_FADE
reveal_fill()                            // FILL_FADE
reveal_grow()                            // GROW
reveal_radial(origin: (0,0), softness: 0.05, channels: "fill")
reveal_elliptical(origin: (0,0), softness: 0.05, speed: 1.8, angle: 0.3, channels: "fill")
reveal_wipe(direction: (1,0), softness: 0.06, channels: "fill")
reveal_distance(origin: (0,0), softness: 0.02, channels: "fill")
reveal_wavefront(origin: (0,0), softness: 0.09, speed: 1.4, channels: "fill")
reveal_noise(seed: 7, softness: 0.09, channels: "fill")
```

### Composition
```anim
// Combine multiple reveal layers
ink = compose(
    reveal_wavefront(origin: (0,0), softness: 0.12, speed: 1.4, channels: "fill"),
    reveal_stroke(),
    reveal_fade(start: 0.2)
)

outline = compose(
    reveal_path(channels: "stroke", end: 0.55),
    reveal_fade(channels: "fill", start: 0.55)
)
```

### Parameterized Effects
```anim
fn ink(speed, softness) {
    return compose(
        reveal_path(channels: "stroke"),
        reveal_wavefront(origin: (0,0), channels: "fill", speed: speed, softness: softness)
    )
}

my_ink = ink(1.2, 0.06)
play(2s) { apply_effect(my_ink, shape1, shape2, rate: smooth) }
```

### Apply Effect
```anim
apply_effect(effect, obj1, obj2, ..., rate: smooth, lag: 0.1)
```

---

## Camera

```anim
// Create camera
cam1 = camera(pos: (0,0,10), target: (0,0,0), fov: 45, zoom: 1.0, ortho_blend: 0.0)

// Animate
camera -> cam1
camera -> camera(pos: (5,5,5), target: (0,0,0))
camera -> default              // reset to initial

// Frame object
camera = anim_camera_frame_mob(scene, obj, padding, aspect)
camera -> anim_camera_frame_mob(...)
```

### Viewports (PIP)
```anim
// In scene config or timeline
scene {
    zoom_inset: true,
    zoom_inset_rect: [0.02, 0.02, 0.3, 0.3],
    zoom_inset_border: WHITE,
    zoom_inset_border_width: 2.0
}

// Timeline
anim_anim_zoom_inset_to(enable, cam, rect, border)
```

---

## Colors

### Named Constants
```anim
WHITE, BLACK
GREY_A, GREY_B, GREY_C, GREY_D
BLUE_A, BLUE_B, BLUE_C, BLUE_D, BLUE_E, BLUE
TEAL
GREEN_A, GREEN_C, GREEN_E, GREEN
YELLOW_A, YELLOW_C, YELLOW, GOLD
RED_A, RED_C, RED_E, RED, MAROON
PURPLE, PINK
```

### Hex Colors (sRGB → linear automatic)
```anim
#RRGGBB          // opaque
#RRGGBBAA        // with alpha
fill(#38BDF8)     // in fluent styling
```

### Color Operations
```anim
mix(color1, color2, t)        // interpolate (Oklab default)
anim_color_lerp_oklab(a, b, t) // explicit
```

### Gradient Stops
```anim
stops = [#FF0000, #FFFF00, #00FF00]
.fill_gradient_stops(stops, 3, p0, p1, false, 0)
```

---

## Rate Functions (Easing)

```anim
rate: linear
rate: smooth                  // smootherstep (default)
rate: double_smooth
rate: rush_into
rate: rush_from
rate: there_and_back
rate: there_and_back_pause
rate: wiggle
rate: lingering
rate: running_start
rate: ease_out_back
rate: ease_in_out_cubic
rate: spring                  // damped spring
rate: sigmoid                 // Manim-compatible smooth
rate: smootherstep            // explicit
rate: ease_in_out_back
```

---

## Operators & Expressions

### Arithmetic
```anim
+  -  *  /  ^                 // power: 2^3 = 8
```

### Vector / Tuple
```anim
v = (1.0, 2.0)                // 2D
v = (1.0, 2.0, 3.0)           // 3D
v.x, v.y, v.z                 // components
v1 + v2, v1 - v2              // component-wise
v * scalar, v / scalar        // scalar multiply/divide
norm(v)                       // length
```

### Math Functions
```anim
sin(x)    cos(x)    tan(x)
asin(x)   acos(x)   atan(x)   atan2(y, x)
exp(x)    log(x)    // natural log
abs(x)    // NOT available
min(a,b)  max(a,b)  clamp(x, min, max)
floor(x)  ceil(x)  round(x)  // NOT available
sqrt(x)   // NOT available - use x^0.5
pow(x, y) // use x^y
```

### Color
```anim
#RRGGBB
#RRGGBBAA
mix(c1, c2, t)
```

### Conditional (ternary not available)
```anim
// Use math tricks
step(x) = 0.5 + 0.5 * sin(100*x)  // approximation
```

---

## CLI Reference

```bash
# Interactive preview
./build/bin/anim_dsl script.anim

# Single frame PNG
./build/bin/anim_dsl script.anim --shot out.png --time 2.5

# Video export (requires Lavapipe for headless)
VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json \
./build/bin/anim_dsl script.anim --video out.mp4 --fps 60 --width 1280 --height 720 --blur 2

# Options
--shot <path>       # PNG output
--time <sec>        # time for --shot
--video <path>      # MP4 output
--gif <path>        # GIF output
--sections <dir>    # export timeline sections
--transparent       # alpha background
--audio <path.wav>  # audio track for video
--lowres            # 854x480 @30fps, blur=1
--width <px>        # override width
--height <px>       # override height
--fps <n>           # override FPS
--blur <n>          # motion blur samples
--validate <0|1>    # Vulkan validation
--watch             # hot reload (via anim_dsl_watch)
```

### Hot Reload (Development)
```bash
./anim_dsl_watch script.anim --watch
# Edit script → save → window auto-replaces
```

---

## Complete Examples

### Example 1: Unit Circle
```anim
scene { bg: #000000, tonemap: agx, fps: 60 }

t := 0.0
angle := 0.0
x := cos(angle)
y := sin(angle)

ax = axes(x: -1.5..1.5:0.5, y: -1.5..1.5:0.5, size: (8,8)).pos(0,0)
circle = circle(1).pos(0,0).stroke(#38BDF8, 2).fill(#00000000)
radius = arrow((0,0), (x,y)).color(#F9E26B).stroke(3).glow(0.3)
pt = dot(pos: (x,y), r: 0.1).fill(WHITE).glow(1)
trail = traced_path(pt, #F9E26B, 2, 120)

play(1s) { write(text("Unit Circle", 0.4).pos(0,3).fill(WHITE)); create(ax, circle); grow(radius, pt) }
play(4s, rate: linear) { angle -> 2*PI; show(trail) }
```

### Example 2: Vector Addition
```anim
scene { bg: #000000, tonemap: agx, fps: 60 }

v1 = (2, 1)
v2 = (-1, 2)
sum = (v1.x+v2.x, v1.y+v2.y)

a1 = arrow((0,0), v1).color(#38BDF8).stroke(4).glow(0.3)
a2 = arrow((0,0), v2).color(#FB7185).stroke(4).glow(0.3)
a2_tip = arrow(v1, sum).color(#FB7185).stroke(3).dash(8,4)
sum_a = arrow((0,0), sum).color(#F9E26B).stroke(5).glow(0.5)

ax = axes(x: -3..3:1, y: -2..4:1, size: (10,8)).pos(0,0)

play(1s) { write(text("Vector Addition", 0.4).pos(0,3.2).fill(WHITE)); create(ax); grow(a1, a2) }
play(1.5s) { grow(a2_tip); grow(sum_a) }
```

### Example 3: Morphing with Linear Combination
```anim
scene { bg: #000000, tonemap: agx, fps: 60, blur: 2 }

t := 0.0
a := 0.0
b := 0.0

v1 = (2, 1)
v2 = (-1, 2)
combo_x := a*v1.x + b*v2.x
combo_y := a*v1.y + b*v2.y

a_vec = arrow((0,0), (a*v1.x, a*v1.y)).color(#38BDF8).stroke(3)
b_vec = arrow((a*v1.x, a*v1.y), (combo_x, combo_y)).color(#FB7185).stroke(2.5).dash(6,4)
combo = arrow((0,0), (combo_x, combo_y)).color(#A78BFA).stroke(4).glow(0.4)

ax = axes(x: -4..4:1, y: -3..3:1, size: (10,8)).pos(0,0)

play(1s) { write(text("Linear Combinations", 0.4).pos(0,3).fill(WHITE)); create(ax); grow(a_vec, b_vec) }
play(2s) { a -> 1.5; b -> 0.5; grow(b_vec, combo) }
play(1.5s) { a -> -1; b -> 2 }
play(1.5s) { a -> 2; b -> -1 }
```

### Example 4: Spanning Plane (Grid)
```anim
scene { bg: #000000, tonemap: agx, fps: 60 }

v1 = (2, 1)
v2 = (-1, 2)

// Generate grid dots manually (no loops in DSL)
g00 = dot(pos: (0*v1.x+0*v2.x, 0*v1.y+0*v2.y), r: 0.05).fill(#5280C766)
g10 = dot(pos: (1*v1.x+0*v2.x, 1*v1.y+0*v2.y), r: 0.05).fill(#5280C766)
g01 = dot(pos: (0*v1.x+1*v2.x, 0*v1.y+1*v2.y), r: 0.05).fill(#5280C766)
g11 = dot(pos: (1*v1.x+1*v2.x, 1*v1.y+1*v2.y), r: 0.05).fill(#5280C766)
g_10 = dot(pos: (-1*v1.x+0*v2.x, -1*v1.y+0*v2.y), r: 0.05).fill(#5280C766)
g_01 = dot(pos: (0*v1.x-1*v2.x, 0*v1.y-1*v2.y), r: 0.05).fill(#5280C766)
// ... add more manually

span = polygon((0,0), (3*v1.x, 3*v1.y), (3*v1.x+3*v2.x, 3*v1.y+3*v2.y), (3*v2.x, 3*v2.y))
    .fill(#A78BFA22).stroke(#A78BFA, 2)

play(1s) { create(span); grow(g00, g10, g01, g11, g_10, g_01) }
```

### Example 5: 3D Surface
```anim
scene { bg: #000000, tonemap: agx, fps: 60, blur: 2, aberration: 0.3 }

t := 0.0

s = surface3d(
    (u, v) => (u - u^3/3 + u*v^2, v - v^3/3 + v*u^2, u^2 - v^2),
    u: -2..2, v: -2..2, nu: 50, nv: 50
).stroke(#5280C744, 0.5).wireframe(10, 0.15)

cam = camera(pos: (0,0,12), target: (0,0,0), fov: 35)

play(1s) { create(s); camera -> cam }
play(8s, rate: linear) { t -> 8.0 }
```

---

## Quick Reference Card

| Category | Syntax |
|----------|--------|
| **Tracker** | `name := 0.0` |
| **Variable** | `name = value` |
| **Function** | `fn f(x) { return x*2 }` |
| **Vector** | `(x, y)` or `(x, y, z)` |
| **Color** | `#RRGGBB` or `#RRGGBBAA` |
| **Math** | `sin`, `cos`, `exp`, `^` |
| **Create** | `create(obj)` |
| **Animate** | `play(2s) { t -> 1 }` |
| **Easing** | `rate: smooth` |
| **Position** | `.pos(x, y)` |
| **Color** | `.fill(RED).stroke(WHITE, 2)` |
| **Camera** | `camera -> camera(pos: (0,0,10))` |

---

## Common Pitfalls

| Problem | Solution |
|---------|----------|
| `sqrt` not found | Use `x^0.5` or `x*x` |
| `abs` not found | Use `x < 0 ? -x : x` (not supported) — use `x^2^0.5` |
| `for` loops | Not supported — write manually |
| Arrays | Not supported — use individual variables |
| Ternary `? :` | Not supported — use math tricks |
| Tracker not animating | Use `:=` not `=` |
| Window won't close | Use `anim_dsl_watch --watch` (kills process group) |
| GPU OOM | Reduce `samples`, `nu`, `nv`; use `--width 640 --height 360` |

---

## File Locations

```
/home/lk/mu_anim/mu_anim/
├── anim_dsl                 # CLI binary
├── anim_dsl_watch           # Hot reload wrapper
├── examples/
│   ├── template.anim        # Starter template
│   ├── calculus_tangent.anim
│   ├── uniform_circular_motion.anim
│   ├── reveal_gallery.anim
│   └── ...                  # More examples
├── LEARN_ANIMATION.md       # Tutorial
└── DSL_REFERENCE.md         # This file
```

---

*Generated for mu_anim DSL v1.0*