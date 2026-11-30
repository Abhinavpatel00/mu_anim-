# Learning to Animate with mu_anim

This guide teaches you how to create mathematical animations using the `.anim` DSL.

## Quick Start

```bash
# 1. Build the tools
make -j4 all examples

# 2. Preview an animation interactively
./build/bin/anim_dsl examples/calculus_tangent.anim

# 3. Render a frame
./build/bin/anim_dsl examples/calculus_tangent.anim --shot frame.png --time 2.0

# 4. Render a video
VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json \
  ./build/bin/anim_dsl examples/calculus_tangent.anim --video out.mp4 --fps 30 --width 640 --height 360 --blur 1
```

## Animation Structure

Every `.anim` file has this structure:

```anim
// 1. SCENE CONFIGURATION
scene {
    bg: #000000 -> #030712,    // background (gradient or solid)
    tonemap: agx,              // color grading: agx|aces|reinhard|hable|none
    fps: 60,                   // frames per second
    blur: 2,                   // motion blur samples
    aberration: 0.2,           // chromatic aberration
    grain: 0.001               // film grain
}

// 2. VARIABLES & TRACKERS (reactive - auto-update!)
t := 0.0          // regular variable (use in expressions)
x := 1.0          // tracker - animate with `x -> 5.0` in play blocks
f(x) = x * x      // function definition

// 3. OBJECTS (created immediately, styled fluently)
circle = circle(1.0)
    .pos(2, 3)              // position
    .fill(BLUE, 0.8)        // fill color + opacity
    .stroke(WHITE, 2.5)     // stroke color + width
    .dash(10, 5, 0)         // dash, gap, offset
    .glow(0.5)              // bloom effect
    .scale(1.2)             // scale
    .rotate(PI/4)           // rotation
    .z_index(10)            // layer order

// 4. ANIMATION TIMELINE
play(2s) {                    // duration
    create(circle)            // reveal geometry
    write(text)               // stroke reveal + fill fade
    fade_in(obj)              // fade in
    grow(obj)                 // scale from center
    obj -> target_value       // animate tracker
}

play(1s, rate: smooth) {     // with easing
    // parallel animations
}
```

## Core Concepts

### 1. Reactive Trackers (`:=`)

Trackers are the heart of animation. They automatically update dependent objects:

```anim
// Define trackers
angle := 0.0
radius := 1.0

// Use in expressions - they auto-update!
x := radius * cos(angle)
y := radius * sin(angle)

point = dot(pos: (x, y), r: 0.1).fill(RED)

// Animate in timeline
play(3s, rate: smooth) {
    angle -> 2 * PI
    radius -> 2.0
}
```

### 2. Geometry Primitives

```anim
// 2D shapes
circle(radius)
rect(width, height)
rounded_rect(w, h, corner_r)
polygon((x1,y1), (x2,y2), ...)
regular_polygon(sides, radius)
star(points, r_outer, r_inner)
ellipse(w, h)
arc(radius, start_angle, angle)
line(a, b)
arrow(a, b, tip_len, tip_width)

// Text & math
text("string", height)
tex(`\frac{1}{2}`, size)        // LaTeX
$inline math$                   // inline Typst

// Graphing
axes { x: -2..2:1, y: -1..1:1, size: (5,4), ticks: true }
plot = ax.plot(x => sin(x), x: -PI..PI, samples: 100)

// 3D
sphere(radius, u_steps, v_steps)
torus(R, r, u, v)
polyhedron(index, radius)  // 0=tetra, 1=cube, 2=octa, 3=dodec, 4=icosa
parametric_curve(t => (x,y,z), t_min, t_max, samples)
surface3d((u,v) => (x,y,z), u: min..max, v: min..max, nu: N, nv: N)
```

### 3. Animation Primitives

```anim
// Reveals
create(obj)           // stroke draws, fill follows
uncreate(obj)         // reverse
write(obj)            // stroke reveal + fill fade
draw_border_then_fill(obj)
draw_stroke(obj)
draw_fill(obj)
fill_fade(obj)

// Transforms
fade_in(obj, shift, scale)
fade_out(obj, shift, scale)
grow(obj)             // scale from center
grow_from_center(obj)
grow_from_edge(obj, direction)
shrink_to_center(obj)
move_to(obj, position)
shift(obj, delta)
scale(obj, factor)
rotate(obj, angle, axis)
set_color(obj, color)
set_opacity(obj, opacity)

// Camera
camera -> camera(pos: (x,y,z), target: (x,y,z), fov: 45)
camera -> default
```

### 4. Timeline Control

```anim
// Sequential
play(1s) { create(a) }
play(1s) { create(b) }

// Parallel (same block)
play(1s) { create(a); create(b) }

// Staggered
play(2s, lag: 0.1) { create(a); create(b); create(c) }

// At specific time
at(3.5s) { create(obj) }

// Wait
wait(1s)

// Rate functions
play(2s, rate: smooth)       // smoothstep
play(2s, rate: linear)
play(2s, rate: spring)       // damped spring
play(2s, rate: ease_out_back)
play(2s, rate: sigmoid)      // Manim-compatible smooth
```

## Complete Example: Vector Addition

