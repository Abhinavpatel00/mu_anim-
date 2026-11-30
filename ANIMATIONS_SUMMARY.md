# mu_anim Animations Summary

## Working DSL Animations (Tested & Rendering)

| Animation | Description | Duration | Status |
|-----------|-------------|----------|--------|
| `calculus_tangent.anim` | Secant → tangent line (built-in) | 8.2s | ✓ |
| `uniform_circular_motion.anim` | Uniform circular motion derivation (built-in) | 9.7s | ✓ |
| `fourier_epicycles.anim` | Fourier series as rotating epicycles | 21.8s | ✓ |
| `epitrochoids.anim` | Spirograph curves (epi/hypotrochoids) | 43.5s | ✓ |
| `fourier_transform.anim` | Time⇄Frequency duality with phasors | 32.5s | ✓ |
| `strange_attractors.anim` | Lorenz, Rössler, Aizawa attractors | 24.5s | ✓ |
| `navier_stokes_2d.anim` | 2D vortex dipole evolution | 43.5s | ✓ |
| `riemann_zeta.anim` | Riemann zeta function & zeros | 50.0s | ✓ |
| `dsl_3d_showcase.anim` | 3D primitives (sphere, torus, polyhedra, surfaces) | 33.5s | ✓ |
| `special_relativity.anim` | Minkowski spacetime & Lorentz transforms | 33.5s | ✓ |

## Animations with Issues

| Animation | Issue |
|-----------|-------|
| `quantum_tunneling.anim` | GPU memory exhaustion (too many samples/complex expressions) |
| `hopf_fibration.anim` | C-style syntax (loops, arrays, complex lambdas) |
| `moebius_transforms.anim` | C-style syntax |
| `polyhedra_morph.anim` | C-style syntax |
| `double_pendulum_chaos.anim` | C-style syntax |
| `wave_equation.anim` | C-style syntax |
| `julia_sets.anim` | C-style syntax |
| `surface_gallery.anim` | C-style syntax |
| `geometric_algebra.anim` | Uses `arrow3d`, `dot3d` (C API only) |
| `diff_geometry.anim` | Uses `arrow3d`, `dot3d` (C API only) |
| `lie_groups.anim` | Uses `set_wireframe` (should be `.wireframe()`) |

## DSL vs C API Capabilities

### DSL Supported (Works in `.anim` files)
- **2D Primitives**: `circle`, `rect`, `line`, `arrow`, `dot`, `text`, `polygon`, `star`, `regular_polygon`, `ellipse`, `arc`, `sector`, `brace`, `bezier`, `bezier_curve`
- **Axes/Plots**: `axes`, `number_plane`, `plot`, `animated_stream_lines`, `implicit_plot`, `contour_plot`
- **3D Primitives**: `sphere(radius, u, v)`, `torus(R, r, u, v)`, `polyhedron(index, radius)` (index: 0=tetra, 1=cube, 2=octa, 3=dodec, 4=icosa), `cube(side)`
- **3D Curves**: `parametric_curve(t => (x,y,z), t_min, t_max, samples)`
- **3D Surfaces**: `surface3d((u,v) => (x,y,z), u: min..max, v: min..max, nu: N, nv: N)` - simple lambdas only
- **Styling**: `.stroke()`, `.fill()`, `.glow()`, `.dash()`, `.wireframe(density, alpha)`, `.roughness()`, `.checkerboard()`, `.pos()`, `.rot()`, `.scale()`
- **Math**: `sin`, `cos`, `exp`, `^` (power), `+`, `-`, `*`, `/`, `tanh` ❌, `sqrt` ❌, `abs` ❌
- **Reactive**: `:=` bindings, trackers animate with `->`
- **Timeline**: `play()`, `lagged()`, `sequence()`, `at()`, `wait()`, `rate:`
- **Camera**: `camera(pos:, target:, fov:, ortho_blend:)`

### C API Only (Not in DSL)
- **3D Vectors**: `arrow3d`, `line3d`, `dot3d`, `axes3d`
- **Complex 3D**: `surface3d` with color function, `surface3d` with statement blocks
- **Physics**: `anim_phys_*` (RK4, springs, pendulums, waves, charges, lenses)
- **CS**: `anim_cs_*` (arrays, sorting, linked lists, trees, FSMs, logic gates, neural nets)
- **Geometry**: `anim_bool_op`, `anim_convex_hull`, `anim_voronoi`, `anim_traced_path`
- **Text**: `anim_paragraph`, `anim_code`, `anim_table`, `anim_graph_network`
- **Math**: `anim_matrix`, `anim_tex_parts`, `anim_tex_diff`
- **Control**: Loops, arrays, conditionals, complex functions

## Render Commands

```bash
# Static frame (1280x720 default)
./build/bin/anim_dsl examples/fourier_epicycles.anim --shot frame.png --time 2.0

# Static frame (custom resolution)
./build/bin/anim_dsl examples/epitrochoids.anim --shot frame.png --time 2.0 --width 640 --height 360

# Video export (headless with Lavapipe)
VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json \
  ./build/bin/anim_dsl examples/fourier_epicycles.anim --video out.mp4 --fps 30 --width 640 --height 360 --blur 1

# Interactive preview
./build/bin/anim_dsl examples/riemann_zeta.anim
```

## Building

```bash
make -j4 all examples
make check
```

## GPU Memory Tips

- Reduce `samples` in `plot` and `parametric_curve`
- Reduce `nu`, `nv` in `surface3d`
- Use lower resolution for shots: `--width 640 --height 360`
- Avoid extremely complex expressions in lambdas