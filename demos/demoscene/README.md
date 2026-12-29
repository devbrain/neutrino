# Neutrino Demoscene Gallery: The Bas van Gaalen Collection

> **An Educational C++20 Reconstruction of Classic 1990s MS-DOS Demoscene Graphics using the `euler` Math Library and the Neutrino Game Engine.**

---

## 1. Historical Context: The Golden Age of PC Demos (1994–1995)

In 1994, personal computing was undergoing a revolution. The IBM PC compatible—historically seen as a dull office spreadsheet machine—became a hotbed of real-time computer graphics, fueled by the demoscene culture that migrated from Commodore 64 and Commodore Amiga to MS-DOS.

One of the most prolific and influential figures of this era was Dutch demo coder **Bas van Gaalen** (Fidonet node `2:285/213.8`, *Brain Made Productions*). In 1994–1995, he released **GFXFX2**, a landmark public-domain archive of over 100 graphics routines written in Borland Turbo Pascal and 16-bit x86 inline assembly. His collection demystified cutting-edge techniques seen in iconic demos like Future Crew's *Second Reality* (1993) and Nova's *Catch That Cow*, teaching a whole generation of programmers how to push 386 and 486 PCs to their absolute limits.

### The Hardware Reality of MS-DOS VGA

In 1994, coders had no 3D hardware acceleration, no programmable shaders, and no floating-point units on standard CPUs (the 386 and 486SX lacked a hardware FPU). Every pixel had to be calculated on the CPU and written into video RAM before the monitor's electron beam drew the next frame:

- **VGA Mode 13h ($320 \times 200$ pixels, 8-bit indexed):** Linear memory mapped at physical address `$A000:0000` (64,000 bytes).
- **256-Color DAC Palette:** The video card DAC (Digital-to-Analog Converter) mapped each 8-bit pixel value ($0..255$) to a 6-bit RGB triple ($0..63$). Hardware color cycling and palette fading were done by rewriting ports `0x3C8` / `0x3C9` rather than redrawing pixels.
- **70 Hz CRT Refresh & Vertical Blanking:** Programs polled I/O port `0x3DA` (bit 3) to wait for the CRT electron beam to travel from the bottom of the tube back to the top (`vretrace`), avoiding screen tearing.
- **Fixed-Point Math & Lookup Tables:** Trigonometry (`sin`, `cos`) was precomputed into 256-element or 360-element integer lookup tables (`sintab`, `ptab`) to bypass slow math operations.

---

## 2. The Pedagogical Mission: Modernizing with `euler` and Neutrino

While the 1994 routines were triumphs of optimization, their underlying mathematical brilliance was frequently obscured by 16-bit register allocations (`dx`, `ax`, `di`, `cx`), segmented memory addresses (`mem[seg:ofs]`), and hardcoded table lookups.

The **Neutrino Demoscene Gallery** ports these routines into expressive, modern **C++20** with two foundational goals:
1. **Mathematical Clarity via `euler`**: Reveal the clean geometry and algebraic formulas underlying each effect.
2. **Engine Architecture via Neutrino**: Demonstrate how retro software-rendering techniques and modern hardware-accelerated vector drawing live harmoniously inside a modern engine.

### How `euler` Transforms Demoscene Math