```anim
// vector_addition.anim
scene {
    bg: #000000 -> #030712,
    tonemap: agx,
    fps: 60,
    blur: 1
}

// Vectors
v1 = (2.0, 1.0)
v2 = (-1.0, 2.0)
sum = (v1.x + v2.x, v1.y + v2.y)

O = (0.0, 0.0)

// Arrows
a1 = arrow(O, v1).color(#38BDF8).stroke(4).glow(0.3)
a2 = arrow(O, v2).color(#FB7185).stroke(4).glow(0.3)
a2_tip = arrow(v1, sum).color(#FB7185).stroke(3).dash(8,4)
sum_a = arrow(O, sum).color(#F9E26B).stroke(5).glow(0.5)

// Labels
l1 = text("v₁", 0.3).pos(v1.x+0.2, v1.y+0.2).fill(#38BDF8)
l2 = text("v₂", 0.3).pos(v2.x-0.5, v2.y+0.2).fill(#FB7185)
ls = text("v₁+v₂", 0.3).pos(sum.x+0.3, sum.y+0.3).fill(#F9E26B)

// Axes
ax = axes(x: -3..3:1, y: -2..4:1, size: (10, 8)).pos(0, 0)

// Animation
play(1s) {
    write(text("Vector Addition", 0.4).pos(0, 3.2).fill(WHITE))
    create(ax)
    grow(a1, a2)
    fade_in(l1, l2)
}

play(1.5s) {
    grow(a2_tip)
    grow(sum_a)
    fade_in(ls)
}

play(2s) {
    // Done - hold
}
```

## Step-by-Step Workflow

### 1. Plan Your Animation
```
[Concept] → [Key frames] → [Objects needed] → [Tracker variables]
```

### 2. Write the DSL
```bash
# Create file
nano examples/my_animation.anim
```

### 3. Test Iteratively
```bash
# Quick frame check
./build/bin/anim_dsl examples/my_anim.anim --shot test.png --time 1.0

# Interactive preview (best for timing)
./build/bin/anim_dsl examples/my_anim.anim
# Controls: Space=play/pause, Left/Right=scrub, 1/2/4=speed
```

### 4. Render Final
```bash
./build/bin/anim_dsl examples/my_anim.anim --video final.mp4 --fps 60 --width 1280 --height 720 --blur 2
```

## Pro Tips

### Use Functions for Reusable Math
```anim
fn rotate(x, y, angle) {
    return (x*cos(angle) - y*sin(angle), x*sin(angle) + y*cos(angle))
}

fn lerp(a, b, t) {
    return a + (b - a) * t
}
```

### Color Constants
```anim
WHITE, BLACK, BLUE, RED, GREEN, YELLOW, TEAL, PURPLE, PINK, GOLD
BLUE_A..E, RED_A..E, GREEN_A..E, YELLOW_A..C, GREY_A..D
#RRGGBB     // hex colors
#RRGGBBAA   // with alpha
```

### Compose Reveals
```anim
// Custom reveal effect
my_reveal = compose(
    reveal_path(channels: "stroke"),
    reveal_wavefront(origin: (0,0), channels: "fill", softness: 0.1)
)

play(2s) { apply_effect(my_reveal, shape1, shape2) }
```

### Debug with Text
```anim
debug_val = decimal(tracker_name, 2).pos(0, -3).fill(YELLOW)
play(2s) { tracker_name -> 5.0 }
```

## Common Patterns

### Moving Point on Curve
```anim
t := 0.0
x := cos(t)
y := sin(t)
point = dot(pos: (x, y), r: 0.1).fill(RED)
trail = traced_path(point, RED, 2.0, 100)

play(4s, rate: linear) { t -> 2*PI }
```

### Morphing Between Shapes
```anim
t := 0.0
// Interpolate between circle and square
x := cos(t) * (1-t) + square_x(t) * t
y := sin(t) * (1-t) + square_y(t) * t
```

### Oscillating Values
```anim
amp := 2.0
freq := 1.0
y := amp * sin(freq * t * 2 * PI)
```

### Camera Orbit
```anim
cam_start = camera(pos: (0,0,10), target: (0,0,0))
cam_orbit = camera(pos: (8,5,8), target: (0,0,0))
play(4s) { camera -> cam_orbit }
```

## Troubleshooting

| Error | Fix |
|-------|-----|
| `unknown function` | Check function name (no `sqrt`, `tanh` - use `^0.5`, `sin` instead) |
| `expected ':'` | Check config bag syntax: `scene { key: val, ... }` |
| `unsupported types for '->'` | Only animate trackers (`:=`), not regular variables (`=`) |
| GPU memory full | Reduce `samples`, `nu`, `nv`; lower resolution |

## Learn by Example

Study these built-in examples:
```bash
./build/bin/anim_dsl examples/calculus_tangent.anim      # Basic math + reactive
./build/bin/anim_dsl examples/uniform_circular_motion.anim # 3D + reactive kinematics
./build/bin/anim_dsl examples/reveal_gallery.anim        # Composable reveals
./build/bin/anim_dsl examples/linear_algebra_beautiful.anim # Matrix transformations
```

## Next Steps

1. **Copy** `examples/calculus_tangent.anim` to `examples/my_first.anim`
2. **Modify** one thing at a time
3. **Test** with `--shot` after each change
4. **Read** `docs/SCRIPT_DESIGN_BRIEF.md` and `docs/REVEALS.md`
5. **Experiment** with the vector animation I created!

The key insight: **trackers (`:=`) + expressions + `play { tracker -> value }`** = 90% of what makes animations work.