The [`euler`](https://github.com/devbrain/euler) mathematics library is deeply integrated into every scene:

| 1994 DOS Technique | Why It Was Done That Way | Modern `euler` Equivalent | Educational Benefit |
| :--- | :--- | :--- | :--- |
| `stab[angle mod 255]` | Trig tables avoided 386 FPU penalties. | `euler::degree<float>`, `euler::radian<float>` | **Type safety**: Angle arithmetic is explicit. Radians and degrees can never be accidentally mixed or misused. |
| Ad-hoc integers `x, y, z` | Grouping data in structs had compiler overhead. | `euler::vec2<float>`, `euler::vec3<float>` | Clean vector algebra (`+`, `-`, `*`, `dot`, `cross`, `normalize`). |
| Manual Euler rotation matrices | Trig lookups multiplied across 3 Euler angles. | `euler::quaternion<float>` | **No Gimbal Lock**: Quaternions provide smooth, artifact-free 3D spherical rotations with SLERP interpolation. |
| Nested polar loops | Manual conversion: $x = r \cos \theta$, $y = r \sin \theta$. | `euler::dda::make_polar_curve` & coord transforms | Unifies mathematical definition of polar curves with raster iterators. |

### How Neutrino Powers the Presentation

- **`vga_canvas` (Faithful Software Framebuffer):**
  A modern, high-performance C++ implementation of the Mode 13h display model. It maintains a $320 \times 200$ 8-bit index buffer alongside a 256-color DAC palette. It supports genuine palette cycling and color arithmetic (`add`, `blend`, `dim`), then uploads the buffer to a streaming texture for single-draw-call presentation with crisp pixel scaling.
- **`text_mode_canvas` (Emulated VGA Text Screen):**
  The text modes behind the 1994 scrollers: 80x25 or 80x50 character cells scanned out to $640 \times 400$ pixels, with video memory, a redefinable character generator built from the BIOS fonts, and the registers the scrollers programmed — start address, pel panning, line compare, horizontal blanking, the blinking cursor, the attribute palette and a DAC a horizontal-retrace hook can rewrite between scanlines.
- **Modern Vector Primitives:**
  For 3D wireframe scenes, stars, and UI gizmos, the gallery uses Neutrino's sub-pixel anti-aliased primitives (`draw_line_aa`, `draw_circle_fill`), elevating vintage demoscene visuals to silky smooth modern displays.
- **Deterministic Fixed-Timestep Loop:**
  Neutrino's `fixed_update(dt, in)` provides frame-rate-independent simulation, ensuring smooth physics and rotations regardless of whether your monitor runs at 60 Hz, 144 Hz, or 240 Hz.

---

## 3. Catalog of Featured Effects

### 1. Comanche Voxel Space (`VOXEL.PAS`)
- **Author:** Jeroen Bouwens & Bas van Gaalen (1994)
- **Math Principle:** Midpoint displacement fractal plasma landscape raymarched forward from screen bottom to horizon using an occlusion horizon buffer (`oldy[320]`).
- **Equation:** Height scaling with perspective divide: $y_{\text{screen}} = y_0 - \frac{H(u, v) \cdot S_v}{256}$.
- **Modern Twist:** Procedural plasma generated into a continuous heightfield; interactive camera altitude, roll, and pitch controls.

### 2. The Second Reality Wormhole (`WORMHOLE.PAS`)
- **Author:** Bas van Gaalen (1994), homage to Future Crew (1993)
- **Math Principle:** Polar coordinate tunnel rendering. Concentric circles with radius $r \in [10, 220]$ centered on dual harmonic Lissajous orbits:
  $$x_c(t) = A_x \cos(\omega_x t), \quad y_c(t) = A_y \sin(\omega_y t)$$
- **Modern Twist:** Expressed through `euler::radian<float>` and polar angle sweeps, with smooth anti-aliased depth shading.

### 3. Translucent Shaded Bobs (`SHADEBOB.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Additive pixel accumulation. Instead of overwriting screen pixels, translucent stamp kernels add color values to the target buffer:
  $$P(x, y) \leftarrow (P(x, y) + K(u, v)) \pmod{64}$$
  Moving along dual sine paths, the bobs weave glowing, translucent ribbons that accumulate over time.
- **Modern Twist:** Implemented on both `vga_canvas` (authentic 8-bit palette accumulation) and modern floating-point additive blending.

### 4. 3D Rotating Polyhedra & Sphere (`ROTATE1.PAS` & `ROT3.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 3D coordinates rotated in space and projected to 2D screen coordinates using perspective projection:
  $$x' = x_c + \frac{x \cdot D}{z + z_0}, \quad y' = y_c + \frac{y \cdot D}{z + z_0}$$
- **Modern Twist:** Rotated using `euler::quaternion<float>::from_axis_angle()`, avoiding Euler angle gimbal lock, and rasterized with crisp anti-aliased lines (`draw_line_aa`).

### 5. Sine Plasma (`PLASMA1.PAS`, `PLASMA.PAS` & `PLASMA2.PAS`)
- **Author:** Bas van Gaalen (1994–1995); the four-wave plasma is the gallery's own
- **Math Principle:** Bas's table plasma looks a sine table up by a sine table: a row is a sine table shifted by $S_1[y + i]$, a column is a cosine table shifted by $S_1[j]$, and the cell is their sum:
  $$c(x, y) = \left(S_1\left[x + S_1[y + i]\right] + S_2\left[y + S_1[j]\right]\right) \bmod 255, \quad S_1[n] = \operatorname{round}\left(128 \sin\tfrac{2\pi n}{255}\right) + 128$$
  with $i$ falling by 1 a retrace and $j$ rising by 2 (`PLASMA1`) or 1. A table entry is a byte, so the peaks that round to 256 wrap to 0, as in the programs. Each byte written lights four pixels, the VGA unchained with all four planes on, and the CRTC's maximum scan line makes a row of cells 7, 5 or 2 scanlines tall.
- **Modern Twist:** <kbd>Space</kbd> cycles four plasmas, a source each, the first three at the original's 70 retraces a second: `PLASMA1` over the whole screen in 80×57 cells, `PLASMA` in a 70×31 window, `PLASMA2`'s assembler in a 70×150 window (it shifts the cosine column by $S_2[j]$, not $S_1[j]$, and its sums wrap at 256), and the gallery's own: four sine fields $\sin(k_1 x + \phi_1) + \sin(k_2 y + \phi_2) + \sin(k_3(x + y) + \phi_3) + \sin(k_4 r - \phi_4)$ through a rotating palette (<kbd>P</kbd>, <kbd>←</kbd>/<kbd>→</kbd>, <kbd>R</kbd>). The raster time the programs show in the border is not shown.

### 6. Spherical Refraction Lens (`LENS.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 2.5D optical refraction simulation. A precomputed hemispherical displacement vector field:
  $$\Delta \vec{p} = \vec{p} \cdot \left(1 - \frac{z}{\text{radius}}\right), \quad z = \sqrt{R^2 - x^2 - y^2}$$
  sweeps across the background, bending pixels behind it.
- **Modern Twist:** Interactive mouse/keyboard movement over dynamic procedural backdrops.

### 7. Warp Perspective Starfield (`STARS.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 3D star coordinates with exponential speed acceleration, perspective projection, and depth-cued brightness based on $1 / z$.
- **Modern Twist:** Rendered using `euler::vec3<float>` with velocity vector streaks.

### 8. Convection Fire (`3D_FCUBE.PAS` & `firecube.cpp`)
- **Author:** Bas van Gaalen (1994) and Johan Gardhage (retro-demoeffects); the convection fire is the gallery's own
- **Math Principle:** Two cubes set on fire, each burning through a filter that carries colours up a screen never cleared. Bas's `3D_FCUBE` fills its faces: his `u_3d` unit turns the corners in integer steps of $\tfrac{1}{256}$ turn, projects them through an eye 200 units away, sorts the faces by the mean depth $\bar z$ of their corners and fills them far to near in colour $200 + 2\bar z$, then fades
  $$c(x, y) \leftarrow \frac{c(x, y) + c(x - 2, y + 1) + c(x + 1, y + 1) + c(x, y + 2)}{4} - 1$$
  over columns 65 to 269 of rows 0 to 174, the palette running from yellow and orange through purple and blue to black. Gardhage's `firecube` draws a wireframe: his RETRO library turns the model 2 radians a second about each axis in float, draws each edge with every pixel in colour $80 + \text{RANDOM}(100)$, then blurs each pixel, in place, to the mean of the 2 beside it and the 3 under it on each of the next 2 rows, less 3 where the mean is above 3.
- **Modern Twist:** <kbd>Space</kbd> cycles three fires, a source each. `3D_FCUBE` in mode 13h, its `u_3d` and `u_vga` polygon read from the units the program links, drawn a frame a retrace (the program runs as fast as the machine does). `firecube` on the RETRO library's model pipeline, ported in its float arithmetic, at 60 frames a second (the first told 0 s, as the library's clock starts then), its random numbers glibc's from seed 1. Both are checked frame for frame against their programs, `3D_FCUBE` run in DOSBox and `firecube` built with the library. Then the gallery's own: a convection automaton $\text{heat}(x, y) = \max\left(0, \frac{h(x-1, y+1) + h(x, y+1) + h(x+1, y+1) + h(x, y+2)}{4} - \text{decay}\right)$ with wind (<kbd>Left</kbd>/<kbd>Right</kbd>), cooling (<kbd>Up</kbd>/<kbd>Down</kbd>), ignition bursts (<kbd>B</kbd>) and three emitters (<kbd>1</kbd>..<kbd>3</kbd>).

### 9. Rainbow Copper Bars (`COPPER5.PAS`)
- **Author:** Bas van Gaalen (1994); the metallic bars are the gallery's own
- **Math Principle:** A copper in text mode: DAC entry 0, the background and the border, rewritten on each of 350 scanlines. Bar $n$ is a ramp of one channel ($n \bmod 3$: red, green, blue), 64 lines up and 64 down, from a line on one sine, the bars 25 steps apart on it:
  $$\text{line}\left(s[t + 25n] + i\right)_n = i, \quad \text{line}\left(s[t + 25n] + 64 + i\right)_n = 63 - i, \quad s[t] = 112 + \operatorname{round}\left(105 \sin\tfrac{2\pi t}{255}\right)$$
  Where bars cross, their channels add up to the colours between: red and green to yellow, red and blue to magenta.
- **Modern Twist:** <kbd>Space</kbd> cycles two coppers, a source each: `COPPER5` on an emulated VGA text screen at the original's 70 retraces a second, a line's colour showing from the scanline after it as its blue reaches the DAC in the line's horizontal retrace, and the gallery's own metallic bars on independent sines $y_i(t) = y_{\text{mid}} + A_i \sin(\omega_i t + \phi_i)$ with cylindrical highlights, a perspective mirror floor (<kbd>M</kbd>) and three colour themes (<kbd>P</kbd>). The text DOS left on the screen behind `COPPER5` is not known: the screen shows clear, as after `CLS`, the cursor blinking at its top left.

### 10. DYPP Sinus Scroller (`SCR_DYPP.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Different-Y-Pixel-Position (DYPP) column modulation. Each vertical column $x$ of a horizontal text strip is displaced vertically by compound sine waves:
  $$y(x, t) = y_{\text{mid}} + A_1 \sin(k_1 x + \omega_1 t) + A_2 \cos(k_2 x + \omega_2 t)$$
- **Modern Twist:** Dynamic 8x8 BIOS font glyph rasterization, 24-pixel tall extruded ribbon with specular crest shading, drop shadow, and horizontal starfield drift.

### 11. Realtime Julia Fractal (`FRACTAL3.PAS` & `FRACZOOM.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Iterated complex quadratic mapping:
  $$z_{n+1} = z_n^2 + c, \quad z, c \in \mathbb{C}$$
  A point escapes to infinity if $|z_n|^2 = \text{norm}(z_n) > 4$.
- **Modern Twist:** Evaluated in **real time at 60+ FPS** using `euler::complex<float>`, with dynamic orbit parameter morphing $c(t)$, exponential zoom, interactive panning, classic presets (Douady's Rabbit, Frost Dendrite, Dragon, San Marco), and smooth VGA DAC palette cycling.

### 12. Sinusoidal Mesh Warp (`SINMAP.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 2D sinusoidal coordinate displacement field:
  $$x' = x + A_x \sin(k_y y + \omega t) + 0.35 A_x \cos(k_x x - \omega t)$$
  $$y' = y + A_y \cos(k_x x - \omega t) + 0.30 A_y \sin(k_y y + \omega t)$$
- **Modern Twist:** Real-time inverse mesh mapping with dynamic surface lighting / silk specular sheen derived from the wave slope derivative. Features 3 procedural patterns: authentic 1994 Dutch Flag, demoscene checkerboard, and concentric ripple bullseyes.

### 13. 3D Checkerboard Plane (`3DCHKBRD.PAS`)
- **Author:** Bas van Gaalen & Sean Palmer (1994)
- **Math Principle:** 3D parametric surface mesh with multi-axis rotation and dynamic surface wave displacement:
  $$\vec{v}' = q \cdot (u, v, z(u, v, t)) \cdot q^{-1}, \quad z(u, v, t) = A \sin(\omega_1 u + t) \cos(\omega_2 v + t)$$
- **Modern Twist:** Quaternions via `euler::quaternion<float>`, two-sided Lambertian diffuse lighting with face normals via `euler::cross()`, Painter's Algorithm depth sorting, and multiple wave deformation modes (flat plane, ripple wave, hyperbolic saddle).

### 14. Phosphor Lissajous Trails (`FADEPLOT.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** High-harmonic 3D parametric space curves with in-place framebuffer decay:
  $$x(t) = A_x \sin(\omega_x t + \phi_x), \quad y(t) = A_y \sin(\omega_y t), \quad z(t) = A_z \cos(\omega_z t)$$
  $$\text{pixel}(x, y, t) \leftarrow \max(0, \text{pixel}(x, y, t-1) - \text{decay})$$
- **Modern Twist:** Evaluated with `euler::vec3<float>` and `euler::quaternion<float>`, rendering 3D topological knots (Trefoil knot, 3:4:5 Lissajous ribbon, Torus knot, Figure-8) with simulated CRT phosphor persistence and authentic P1 Green, P3 Amber, and Cyan CRT phosphor palettes.

### 15. 3D Translucent Glass Polyhedra (`3D_TRANS.PAS` & `3D_HOLE.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Additive translucent polygon rasterization simulating tinted glass:
  $$I(x, y) \leftarrow \min(255, I_{\text{cur}}(x, y) + I_{\text{poly}})$$
  Faces are depth-sorted back-to-front using the Painter's Algorithm. Orientation is tracked with `euler::quaternion<float>`, and face normals are computed via `euler::cross()`.
- **Modern Twist:** Dynamic Fresnel edge brightening, multiple 3D glass geometries (Cube, Octahedron diamond, Hollow hexagonal torus), and switchable color tint themes (Emerald Cyan, Amethyst Ruby, Amber Gold).

### 16. 3D Sine Wave Dot Matrix Field (`DOTS1.PAS` & `DOTS2.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 850-particle vector dot matrix field modulated by multi-harmonic sinusoidal waves:
  $$\vec{P}_i(t) = q \cdot (x(i, t), y(i, t), z(i, t)) \cdot q^{-1}, \quad x, y, z = \sum A_k \sin(\omega_k i \pm t)$$
- **Modern Twist:** Multi-axis quaternion rotations, depth-cued $1/z$ perspective point magnification and halo scattering, simulated CRT phosphor decay persistence, and multiple field topologies (Undulating Ribbon, Torus Vortex, 3D Cube Grid).

### 17. Bouncing Physics Spheres (`BOUNCE.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Kinematic bouncing physics with gravity integration, velocity damping, and coefficient of restitution $e$:
  $$y(t) = y_0 + v t - \frac{1}{2} g t^2, \quad v' = -e \cdot v$$
  Volume-preserving squash & stretch deformation upon floor impact: $r_x \cdot r_y = R^2$.
- **Modern Twist:** Perspective elliptical ground shadow projection scaling with altitude, 3D spherical Lambertian diffuse shading with Blinn-Phong specular highlight, multiple interactive spheres, and variable gravity/restitution.

### 18. Electric Field Lines & Equipotential Contours (`FIELD.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Coulomb's law vector field numerical integration and scalar potential equipotential heatmap:
  $$\vec{E}(\vec{r}) = \sum q_i \frac{\vec{r} - \vec{r}_i}{|\vec{r} - \vec{r}_i|^3}, \quad V(\vec{r}) = \sum \frac{q_i}{|\vec{r} - \vec{r}_i|}$$
- **Modern Twist:** Real-time Runge-Kutta/Euler field line integration emerging from positive charges and terminating on negative charges, animated orbital charge dynamics, and scalar equipotential contour heatmap overlay.

### 19. Spiral & Twister (`SPIRAL.PAS` & `SCR_SPRL.PAS`)
- **Author:** Bas van Gaalen (1994–1995); the twister, polar spiral and ribbon are the gallery's own
- **Math Principle:** A scroll text turned on its side and strung along a sine: each column $x$ holds a row of the 8x8 ROM font, the rows moving a column left a retrace, and the row's 8 bits are drawn as 8 pixels from $x$ on, on the sine's scanline, so where the sine is flat the next columns cover most of them:
  $$\text{pixel}\left(x + k,\ s[x]\right) = \text{row}[x] \text{ bit } (7 - k) \ ?\ \text{colour} : 0$$
  `SPIRAL` keeps the sine still, $s[x] = 168 + \operatorname{round}\left(22 \sin\tfrac{5\pi x}{320}\right)$ over 2.5 periods; `SCR_SPRL` ("an oldy a-la Amiga") moves it a step a retrace, $s = 50 + \operatorname{round}\left(20 \sin\tfrac{4\pi (x + j)}{255}\right)$, clearing the last retrace's pixels first. Both colour a column light cyan where the sine's cosine is positive and cyan elsewhere.
- **Modern Twist:** <kbd>Space</kbd> cycles three spirals, a source each: `SPIRAL` and `SCR_SPRL` in mode 13h at the original's 70 retraces a second, quirks kept (`SPIRAL` never shows its text's last character; `SCR_SPRL` starts with its text's length byte, `;`), and the gallery's own (<kbd>M</kbd>: mode) — a Gouraud-shaded twisting column $\theta(y, t) = \omega t + y \cdot k_t + A \sin(k_w y)$, a logarithmic polar spiral vortex ($r = |z|, \theta = \arg(z)$ via `euler::complex<float>`) and a sine ribbon.

### 20. Radar Scope Sweep (`SWEEP.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 360-degree rotating polar beam with Bresenham line sweep, analog CRT phosphor persistence decay, and dynamic radar targets:
  $$x = x_0 + R \cos(\omega t), \quad y = y_0 + R \sin(\omega t), \quad I_{k+1} = \max(0, I_k - \delta)$$
- **Modern Twist:** Rotating beam with soft edge trails, concentric range rings, azimuth crosshairs, dynamic drifting target blips with heading vectors and illuminated phosphor decay trails, and multiple phosphor modes (P31 Green, P20 Amber, Sonar Blue).

### 21. 3D Vectorballs (`BOPS.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 3D vectorball structures (rotating cube, double helix, torus trefoil knot) rotated with `euler::quaternion<float>` and projected with perspective:
  $$\vec{P}'_i = q \cdot \vec{P}_i \cdot q^{-1}, \quad x_s = \frac{x D}{z + z_0}, \quad r_s = \frac{R D}{z + z_0}$$
- **Modern Twist:** Painter's Algorithm depth sorting for occlusion, perspective $1/z$ radius scaling, 3D spherical Lambertian diffuse + specular highlights, and switchable structures.

### 22. 2D Wave Equation Fluid Caustics (`water.cpp` / `symwater`)
- **Author:** Johan Gardhage & Tran / Renaissance (1990s Demoresearch)
- **Math Principle:** Numerical integration of 2D discrete wave equation finite difference approximation:
  $$h_{t+1}(x, y) = \left(\frac{h_t(x-1, y) + h_t(x+1, y) + h_t(x, y-1) + h_t(x, y+1)}{2} - h_{t-1}(x, y)\right) \cdot d$$
  Surface normal gradient $\nabla h = (\partial h / \partial x, \partial h / \partial y)$, and Snell's law optical ray-bending $(x', y') = (x, y) - r \nabla h$.
- **Modern Twist:** Procedural mosaic pool tiles with dynamic caustic refraction, interactive rain droplets, viscosity damping controls, and multiple fluid themes (Azure Pool, Emerald Lagoon, Molten Lava).

### 23. 2D Scalar Potential Field Metaballs (`metaballs.cpp` / `blobs.cpp`)
- **Author:** Johan Gardhage (retro-demoeffects); the iridescent field is the gallery's own
- **Math Principle:** `metaballs.cpp` sums, at every pixel, each ball's radius over its distance, and lights the pixel white where the sum reaches the threshold:
  $$\sum_{i=1}^{5} \frac{50\, r_i}{\left\| p - p_i \right\|} \ge 50$$
  `blobs.cpp` adds a radial blob, $255\,(0.7 - f^2)^{3.3}$ with $f = d^2 / R^2$, to the screen for each of 160 blobs, clamped at 255, so the overlaps glow; each blob steps $-2$ to $2$ a frame at random, and one that reaches an edge starts again from the middle.
- **Modern Twist:** <kbd>Space</kbd> cycles three fields, a source each: `metaballs.cpp` and `blobs.cpp` on the RETRO library's 320×240 screen at 4:3, a frame a retrace of a 60 Hz display, with glibc's `rand()`, the originals' generator on Linux, from seed 1 (the library seeds it with the time, so the originals start differently each run; the ports start the same), and the gallery's own inverse-square field $V(x, y) = \sum_i R_i^2 / \left((x - x_i)^2 + (y - y_i)^2 + \epsilon\right)$ in three styles (<kbd>M</kbd>): iridescent chrome, solid blobs with a specular rim, and contour rings.

### 24. Realtime Phong Bump Mapping (`bump.cpp` / `bump2d`)
- **Author:** Classic demoscene effect (Gardhage / Turpeau)
- **Math Principle:** Surface normal gradient displacement and Phong specular illumination:
  $$\vec{N} = \left(-\frac{\partial h}{\partial x}, -\frac{\partial h}{\partial y}, 1\right), \quad I = \vec{N} \cdot \vec{L} + (\vec{N} \cdot \vec{H})^\alpha$$
- **Modern Twist:** Fast spherical normal lightmap lookup table, interactive spotlight tracking, and 3 procedural heightmaps (Emblem, Circuit Board, Maze Labyrinth).

### 25. Infinite Plane Texture Rotozoomer (`rotozoom.cpp`)
- **Author:** Classic demoscene effect
- **Math Principle:** Affine 2D coordinate transformation:
  $$\begin{pmatrix} u \\ v \end{pmatrix} = \frac{1}{s(t)} \begin{pmatrix} \cos \theta(t) & -\sin \theta(t) \\ \sin \theta(t) & \cos \theta(t) \end{pmatrix} \begin{pmatrix} x - x_c \\ y - y_c \end{pmatrix}$$
- **Modern Twist:** Constant scanline differential stepping $(\Delta u_x, \Delta v_x)$, 3 procedural textures (Checkerboard, Plasma, Concentric rings), and interactive manual zoom and rotation.

### 26. 3D Textured Cylinder Rototunnel (`rototunnel.cpp`)
- **Author:** Classic demoscene effect
- **Math Principle:** Polar-to-Cartesian cylinder coordinate mapping:
  $$u = \frac{\text{atan2}(y, x)}{\pi} \cdot 128 + u_0(t), \quad v = \frac{D}{\sqrt{x^2 + y^2}} + v_0(t)$$
- **Modern Twist:** Lissajous camera sway displacement, exponential distance fog attenuation, and 3 seamless procedural textures (Stone Brick, Cyber Grid, Star Tunnel).

### 27. Environment-Mapped Chrome Polyhedra (`environcube.cpp`)
- **Author:** Classic demoscene effect
- **Math Principle:** Spherical environment reflection mapping:
  $$\vec{R} = 2(\vec{N} \cdot \vec{V})\vec{N} - \vec{V}, \quad (u, v) = \left(R_x \cdot 115 + 128, R_y \cdot 115 + 128\right)$$
- **Modern Twist:** 3D quaternion rotation via `euler::quaternion<float>`, sub-scanline Gouraud-interpolated triangle rasterization, Painter's algorithm depth sorting, and multiple geometric solids (Chrome Cube, Diamond Octahedron, Hexagonal Ring).

### 28. 3D Strange Attractors (`attractors.c`)
- **Author:** Pierre-Jean Turpeau & E. Lorenz (oldskewlish)
- **Math Principle:** Non-linear chaotic differential systems integrated numerically:
  Lorenz ($\dot{x}=\sigma(y-x), \dot{y}=x(\rho-z)-y, \dot{z}=xy-\beta z$), Pickover 3D, Rössler, and Aizawa attractors.
- **Modern Twist:** 3D quaternion orbit rotation, depth-cued perspective projection, CRT phosphor persistence attenuation decay, and 3x3 anti-aliased luminous point splatting.

### 29. 3D Gravitational Well & Accretion Vortex (`ROT7.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Warped gravitational potential funnel:
  $$z = -\frac{M}{\sqrt{x^2 + y^2} + \epsilon}, \quad X_p = \frac{X_c Z - X Z_c}{Z - Z_c}$$
- **Modern Twist:** Authentic 169-point discrete grid from `ROT7.PAS`, 3D wireframe spacetime mesh, Keplerian accretion disk particles swirling into the vortex ($v \propto 1/\sqrt{r}$), and authentic 1994 VGA DAC depth palette.

### 30. Compound Sine Wavy Ribbon (`WAVY.PAS`)
- **Author:** Bas van Gaalen (1995)
- **Math Principle:** Multi-harmonic Fourier trigonometric synthesis:
  $$y(x) = A_1 \sin(x + \phi_1) + A_2 \cos(2x + \phi_2) + A_3 \sin(2x + \phi_3) + y_0$$
- **Modern Twist:** Authentic 1994 single oscillating wave, 3D undulating silk ribbon with vertical scanline gradient rasterization, CRT phosphor trail decay, and real-time Fourier harmonic decomposition.

### 31. 100 Additive Transparent Sprites (`SPRITES2.PAS`)
- **Author:** Bas van Gaalen & David Dahl (1995)
- **Math Principle:** Hardware-free additive transparency on 256-color VGA via bit-mask channel combining:
  $$P \leftarrow P_{\text{bg}} \mid S_{\text{rgb}}, \quad \text{Red} (8) \mid \text{Green} (16) \to \text{Yellow}, \quad \text{Red} (8) \mid \text{Blue} (32) \to \text{Magenta}, \quad \dots$$
- **Modern Twist:** 100 concurrent Lissajous figure-8 trajectories, translucent bit 7 (128) backdrop overlay with authentic 1995 message, swirling gravitational whirlpool, and customizable swarm formations.

### 32. Blinking / Twinkling Stars (`STARS2.PAS`)
- **Author:** Bas van Gaalen (1995)
- **Math Principle:** Asynchronous stellar scintillation with 20-phase luminance envelopes and dual $5 \times 5$ diffraction flare bitmasks:
  $$P(x, y) = \text{bitmask}[\text{phase} > 10, \Delta x, \Delta y] + \text{col} + \text{phase}$$
  Stars transition through 6 spectral color classes (Red, Green, Blue, Yellow, Cyan, Diamond White) using a multi-band symmetric VGA DAC ramp.
- **Modern Twist:** Constellation graph synthesis dynamically connecting neighboring stellar peaks with Bresenham lines, natural shooting star meteor streaks, and variable star density (<kbd>+</kbd>/<kbd>-</kbd>).

### 33. 3D Point-Cloud Particle Morphing (`dotmorph.cpp`)
- **Author:** Classic demoscene effect (oldskewlish / Gardhage)
- **Math Principle:** 4,096 3D particles smoothly morphing across geometrical manifolds via quintic Hermite polynomial interpolation ($s(t) = 10t^3 - 15t^4 + 6t^5$):
  $$\vec{P}(t) = (1 - s(t)) \cdot \vec{P}_{\text{src}} + s(t) \cdot \vec{P}_{\text{dst}}$$
  Continuous 3D transformation via `euler::quaternion<float>` with hoisted $3 \times 3$ matrix rotation:
  $$\begin{pmatrix} x' \\ y' \\ z' \end{pmatrix} = \mathbf{M} \begin{pmatrix} x \\ y \\ z \end{pmatrix}, \quad x_s = x_c + \frac{x' D}{z' + Z_0}$$
- **Modern Twist:** Seamless morphing between 5 geometric manifolds (Sphere, Torus, Cube, Double Helix, Trefoil Knot), depth-cued color indexing, CRT phosphor persistence decay, and interactive manual morph controls.

### 34. Optical Moiré Interference Patterns (`moire.c`)
- **Author:** Classic demoscene effect (Turpeau / oldskewlish)
- **Math Principle:** Physical optical interference generated by overlapping periodic geometric lattices:
  Concentric circular wave interference:
  $$I(x, y) = \sin(k \cdot d_1(x, y) - \omega_1 t) + \sin(k \cdot d_2(x, y) - \omega_2 t) + \sin(k \cdot d_3(x, y) - \omega_3 t)$$
  Bitwise XOR fringe lattice:
  $$I_{\text{xor}}(x, y) = \left(\lfloor d_1 / s \rfloor \oplus \lfloor d_2 / s \rfloor\right) \bmod 2$$
- **Modern Twist:** Real-time dual and triple Lissajous moving focal centers, switchable algorithms (Continuous Sine LUT, Flat XOR Rings, Linear Radial Bands, Starburst Rays), and 3 vibrant demoscene palettes.

### 35. Harmonic Spring Line Dance (`linedance.cpp` / `linedance3.cpp`)
- **Author:** Classic demoscene effect
- **Math Principle:** 180-node harmonic coupled spring chain with 4-way kaleidoscopic mirror symmetry:
  $$x_i(t) = x_c + A \sin(\omega_x t + i \delta_x), \quad y_i(t) = y_c + B \cos(\omega_y t + i \delta_y)$$
  Mirrored 4-way across horizontal and vertical axes: $(x, y)$, $(W - x, y)$, $(x, H - y)$, $(W - x, H - y)$.
- **Modern Twist:** Bresenham line connectivity between consecutive nodes, CRT phosphor decay persistence, phase velocity modulation, and interactive spring damping and node density adjustment.

### 36. Bitwise XOR Distance Field Patterns (`xorcircles.cpp`)
- **Author:** Classic demoscene effect
- **Math Principle:** Discrete modular arithmetic and bitwise non-linear mappings:
  Concentric XOR orbital circles:
  $$C(x, y) = \left(\sqrt{(x - x_1)^2 + (y - y_1)^2} \oplus \sqrt{(x - x_2)^2 + (y - y_2)^2}\right) \bmod 256$$
  Classic Sierpinski fractal carpet ($x \oplus y$) and bitwise cellular automata mandalas ($(x \cdot y) \oplus (x + y)$).
- **Modern Twist:** Orbiting focal centers driven by Lissajous trajectories, 4 mathematical XOR formulas, palette cycling animations, and zoom scaling controls.

### 37. Perspective Water Surface Reflection (`reflet.c` / `new_york.c`)
- **Author:** Pierre-Jean Turpeau (oldskewlish)
- **Math Principle:** Ray-bent specular water mirror with compound harmonic wave displacement:
  $$y_s = H_{\text{horizon}} - (y - H_{\text{horizon}}), \quad \Delta x = A \sin(\omega_1 y + \phi_1), \quad \Delta y = B \cos(\omega_2 y + \phi_2)$$
  $$\text{reflected\_pixel}(x, y) = \text{skyline}(x + \Delta x, y_s + \Delta y) \mid 0x80$$
- **Modern Twist:** Dual-bank VGA palette mapping ($0..127$ for crisp procedural skyline, $128..255$ for deep water reflection with exponential distance falloff), 3 procedural skylines (Metropolis, Alpine Sunset, Cosmic Citadel), and interactive ripple amplitude adjustment.

### 38. 3D Bouncing & Rotating Sphere (`ROT10.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 3D spherical point cloud & latitude/longitude wireframe rings with authentic 1994 parabolic gravity bounce table `ptab[256]`:
  $$X_p = \text{obj}_x + \frac{-x \cdot D}{z - D}, \quad Y_p = 50 + \text{ptab}[\text{pc}] + \frac{-y \cdot D}{z - D}$$
- **Modern Twist:** Wall-to-wall horizontal bounding kinematics with floor bounce, 3D quaternion rotation via `euler::quaternion<float>` with hoisted matrix transforms, depth-cued perspective projection, shadow projection on ground plane, and 3 color themes.

### 39. Mosaic Pixelation & Decimation (`PIXELATE.PAS`)
- **Author:** Bas van Gaalen (1994) & Pierre-Jean Turpeau
- **Math Principle:** Macroblock decimation and decimation dissolve transitions:
  $$c = \text{scene}[(j \cdot z) \cdot W + i \cdot z], \quad \text{block}[y, x] = c \quad (z = 1 \dots 64)$$
- **Modern Twist:** Seamless demoscene dissolve transitions between 4 procedural high-detail scenes (Copper Logo, Polar Tunnel, 3D Checkered Orb, Cosmic Nebula), authentic 1994 top-left block sampling vs center vs area-averaged sampling, dynamic breathing mosaic mode, and discrete power-of-2 decimation ($z = 2, 4, 8, 16, 32, 64$).

### 40. Stretch & Wobble Scroller (`STRSCR.PAS` & `EFFECT4.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Non-linear scanline expansion using trigonometric differential table `diffsin[64]` and horizontal sine wobble wave displacement `stab[256]`:
  $$\text{offset} = \text{diffsin}[(y + \text{idx}_1 + \text{idx}_2) \ \& \ 63], \quad \text{pos} = \left(\text{add} + \text{repy} + \text{stab}[(\text{idx}_2 + \text{add} + x) \ \& \ 255]\right) \cdot 320$$
  Rubber-band accordion scanline pulling down the screen from `EFFECT4.PAS`.
- **Modern Twist:** Vertical continuous text feed using 8x8 BIOS font glyph rasterization, horizontal pixel doubling ($160 \to 320$ Mode 13h width), copper bar background, accordion rubber-band stretcher, and interactive wobble amplitude controls. <kbd>Space</kbd> cycles three stretchers, each made fresh: `STRSCR`, `EFFECT4`'s accordion, and `STRSCR` with a second, harmonic sine on its wobble — a source for each program.

### 41. 3D Glenz Vector Polyhedron (`glenzcube.cpp` / Red Sector)
- **Author:** Classic Amiga Megademo (Red Sector) & Johan Gardhage
- **Math Principle:** Additive translucent polygon rasterization:
  $$\vec{P}' = \mathbf{M} \cdot \vec{P}, \quad \text{fb}[y, x] = \min(255, \text{fb}[y, x] + \text{facet\_color})$$
  Both front and back faces are sorted and drawn; overlapping facets create luminous internal seams and gem-like refraction.
- **Modern Twist:** 3D quaternion rotation via `euler::quaternion<float>`, 3 switchable polyhedra (Glenz Cube, Diamond Octahedron, Stella Octangula), bright wireframe edge seams, and 4 crystal color themes.

### 42. 3D Texture-Mapped Cube (`3D_TMAP2.PAS` / `texturecube.cpp`)
- **Author:** Jeroen Bouwens & Bas van Gaalen (1994)
- **Math Principle:** Real-time affine $(u, v)$ scanline texture mapping across 12 triangles forming a 3D solid cube:
  $$u(x) = u_L + (x - x_L) \cdot \Delta u, \quad v(x) = v_L + (x - x_L) \cdot \Delta v, \quad c = \text{tex}[u \ \& \ 63, v \ \& \ 63] \cdot (\vec{N} \cdot \vec{L})$$
- **Modern Twist:** 2D screen cross-product backface culling (`(x1-x0)(y2-y0) - (y1-y0)(x2-x0)`), Lambertian directional lighting, and 3 procedural 64x64 textures (Gold Checkerboard, Cyber Grid, Mandala).

### 43. 3D Fractal Landscape Flight Simulator (`SCAPE.PAS` / `SCAPE2.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Recursive diamond-square midpoint displacement 2D fractal heightmap generation with perspective column projection:
  $$y_s = y_h - \frac{(H(u, v) - z_{\text{cam}}) \cdot S_z}{d}, \quad \text{draw\_column}(y_s, \text{old\_y}, \text{col})$$
- **Modern Twist:** Full 6-DOF flight camera (pitch, yaw, altitude, speed), altitude zoning (deep water, sand beach, emerald valleys, rocky ridges, snow glaciers), and atmospheric distance fog.

### 44. 3D Waving Cloth & Dot Flag (`dotflag.cpp`)
- **Author:** Johan Gardhage
- **Math Principle:** 4,000-node particle lattice simulating cloth aerodynamics with compound traveling waves:
  $$z(u, v, t) = u^{0.75} \cdot \left[A \sin(k_1 u - \omega_1 t) + B \cos(k_2 v - \omega_2 t)\right]$$
- **Modern Twist:** Specular wind crest highlighting, perspective 3D depth, metallic flagpole finial, and 4 flag designs (Swedish Flag, Jolly Roger, Demoscene Banner, Holographic Pride).

### 45. 3D Concentric Ring Dot Tunnel (`dottunnel.cpp`)
- **Author:** Johan Gardhage
- **Math Principle:** Endless forward camera flight through 48 concentric circular rings of glowing dots:
  $$x_s = x_c + \frac{R \cos \theta + x_{\text{sway}}}{z_i}, \quad y_s = y_c + \frac{R \sin \theta + y_{\text{sway}}}{z_i}$$
- **Modern Twist:** Dynamic compound Lissajous camera sway, continuous ring recycling, spiral twist toggle, and depth-cued particle splatting.

### 46. 2D Mesh Texture Distortion (`distort.cpp` / `distortlogo.cpp`)
- **Author:** Johan Gardhage
- **Math Principle:** Full-screen 2D non-linear displacement coordinate mapping:
  $$(x', y') = (x + \Delta x(x, y, t), y + \Delta y(x, y, t)), \quad \text{fb}[y, x] = \text{src}[y', x']$$
- **Modern Twist:** 4 distortion engines (Liquid Rubber Sheet, Underwater Flag, Polar Vortex, CRT TV Barrel Wobble) with rich procedural demoscene logos and horizons.

### 47. Procedural UV Deformations (`uvmapgen.h` / Inigo Quilez)
- **Author:** Iñigo Quílez & Pierre-Jean Turpeau
- **Math Principle:** Canonical procedural UV-space coordinate transformations:
  - Dual Symmetric Planes: $u = 0.5 x / |y|, v = 0.5 / |y|$
  - Swirl Tunnel: $u = 0.85 / (r + 0.2 \cos(6a)), v = 3a / \pi$
  - Concentric Waves: $v = r + r \sin(10r)$
  - TV CRT Barrel Warp: $x(1 + 0.32 y^2), y(1 + 0.42 x^2)$
- **Modern Twist:** Procedural stone brick, checkerboard, and cyber circuit textures, distance fog attenuation, and flight panning controls.

### 48. Text-Mode Scrollers (`SCR_TXT2.PAS`, `SCR_HUGE.PAS`, `SCR_SMTH.PAS`, `SCR_TXT1.PAS` & `SCROLL.PAS`)
- **Author:** Bas van Gaalen (`SCR_SMTH.PAS` with Sven van Heel)
- **Math Principle:** Scrolling in character cells, with the VGA's registers doing what text mode cannot:
  - Redefined-glyph sine (`SCR_TXT1`): characters 128–135 become dashes on glyph rows 0–7, so a font pixel lands on its exact scanline: $s(x) = 250 + 75 \sin\left(\frac{4\pi (x - t)}{255}\right)$, cell row $\lfloor s / 8 \rfloor + y$, character $128 + (s \bmod 8)$
  - Hardware smooth scroll (`SCR_SMTH`): pel panning $p = 3t \bmod 8$ moves the band pixel by pixel, a line-compare split after scanline 256 keeps the caption still, the CRTC shows 79 columns to hide the incoming one, and horizontal blanking run into the next line hides columns 0–1
  - Raster bars (`TXTSCR2`): DAC entry 59 rewritten in each horizontal retrace, $\text{DAC}_{59}(y) = (k \mathbin{\&} 35,\ 0,\ k \mathbin{\&} 10)$, $k = 201 - y$ on scanlines 1–200 and $k = 1$ on the rest
- **Modern Twist:** An emulated VGA text screen (`text_mode_canvas`: video memory, character generator, start address, pel panning, line compare, per-scanline DAC) shows five scrollers, a source each, that <kbd>Space</kbd> cycles — the TheDraw multicolour font (<kbd>C</kbd>: raster bars), giant ROM-font blocks coarse (`SCR_HUGE`) and smooth (`SCR_SMTH`), the redefined-glyph sine and the C64-style “Oldy” font — each at the original's 70 retraces a second.

### 49. Shaded Solids (`3DCUBE.PAS` … `3D_TMAP1.PAS` & `hiddenlinecube.cpp` … `phongcube.cpp`)
- **Author:** Bas van Gaalen (1994–1995), Jeroen Bouwens (`3D_TMAP1.PAS`) & Johan Gardhage
- **Math Principle:** Solids turned in 3D and filled far to near, shaded more finely from program to program:
  - Bas's integer pipeline (`u_3d`): $x' = 160 + \frac{d \cdot x}{d - z}$, faces sorted by their mean depth $\bar z$ and filled far to near (`3DCUBE`, `3DL4A`), in colour $\bar z + k$ (`3DCUBESH`, `3DHEXASH`, `3DHOLESH`, `3D_13H`)
  - Hidden lines (`3D_LINE`, `hiddenlinecube`): a face is drawn where its corners turn one way on the screen, $(x_1 - x_0)(y_0 - y_2) - (y_1 - y_0)(x_0 - x_2) > 0$
  - Flat shading (`flatshadedcube`): one colour a face, $c = 64 \cos(\vec N, \vec L)$, the light from the viewer
  - Gouraud shading (`3D_TMAP1`, `gouraudcube`): a colour at each corner, $c = c_0 + k \cos(\vec N_i, \vec L)$ or its depth, interpolated along the edges and across each row
  - Phong shading (`phongcube`): the normal interpolated instead and lit at each pixel, from a palette of $d \cos\theta + s \cos^{12}\theta$
- **Modern Twist:** Thirteen programs, a source each, that <kbd>Space</kbd> cycles (<kbd>M</kbd>: the next object of `3D_13H` and `3D_LINE`), each drawing its original's frames pixel for pixel — Bas's at 70 retraces a second on his units' ports, Gardhage's at 60 on his RETRO library's — with one Gouraud fill, RETRO's, for every Gouraud program: `3D_TMAP1` has it in place of `u_vga`'s.

### 50. Particles (`particles.cpp` & `particle`)
- **Author:** Johan Gardhage & Pierre-Jean Turpeau
- **Math Principle:** Particles integrated a frame at a time, $\vec v \mathrel{+}= \vec a\,\Delta t$, $\vec p \mathrel{+}= \vec v\,\Delta t$:
  - Explosions (`particles.cpp`): 6000 particles from one point under gravity, $v_y \mathrel{+}= 0.13$; at an edge the speed across it turns back at half, the speed along it keeps a quarter; the screen is then the mean of the 4 pixels about each, less 3, so the trails glow and fade
  - Fountains (`particle`): each particle has its mass and a life spent at a death rate; a cone of ±22.5° emits $\lceil \Delta t \cdot rate \rceil$ a frame, drawn as a quadratic brush added in, or by the life it has left: a disc of radius $m \cdot \frac{life}{255}$, or a disc added in that brightness
- **Modern Twist:** Two programs, a source each, that <kbd>Space</kbd> cycles (<kbd>M</kbd>: liquid flow or steady wind, <kbd>D</kbd>: the drawing, in `particle`), each drawing its original's frames pixel for pixel: Gardhage's at 60 frames a second on his RETRO library's port, Turpeau's at 70 on his framework's.

### 51. Raycast Tunnel (`raycast-tunnel`)
- **Author:** Pierre-Jean Turpeau, after BlackAxe / KoLOr's free-direction tunnel
- **Math Principle:** A ray $\vec o + t\vec d$ from a camera wandering inside a cylinder meets $x^2 + y^2 = r^2$ at the smaller root of $t^2(d_x^2 + d_y^2) + 2t(o_x d_x + o_y d_y) + o_x^2 + o_y^2 - r^2 = 0$ (the camera being inside, a negative one: the wall behind it); the texture is read at $u = 0.15|z|$ along the tunnel and $v = 256|\theta|/\pi$ round it. The camera turns by pitch, yaw and roll ($R_y R_x R_z$), its rays normalised by the fast inverse square root
- **Modern Twist:** <kbd>Space</kbd> moves between the sample's two algorithms: rays cast on an 8x8 grid with $u, v$ interpolated in 16.16 fixed point, or a ray a pixel. The sample's texture is a picture of unknown origin, so the port maps card 26's organic ribs in its amber palette; on that texture each algorithm draws the sample's frames pixel for pixel, at 60 frames a second.

### 52. Chaos Zoom (`chaoszm`)
- **Author:** Pierre-Jean Turpeau
- **Math Principle:** Feedback: each frame every pixel takes the one it turns to under $R(\pi + 0.1 \sin 0.6t \cos 0.9t)$ scaled by $s = 0.98 + 0.02 \sin 0.75t + 0.01 \cos 1.5t$ about the middle, read in place, so what was drawn spirals and streams; 4x4 noise from the next of 64 colour segments feeds the middle, over a cosine palette $c = 255(a + b \cos 2\pi(f t + \varphi))$
- **Modern Twist:** <kbd>Space</kbd> swaps the sample's two cosine palettes; the port draws its frames pixel for pixel at 70 frames a second.

### 53. Palette Fades (`PALTEST.PAS`, `XFADE.PAS`, `COPPER7.PAS` & `fade.cpp`)
- **Author:** Bas van Gaalen (1994–1995) & Johan Gardhage
- **Math Principle:** The pixels stay where they are; only the DAC's colours move:
  - Fades (`PALTEST`, through Bas's palette unit): 64 retraces from one palette to another, each component $c \cdot k / 64$ up from black, $c + (63 - c) \cdot k / 64$ to white and $c_1 + (c_0 - c_1) \cdot k / 64$ between two, $k$ counting the steps; cycling turns the entries round by one a retrace
  - Cross-fade (`XFADE`): each line of text drawn in entry $a$ over the line before, kept in entry $b$, their shared pixels in $a + b$; $a$ rises to green as $b$ falls, so the shared pixels hold their colour
  - Copper fade-in (`COPPER7`): DAC entry 1, the text's colour, rewritten each text row from a table of 20 colours whose first byte rises by one a retrace as every byte moves on one place, so the brightness runs down the rows
  - Fade (`fade.cpp`): each component $c \cdot s / 500$ in and $c \cdot (500 - s) / 500$ out, the step $s$ moving on 200 a second
- **Modern Twist:** Four programs, a source each, that <kbd>Space</kbd> cycles; <kbd>Enter</kbd> is the key Bas's programs wait for, and one that ends starts again. Bas's draw their originals' frames pixel for pixel at 70 retraces a second, with the routines of his units decoded from their compiled code (the collection ships them compiled); COPPER7's text rows take the colours its original's scanlines did. Gardhage's draws its original's frames at 60 a second, fading BOTS.PCX in place of his picture of unknown origin.

---

### 54. Picture Scale & Mirror (`SCALE.PAS`, `EFFECT3.PAS` & `EFFECT5.PAS`)
- **Author:** Bas van Gaalen (1994–1995)
- **Math Principle:** A picture drawn by nearest pixels into any rectangle $(x_1, y_1)$–$(x_2, y_2)$: column $i$ of the rectangle shows the picture's column $\operatorname{round}(i \cdot w / \Delta x)$, $\Delta x = |x_2 - x_1| + 1$, and so for rows; a rectangle given right to left, or bottom to top, mirrors it. Turbo Pascal works the ratios out in its six-byte Reals, whose 40 bits decide on which side of a half a product falls
  - `SCALE`: BOTS.PCX bounced as a 101-pixel square and squashed against the walls and the floor; two copies turned about the vertical and the horizontal axis, $\cos$ of the turn their size; a zoom from the corner to 599x201 pixels, clipped; four mirrored quarters; and random rectangles, mirrored as their corners fall
  - `EFFECT3`: the 102x32 logo blown up a screen pixel a retrace, each of its pixels an $n \times n$ block, $n = 1 \ldots 19$
  - `EFFECT5`: the logo scaled from 2x1 to 200x100 pixels, a size a retrace, its ratios worked out on the 80x87, whose Round takes halves to even
- **Modern Twist:** Three programs, a source each, that <kbd>Space</kbd> cycles; <kbd>Enter</kbd> is the key Bas's programs wait for, and one that ends starts again. Each draws its original's pictures pixel for pixel, at 70 retraces a second, with scalepic decoded from its unit's compiled code and the Reals' rounding with it. `SCALE`'s loops that wait for no retrace draw a pass a retrace here; its random rectangles are seeded from the time of day, which starts at noon each time the variant is shown.

### 55. Mode-7 Floor (`floor`)
- **Author:** Pierre-Jean Turpeau
- **Math Principle:** A floor plane drawn a row at a time below a 40-row sky: row $y$ is at distance $d = 100h / (y - 40 + 1)$ for a camera $h$ high, and its texture coordinates step along it by $d$ times the camera's turned direction, $(u, v) = d (\sin\theta, \cos\theta) + c$; the fog is in the palette, 16 copies of the texture's 16 colours, each darker, the row's copy $15 (1 - \frac{y - 40}{159})^3$
- **Modern Twist:** The camera circles, bobs and turns as the sample's does, and the port draws its frames pixel for pixel at 70 frames a second. The sample's texture is a picture of unknown origin, so the port makes sandstone tiles in code in its place.

### 56. Layered Checkerboards (`checkbrd`)
- **Author:** Pierre-Jean Turpeau
- **Math Principle:** Four checkerboards in parallax, each half the size and speed of the one in front; a pixel takes the colour of the nearest board whose square there is odd, $c = 1 + \min\{k : \lfloor (x + 2^{-k}p) / s_k \rfloor + \lfloor (y + 2^{-k}q) / s_k \rfloor \text{ odd}\}$, $s_k = 120 \cdot 2^{-k}$; then each row pushed sideways by a sine; then four checkers rotozoomed together from the top-left corner, each 1.5 times the zoom of the one before
- **Modern Twist:** <kbd>Space</kbd> moves to the next of the sample's three modes, and the port draws its frames pixel for pixel at 70 frames a second.

## 4. Controls & Interactive HUD

| Key | Action |
| :--- | :--- |
| <kbd>Tab</kbd> / <kbd>PageDown</kbd> | Cycle next demoscene effect (1 to 56) |
| <kbd>Backspace</kbd> / <kbd>PageUp</kbd> | Cycle previous demoscene effect |
| <kbd>1</kbd> – <kbd>9</kbd>, <kbd>0</kbd>, <kbd>-</kbd>, <kbd>=</kbd>, <kbd>[</kbd>, <kbd>]</kbd>, <kbd>\</kbd>, <kbd>;</kbd>, <kbd>'</kbd>, <kbd>,</kbd>, <kbd>.</kbd>, <kbd>/</kbd> | Direct jump to effect 1 through 20 |
| <kbd>F1</kbd> | Toggle educational HUD (shows math formulas, 1994 notes, live FPS) |
| <kbd>Up</kbd> / <kbd>Down</kbd> / <kbd>Left</kbd> / <kbd>Right</kbd> | Interactive effect controls (pitch/speed/warp/pan/freq/rotation) |
| <kbd>W</kbd> / <kbd>S</kbd> | Speed throttle or 3D camera zoom in / out |
| <kbd>Space</kbd> | Primary effect action (geometry toggle / palette cycle / morph / spawn) |
| <kbd>C</kbd> | Color theme switch (in supported effects) |
| <kbd>R</kbd> | Reset effect state / camera to defaults |

---

## 5. Building & Running

### Prerequisites
- C++20 compatible compiler (GCC 12+, Clang 15+, or Apple Clang)
- CMake 3.24+
- Ninja build system (recommended)

### Build Commands

```bash
# Configure debug or release build
cmake -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug

# Compile the demoscene gallery executable
cmake --build cmake-build-debug --target neutrino_demo_demoscene

# Run the gallery
./cmake-build-debug/bin/neutrino_demo_demoscene
```

---

## Credits & Acknowledgments

- **Original Pascal/ASM Source Codes:** Bas van Gaalen (`2:285/213.8`), Jeroen Bouwens, Sven van Heel, and the 1990s demoscene community.
- **Ported C/C++ Effects:** Johan Gardhage (*retro-demoeffects*) and Pierre-Jean Turpeau (*oldskewlish*), both under the MIT licence; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for the cards and the licence texts.
- **Modern C++20 Engine:** The Neutrino Game Engine team.
- **Mathematical Foundations:** The `euler` mathematical library.
