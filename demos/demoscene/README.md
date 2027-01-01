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

The [`euler`](https://github.com/devbrain/euler) mathematics library does the gallery's math where it
is the same arithmetic the programs did:

| 1994 DOS Technique | Why It Was Done That Way | Modern `euler` Equivalent | Educational Benefit |
| :--- | :--- | :--- | :--- |
| `stab[angle mod 255]` | Trig tables avoided 386 FPU penalties. | `euler::degree<float>`, `euler::radian<float>` | **Type safety**: Angle arithmetic is explicit. Radians and degrees can never be accidentally mixed or misused. |
| Ad-hoc integers `x, y, z` | Grouping data in structs had compiler overhead. | `euler::vec2<float>`, `euler::vec3<float>` | Clean vector algebra (`+`, `-`, `*`, `dot`, `cross`, `normalize`). |
| Manual Euler rotation matrices | Trig lookups multiplied across 3 Euler angles. | `euler::quaternion<float>` | **No Gimbal Lock**: the gallery's own 3D effects keep their orientation as a quaternion the arrows steer, turned into a matrix once a frame. |
| Hand-written clamps, minimums and lerps | Each program wrote its own, for its own integers. | `euler::clamp`, `euler::min`, `euler::max`, `euler::lerp` | One name for one operation across every effect. |

The ports keep their programs' own arithmetic where euler's would change a pixel: integer sine
tables, 16-bit wraps, Turbo Pascal's `Real`, x87's `long double` and the programs' random
sequences stay as the programs computed them, and so do their calls of the C library's `sin`
and `cos`.

### How Neutrino Powers the Presentation

- **`screen` and `screen_effect` (The Program's Display):**
  A port draws on a `screen` of palette indices made from its program's display: VGA mode 13h, its unchained 80x400 form, Mode Q, the VGA's 640x480, Johan Gardhage's 320x240 or Pierre-Jean Turpeau's frameworks. Its palette is set in the DAC's 6 bits or in 8, so palette cycling and fades are writes to the palette, as on the VGA. The screen is scanned out to a Neutrino indexed canvas, each row on the scanlines the mode gave it, and shown scaled to the window.
- **`text_mode_canvas` (Emulated VGA Text Screen):**
  The text modes behind the 1994 scrollers: 80x25 or 80x50 character cells scanned out to $640 \times 400$ pixels, with video memory, a redefinable character generator built from the BIOS fonts, and the registers the scrollers programmed — start address, pel panning, line compare, horizontal blanking, the blinking cursor, the attribute palette and a DAC a horizontal-retrace hook can rewrite between scanlines.
- **Modern Vector Primitives:**
  Two of the gallery's own effects, the rotating polyhedra and the warp starfield, draw their edges and streaks with Neutrino's sub-pixel anti-aliased primitives (`draw_line_aa`, `draw_circle_fill`).
- **The Program's Own Pace:**
  The gallery runs on Neutrino's fixed step (`fixed_update`), and each port counts its display's vertical retraces from that time: a program written for the VGA's 70 retraces a second does 70 frames a second, whether the monitor runs at 60 Hz, 144 Hz or 240 Hz.

---

## 3. Catalog of Featured Effects

### 1. The Second Reality Wormhole (`WORMHOLE.PAS`, `WORMHOL1.PAS` & `wormhole.cpp`)
- **Author:** Bas van Gaalen (1994), homage to Future Crew (1993), & Johan Gardhage (retro-demoeffects)
- **Math Principle:** Polar coordinate tunnel rendering. Concentric circles with radius $r \in [10, 220]$ centered on dual harmonic Lissajous orbits:
  $$x_c(t) = A_x \cos(\omega_x t), \quad y_c(t) = A_y \sin(\omega_y t)$$
- **Modern Twist:** `WORMHOLE`, reconstructed: expressed through `euler::radian<float>` and polar angle sweeps, its dots shaded by depth through a 31-entry ramp (the arrow keys: sway and speed, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles three wormholes, a source each: the `WORMHOLE` reconstruction; Bas's `WORMHOL1`, rings of 51 dots, each wider and further apart than the one inside it, their centres strung along `u_3d`'s sine tables so the tunnel bends, at 70 retraces a second in mode 13h, a picture a retrace where the program drew as fast as the machine went, its colours wrapping in the DAC's 6 bits and its word sums wrapping round 65536, as the program's did (<kbd>Enter</kbd>: a key); and Gardhage's `wormhole.cpp`, a 15×15 tile scrolled through a map made once from 2400 rings of 2400 spokes, a tunnel flowing towards the viewer, at 60 frames a second on 320×240, the tile made in code (the program loads it from a picture) and the first ring, which has no size, left out. `WORMHOL1` is checked frame for frame against the program built with Borland Pascal 7 and Bas's units, run in an emulated PC; `wormhole.cpp` is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock. The `WORMHOLE` reconstruction is not a port.

### 2. Comanche Voxel Space (`VOXEL.PAS`)
- **Author:** Jeroen Bouwens & Bas van Gaalen (1994)
- **Math Principle:** Midpoint displacement fractal plasma landscape raymarched forward from screen bottom to horizon using an occlusion horizon buffer (`oldy[320]`).
- **Equation:** Height scaling with perspective divide: $y_{\text{screen}} = y_0 - \frac{H(u, v) \cdot S_v}{256}$.
- **Modern Twist:** Procedural plasma generated into a continuous heightfield; interactive camera altitude, roll, and pitch controls.

### 3. 3D Rotating Polyhedra & Sphere (`ROTATE1.PAS` & `ROT3.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 3D coordinates rotated in space and projected to 2D screen coordinates using perspective projection:
  $$x' = x_c + \frac{x \cdot D}{z + z_0}, \quad y' = y_c + \frac{y \cdot D}{z + z_0}$$
- **Modern Twist:** Rotated using `euler::quaternion<float>::from_axis_angle()`, avoiding Euler angle gimbal lock, and rasterized with crisp anti-aliased lines (`draw_line_aa`).

### 4. Translucent Shaded Bobs (`SHADEBOB.PAS` & `dottorus2.cpp`)
- **Author:** Bas van Gaalen (1994) & Johan Gardhage (retro-demoeffects)
- **Math Principle:** Additive pixel accumulation. Instead of overwriting screen pixels, translucent stamp kernels add color values to the target buffer:
  $$P(x, y) \leftarrow (P(x, y) + K(u, v)) \pmod{64}$$
  Moving along dual sine paths, the bobs weave glowing, translucent ribbons that accumulate over time.
- **Modern Twist:** `SHADEBOB`, reconstructed on both `vga_canvas` (authentic 8-bit palette accumulation) and modern floating-point additive blending (<kbd>C</kbd>: clear, <kbd>D</kbd>: decay, the arrow keys: speed, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles two bobs, a source each: the `SHADEBOB` reconstruction, and Gardhage's `dottorus2.cpp`, the 100 vertices of a torus as 5×5 bobs added into the screen, held to the palette's 163 colours from black through red to white, turned about all three axes by one angle, twice a frame a step apart, on a screen blurred and dimmed each frame and never cleared, at 60 frames a second on 320×240. `dottorus2.cpp` is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock; the reconstruction is not a port.

### 5. Sine Plasma (`PLASMA1.PAS`, `PLASMA.PAS`, `PLASMA2.PAS`, `PLASMA3.PAS`, `PLASMAT.PAS`, GFXFX2's `PLASMA2.PAS`, `plasma2.cpp`, `plasma` & `ADVISORY.ASM`)
- **Author:** Bas van Gaalen (1994–1995), Johan Gardhage (retro-demoeffects), Pierre-Jean Turpeau (oldskewlish) & Daniel Vollmer, FuSi0N, after KRASh's concept (1996); the four-wave plasma is the gallery's own
- **Math Principle:** Bas's table plasma looks a sine table up by a sine table: a row is a sine table shifted by $S_1[y + i]$, a column is a cosine table shifted by $S_1[j]$, and the cell is their sum:
  $$c(x, y) = \left(S_1\left[x + S_1[y + i]\right] + S_2\left[y + S_1[j]\right]\right) \bmod 255, \quad S_1[n] = \operatorname{round}\left(128 \sin\tfrac{2\pi n}{255}\right) + 128$$
  with $i$ falling by 1 a retrace and $j$ rising by 2 (`PLASMA1`) or 1. A table entry is a byte, so the peaks that round to 256 wrap to 0, as in the programs. Each byte written lights four pixels, the VGA unchained with all four planes on, and the CRTC's maximum scan line makes a row of cells 7, 5 or 2 scanlines tall.
- **Modern Twist:** <kbd>Space</kbd> cycles nine plasmas, a source each. Bas's five at the original's 70 retraces a second: `PLASMA1` over the whole screen in 80×57 cells, `PLASMA` in a 70×31 window, `PLASMA2`'s assembler in a 70×150 window (it shifts the cosine column by $S_2[j]$, not $S_1[j]$, and its sums wrap at 256), `PLASMA3` in mode 13h, 70×80 cells of 4×2 pixels, each checkered with $c + 16$ in 2×2 squares by one 16-bit add, so where $c + 16$ passes 255 the carry lands in the next pixel, as in the program (<kbd>P</kbd>: GFXFX2's `PLASMA2` of 1995, the same plasma under a palette of three sines, $32 + \operatorname{trunc}(31 \sin)$ in the program's Reals, whose sines fall a hair short of ±1, and <kbd>P</kbd> again back, each started as if run again), and `PLASMAT` in Mode Q, the VGA chained at 256×256 and filling the display, 2×2 cells in 128 rows under a palette of three sines that fall a hair short of ±1, as the program's Reals do (<kbd>Enter</kbd>: a key for `PLASMA3` and `PLASMAT`; one that ends starts again). Gardhage's `plasma2.cpp`: four sines worked out once, then moved only by adding a count to the colours, 200 a second, at 60 frames a second on 320×240. Turpeau's `plasma`: one plasma of four sines drawn four ways (<kbd>V</kbd>, the sample's <kbd>Space</kbd>: fixed point with the sine table interpolated, fixed point with the bare table, floats, and a float plasma of moving, turning and round stripes), the fixed-point steps kept as the sample takes them, its palette fading through four, half a second each, every 2.5 seconds, at 70 frames a second on 320×200. Vollmer's `ADVISORY`, the only plasma in text mode: 80×50 with the 8×8 font, every character the upper half block, whose top and bottom take two of the plasma's 96 rows as foreground and background, on text rows 1 to 48, each the top 3 bits of $S[x + a] + C[y + b] + C[x + y + c] + C[x + y + d] + S[x + y + e]$ from the program's own sine and cosine tables, $a$ to $e$ looked up at the row and five counters, a pass every two retraces, through dark greys and purples; its two lines advertising a BBS were written over attribute 0, black on black, and are left out, as is its intro, which stepped up the characters of whatever screen it found (<kbd>Enter</kbd>: a key, which ends it, and it starts again). Its hidden <kbd>End</kbd> goes on to its starfield in mode 13h: 2048 stars from its own random generator, projected as $(160, 100) + 16(x, y)/z$ in greys by depth, their speeds steered by the steps of its sine and cosine tables, its counters going on from the plasma's. And the gallery's own: four sine fields $\sin(k_1 x + \phi_1) + \sin(k_2 y + \phi_2) + \sin(k_3(x + y) + \phi_3) + \sin(k_4 r - \phi_4)$ through a rotating palette (<kbd>P</kbd>, <kbd>←</kbd>/<kbd>→</kbd>, <kbd>R</kbd>). The raster time `PLASMA1`, `PLASMA` and `PLASMA2` show in the border is not shown. `PLASMA3`, GFXFX2's `PLASMA2` and `PLASMAT` are checked frame for frame against the programs built with Borland Pascal 7 and Bas's units, run in an emulated PC; `plasma2.cpp` is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock; `plasma` is checked frame for frame against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames; `ADVISORY` against the program its archive ships, run in an emulated PC, its plasma and, after <kbd>End</kbd>, its starfield.

### 6. Warp Perspective Starfield (`STARS.PAS`, `ROT2.PAS`, `3D_STARS.PAS`, `stars.cpp`, `stars3.cpp` & `starfld`)
- **Author:** Bas van Gaalen (1994–1995), Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish)
- **Math Principle:** 3D star coordinates with exponential speed acceleration, perspective projection, and depth-cued brightness based on $1 / z$.
- **Modern Twist:** `STARS`, reconstructed using `euler::vec3<float>` with velocity vector streaks (<kbd>Up</kbd>/<kbd>Down</kbd>: warp speed, <kbd>H</kbd>: hyperdrive burst, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles six starfields, a source each: the `STARS` reconstruction; Bas's `ROT2`, 101 stars streaming at the viewer through a box that turns about all three axes, each a cyan as bright as it is near, on the program's own sines, its screen positions words, so a star off the left or the top wraps and is not drawn, and `3D_STARS`, 300 stars flying at the viewer through `u_3d`'s perspective round the GFXFX2 logo in the bottom right corner, drawn and put out only on the dark colours below 40, so the logo's bright colours stay whole while its dark greys are put out to black — both at 70 retraces a second in mode 13h (<kbd>Enter</kbd>: a key; one that ends starts again); Gardhage's `stars.cpp`, 999 stars in three layers scrolling right one, two and three pixels a frame, and `stars3.cpp`, a cube of 999 stars tumbling about three axes at two radians a second, the nearest, within 100 of the eye, not drawn, and one by the eye's plane put off the screen as the x86 build puts it — both at 60 frames a second on 320×240; and Turpeau's `starfld`, 500 stars drawn as lines from where they were a frame before, gathering speed for five seconds, at 70 frames a second on 320×200 (<kbd>T</kbd>, the sample's <kbd>Space</kbd>: the screen dimmed to 0.7 each frame, blurred, or cleared). `ROT2` and `3D_STARS` are checked frame for frame against the programs built with Borland Pascal 7 and Bas's units, run in an emulated PC; `stars.cpp` and `stars3.cpp` are checked frame for frame against the programs built with Gardhage's RETRO library on a fixed clock; `starfld` is checked frame for frame against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames. The reconstruction is not a port.

### 7. Spherical Refraction Lens (`LENS.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 2.5D optical refraction simulation. A precomputed hemispherical displacement vector field:
  $$\Delta \vec{p} = \vec{p} \cdot \left(1 - \frac{z}{\text{radius}}\right), \quad z = \sqrt{R^2 - x^2 - y^2}$$
  sweeps across the background, bending pixels behind it.
- **Modern Twist:** Interactive mouse/keyboard movement over dynamic procedural backdrops.

### 8. Convection Fire (`3D_FCUBE.PAS`, `firecube.cpp`, `firelogo.cpp`, `fire.cpp`, `fire` & `BURN.PAS`)
- **Author:** Bas van Gaalen (1994), Johan Gardhage (retro-demoeffects), Pierre-Jean Turpeau (oldskewlish) & Frank Jan Sorensen, with Joachim Fenkes and Stefan Goehler (`BURN`); the convection fire is the gallery's own
- **Math Principle:** Two cubes set on fire, each burning through a filter that carries colours up a screen never cleared. Bas's `3D_FCUBE` fills its faces: his `u_3d` unit turns the corners in integer steps of $\tfrac{1}{256}$ turn, projects them through an eye 200 units away, sorts the faces by the mean depth $\bar z$ of their corners and fills them far to near in colour $200 + 2\bar z$, then fades
  $$c(x, y) \leftarrow \frac{c(x, y) + c(x - 2, y + 1) + c(x + 1, y + 1) + c(x, y + 2)}{4} - 1$$
  over columns 65 to 269 of rows 0 to 174, the palette running from yellow and orange through purple and blue to black. Gardhage's `firecube` draws a wireframe: his RETRO library turns the model 2 radians a second about each axis in float, draws each edge with every pixel in colour $80 + \text{RANDOM}(100)$, then blurs each pixel, in place, to the mean of the 2 beside it and the 3 under it on each of the next 2 rows, less 3 where the mean is above 3.
- **Modern Twist:** <kbd>Space</kbd> cycles seven fires, a source each. `3D_FCUBE` in mode 13h, its `u_3d` and `u_vga` polygon read from the units the program links, drawn a frame a retrace (the program runs as fast as the machine does). `firecube` on the RETRO library's model pipeline, ported in its float arithmetic, at 60 frames a second (the first told 0 s, as the library's clock starts then), its random numbers glibc's from seed 1. Both are checked frame for frame against their programs, `3D_FCUBE` run in DOSBox and `firecube` built with the library. Then Gardhage's `firelogo.cpp`, the word NEUTRINO in the VGA's 8x8 font, each dot 3×3 pixels in colour 231, in place of the picture of unknown origin the program burns, its pixels seeding the flames with random heat below their colour, and `fire.cpp`, the plain fire, from flares at random columns of the bottom ten rows, only the flames' top showing — both carried up by the library's 8-pixel blur that wraps round the edges, at 60 frames a second on 320×240, and checked frame for frame against the programs built with Gardhage's RETRO library on a fixed clock. Then Turpeau's `fire`, a four-pixel mean fire seeded along the bottom row, copied up a row from the quarter line down and dimmed so it burns taller, at 70 frames a second on 320×200 (<kbd>A</kbd>: the sample's direct algorithm over a black seed, or its pixel-function one over a seed of 31); the row below the screen that the direct one reads is 0 here, its write to the row above is left out, and the sample's <kbd>Enter</kbd>, which reprograms the CRT, is not ported. It is checked frame for frame against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames. Then `BURN`, Frank Jan Sorensen's fire, its main loop in assembler by Joachim Fenkes and its drawing through a buffer by Stefan Goehler: 121 roots under columns 90 to 210, put a column to the left on the buffer's bottom row, and each pixel from row 50 down moved a row up as
  $$p(x - r_3 + 1,\ y - 1) = p(x, y) - r_5$$
  with $r_3$ and $r_5$ from the program's own generator, 0 to 2 and 0 to 4 from the top 16 bits of Borland's seed, a pixel below 5 going out. A root below 50 and above 10 grows by $\text{Random}(\text{burnability})$, a burning one moves by $\text{Random}(41) - 20$ plus the intensity, water puts out roots near both ends, and each root is smoothed to the mean of itself and the two beside it. <kbd>M</kbd> strikes a match (the program's <kbd>Space</kbd>; one also falls at random a pass in 150), <kbd>W</kbd> throws water, <kbd>+</kbd>/<kbd>-</kbd> set the intensity, <kbd>C</kbd> clears the roots and <kbd>1</kbd>..<kbd>9</kbd> set the burnability from wood to petrol. The program ran as fast as it could; here it takes a pass a retrace, from its Randomize at 12:00:00.00, without its help screen. It is checked frame for frame against a run of the program built with BP7 in an emulated PC: the port matched all 1480 of the run's passes, its keys pressed at the same passes. Then the gallery's own: a convection automaton $\text{heat}(x, y) = \max\left(0, \frac{h(x-1, y+1) + h(x, y+1) + h(x+1, y+1) + h(x, y+2)}{4} - \text{decay}\right)$ with wind (<kbd>Left</kbd>/<kbd>Right</kbd>), cooling (<kbd>Up</kbd>/<kbd>Down</kbd>), ignition bursts (<kbd>B</kbd>) and three emitters (<kbd>1</kbd>..<kbd>3</kbd>).

### 9. Rainbow Copper Bars (`COPPER5.PAS`, `COPPER.PAS`, `COPPER2.PAS`, `COPPER3.PAS`, `COPPER4.PAS` & GFXFX2's `COPPER3.PAS` and `COPPER4.PAS`)
- **Author:** Bas van Gaalen (1994–1995); the metallic bars are the gallery's own
- **Math Principle:** A copper in text mode: DAC entry 0, the background and the border, rewritten on each of 350 scanlines. Bar $n$ is a ramp of one channel ($n \bmod 3$: red, green, blue), 64 lines up and 64 down, from a line on one sine, the bars 25 steps apart on it:
  $$\text{line}\left(s[t + 25n] + i\right)_n = i, \quad \text{line}\left(s[t + 25n] + 64 + i\right)_n = 63 - i, \quad s[t] = 112 + \operatorname{round}\left(105 \sin\tfrac{2\pi t}{255}\right)$$
  Where bars cross, their channels add up to the colours between: red and green to yellow, red and blue to magenta.
- **Modern Twist:** <kbd>Space</kbd> cycles six coppers, a source each: `COPPER5` on an emulated VGA text screen at the original's 70 retraces a second, a line's colour showing from the scanline after it as its blue reaches the DAC in the line's horizontal retrace; `COPPER`, `COPPER2` and `COPPER3`, one loop in one source (<kbd>T</kbd>: the next), copper bars that grow, a ramp of one colour, then of two, then of three and so on down the screen, written to DAC entry 0 on each scanline the same way at 70 retraces a second — `COPPER`'s cyan ramp on 278 scanlines, `COPPER2`'s red on 380 and `COPPER3`'s yellow on 380; `COPPER4`, those bars drawn once in mode 13h as a still picture, 190 rows of a yellow ramp dithered at random under four lines of a shadowed title in the BIOS's 8x16 font, the last entry of each ramp, 43 and 77, keeping the BIOS's colours as the program's palette routine writes only 83 of its table's 84 bytes, its random numbers from Turbo Pascal's seed of 0 (<kbd>Enter</kbd>: a key; one that ends starts again); GFXFX2's `COPPER3` of 1995, `COPPER5`'s loop with steeper bars, 32 steps of 2 up and 32 down, 15 steps apart on a sine of 148 about 148, on 360 scanlines, its table cleared whole each frame; GFXFX2's `COPPER4` of 1995, `COPPER5`'s bars on a sine of 100 about 100 behind 80×50 text, the first 49 lines of its own source written in colour 1 with the CRT unit, whose window keeps the 25 rows of the screen it started on, so they scroll up in the top 25 rows, and DAC entry 1, the text's colour, a rainbow of three sines, $32 + \operatorname{trunc}\left(31 \sin\tfrac{k\pi i}{175}\right)$ for $k = 1, 2, 3$ in the program's Reals, both entries written in the horizontal retrace after each of 350 lines, the first frame's scanline 0 in the BIOS's colours; and the gallery's own metallic bars on independent sines $y_i(t) = y_{\text{mid}} + A_i \sin(\omega_i t + \phi_i)$ with cylindrical highlights, a perspective mirror floor (<kbd>M</kbd>) and three colour themes (<kbd>P</kbd>). The text DOS left on the screen behind `COPPER5`, `COPPER`, `COPPER2`, `COPPER3` and GFXFX2's `COPPER3` is not known: the screen shows clear, as after `CLS`, the cursor blinking at its top left. `COPPER`, `COPPER2` and `COPPER3` are checked scanline by scanline against the colours DAC entry 0 took in the programs built with Borland Pascal 7 and Bas's units, run in an emulated PC, and `COPPER4` frame for frame; GFXFX2's `COPPER3` and `COPPER4` pixel for pixel, every frame, against the cells, attributes and DAC entries, scanline by scanline, of the programs run there.

### 10. DYPP Sinus Scroller (`SCR_DYPP.PAS`, `DYCP.PAS`, `SCR_SIN.PAS`, `GRAPHSCR.PAS`, `VGASCROL.PAS` & `SCR_VGA.PAS`)
- **Author:** Bas van Gaalen (1994–1995)
- **Math Principle:** Different-Y-Pixel-Position (DYPP) column modulation. Each vertical column $x$ of a horizontal text strip is displaced vertically by compound sine waves:
  $$y(x, t) = y_{\text{mid}} + A_1 \sin(k_1 x + \omega_1 t) + A_2 \cos(k_2 x + \omega_2 t)$$
- **Modern Twist:** `SCR_DYPP`, reconstructed: dynamic 8x8 BIOS font glyph rasterization, 24-pixel tall extruded ribbon with specular crest shading, drop shadow, and horizontal starfield drift (<kbd>Up</kbd>/<kbd>Down</kbd>: amplitude, <kbd>Left</kbd>/<kbd>Right</kbd>: speed, <kbd>T</kbd>: text, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles six scrollers, a source each: the `SCR_DYPP` reconstruction, then five of Bas's at 70 retraces a second in mode 13h (<kbd>Enter</kbd>: a key): `DYCP`, a line of text whose characters each ride their own point of a sine, in the VGA's 8x8 font where the program read the BIOS font of Bas's card, its erasing by the counter less one leaving the old pictures behind as the counter wraps from 255 to 0; `SCR_SIN`, the scroll of Future Crew's Unreal as Bas saw it, the 8x8 font as loose dots two pixels apart on two sines in moving rainbow stripes, its word counters pausing the scroll a column at each wrap and taking the stripes below 0 on from 15, not 59; `GRAPHSCR`, his “first assembler try-outs”, the 8x8 font at twice its size along the screen's foot in rows of blue, light blue and cyan, 2 pixels a retrace, only its text's lines moved where the program's copy ran on over the screen's empty top lines; `VGASCROL`, the 8x8 font of INT 43h a pixel a retrace in rows from blue to light cyan and back; and `SCR_VGA`, the 8x16 font a pixel a retrace in the BIOS palette's hues, shifting with the line, the column and the character. `GRAPHSCR` and `VGASCROL` never show their text's last character, a space: like the programs, they start again one short of the end. The five are checked frame for frame against the programs built with Borland Pascal 7 and Bas's units, run in an emulated PC; the reconstruction is not a port.

### 11. Realtime Julia Fractal (`FRACTAL3.PAS`, `FRACZOOM.PAS` & `mandelbrot.cpp`)
- **Author:** Bas van Gaalen (1994) & Johan Gardhage (retro-demoeffects)
- **Math Principle:** Iterated complex quadratic mapping:
  $$z_{n+1} = z_n^2 + c, \quad z, c \in \mathbb{C}$$
  A point escapes to infinity if $|z_n|^2 = \text{norm}(z_n) > 4$.
- **Modern Twist:** `FRACTAL3`, reconstructed: evaluated in **real time at 60+ FPS** using `euler::complex<float>`, with dynamic orbit parameter morphing $c(t)$, exponential zoom, interactive panning, classic presets (Douady's Rabbit, Frost Dendrite, Dragon, San Marco), and smooth VGA DAC palette cycling (the arrow keys: pan, <kbd>W</kbd>/<kbd>S</kbd>: zoom, <kbd>O</kbd>: morph the orbit, <kbd>1</kbd>..<kbd>4</kbd>: seeds, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles three fractals, a source each: the `FRACTAL3` reconstruction; Bas's `FRACZOOM`, the Julia set of $c = 0.3 - 0.5i$ drawn six times at widening windows of the plane, then played back and forth as a zoom, a picture a retrace, at 70 retraces a second in mode 13h (<kbd>Enter</kbd>: a key) — the program drew each picture column by column as fast as the PC computed it, here a column a retrace, so the six take 27 seconds; its 80x87 doubles are long doubles here, the same 64-bit precision with GCC and Clang on the x86 (MSVC's long double is a double, so there an orbit at the set's edge can leave an iteration sooner or later), and its third picture is all of `FRACT3A`; and Gardhage's `mandelbrot.cpp`, the Mandelbrot set, up to 255 iterations a pixel, zooming in faster each frame as it drifts left along the set's edge until, past what a double resolves, the picture breaks into blocks, as the program's did, at 60 frames a second on 320×240. Only `FRACZOOM`'s back-and-forth playback is checked against the program's pictures, built with Borland Pascal 7 and run in an emulated PC; `mandelbrot.cpp` is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock; the reconstruction is not a port.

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

### 14. Phosphor Lissajous Trails (`FADEPLOT.PAS`, `PLOT.PAS`, `DOTS3.PAS`, `linedance2.cpp` & `lissajou`)
- **Author:** Bas van Gaalen (1994), Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish)
- **Math Principle:** High-harmonic 3D parametric space curves with in-place framebuffer decay:
  $$x(t) = A_x \sin(\omega_x t + \phi_x), \quad y(t) = A_y \sin(\omega_y t), \quad z(t) = A_z \cos(\omega_z t)$$
  $$\text{pixel}(x, y, t) \leftarrow \max(0, \text{pixel}(x, y, t-1) - \text{decay})$$
- **Modern Twist:** `FADEPLOT`, reconstructed: evaluated with `euler::vec3<float>` and `euler::quaternion<float>`, rendering 3D topological knots (Trefoil knot, 3:4:5 Lissajous ribbon, Torus knot, Figure-8) with simulated CRT phosphor persistence and authentic P1 Green, P3 Amber, and Cyan CRT phosphor palettes (<kbd>Left</kbd>/<kbd>Right</kbd>: rotate, <kbd>Up</kbd>/<kbd>Down</kbd>: decay, <kbd>W</kbd>/<kbd>S</kbd>: zoom, <kbd>K</kbd>: knot, <kbd>C</kbd>: phosphor, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles five curves, a source each: the `FADEPLOT` reconstruction; Bas's `PLOT`, a chain of 76 dots on the sums of two sines across and two down, drawn ten times a retrace, each time further along and brighter, so a bright head runs ahead of nine dimmer shades, its sines Turbo Pascal's software Reals, which round 49 of them away from 0 to 25 where a double's sine gives 24, and `DOTS3`, a random figure of 361 to 703 dots on a sine table, striped in one of seven colour ramps, with “ press a key ” jumping to a random place every 150 retraces, its time of day starting at 12:00:00.00, so the first figure is always the same, and <kbd>Enter</kbd>, which ends a run, rolling the next — both at 70 retraces a second in mode 13h (<kbd>Enter</kbd>: a key); Gardhage's `linedance2.cpp`, 360 dots on a curve of three sines that turns a degree a frame, from dark red to near white by how far right they are, at 60 frames a second on 320×240; and Turpeau's `lissajou`, seven 3D knots of 1024 additive 3×3 splats in perspective, the screen dimmed to 0.7 each frame so they leave phosphor trails, at 70 frames a second on 320×200 (<kbd>K</kbd>: knot, <kbd>Enter</kbd>: stop and restart the turning, <kbd>A</kbd>: trails). `PLOT` and `DOTS3` are checked frame for frame against the programs built with Borland Pascal 7 and Bas's units, run in an emulated PC; `linedance2.cpp` is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock; `lissajou` is checked frame for frame against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames. The reconstruction is not a port.

### 15. 3D Translucent Glass (`TRNSVECT.PAS`, `3D_TRANS.PAS` & `3D_HOLE.PAS`)
- **Author:** David Dahl (1994) & Bas van Gaalen (1994); the glass polyhedra are the gallery's own, after Bas's programs
- **Math Principle:** `TRNSVECT`'s facets are bits of the palette index, ORed over the background, so each overlap shows in entries of its own:
  $$I(x, y) = B(x, y) \mid 32 f_1(x, y) \mid 64 f_2(x, y) \mid 128 f_3(x, y), \quad x' = 160 + \frac{200 x}{z + 200}$$
  The gallery's own glass adds its faces' tints, saturating:
  $$I(x, y) \leftarrow \min(255, I_{\text{cur}}(x, y) + I_{\text{poly}})$$
- **Modern Twist:** The gallery's own polyhedra, not a port: orientation tracked with `euler::quaternion<float>`, face normals by `euler::cross()`, the faces in any order since a saturating add does not depend on it, Fresnel edge brightening, three geometries (Cube, Octahedron diamond, Hollow hexagonal torus: <kbd>P</kbd>) and three tints (Emerald Cyan, Amethyst Ruby, Amber Sun: <kbd>C</kbd>), turned with the arrow keys and zoomed with <kbd>W</kbd>/<kbd>S</kbd> (<kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles two glasses, a source each: David Dahl's `TRNSVECT`, three facets of a box in red, green and blue turning 5, 10 and 1 degrees a retrace about $x$, $y$ and $z$ over a grey grid of 5×5 cells whose colours slide a row a retrace, so that it scrolls up, each facet's edges walked by Dahl's own line rule into a list of row ends and its colour ORed over each row, at 70 retraces a second in mode 13h (<kbd>Enter</kbd>: a key, which ends it, and it starts again); and the gallery's own polyhedra. `TRNSVECT` is checked frame for frame against the program built with Borland Pascal 7, run in an emulated PC, over all 360 frames of its cycle.

### 16. 3D Sine Wave Dot Matrix Field (`DOTS1.PAS` & `DOTS2.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 850-particle vector dot matrix field modulated by multi-harmonic sinusoidal waves:
  $$\vec{P}_i(t) = q \cdot (x(i, t), y(i, t), z(i, t)) \cdot q^{-1}, \quad x, y, z = \sum A_k \sin(\omega_k i \pm t)$$
- **Modern Twist:** Multi-axis quaternion rotations, depth-cued $1/z$ perspective point magnification and halo scattering, simulated CRT phosphor decay persistence, and multiple field topologies (Undulating Ribbon, Torus Vortex, 3D Cube Grid).

### 17. Bouncing Physics Spheres (`BOUNCE.PAS` & `bball`)
- **Author:** Bas van Gaalen (1994) & Pierre-Jean Turpeau (oldskewlish)
- **Math Principle:** Kinematic bouncing physics with gravity integration, velocity damping, and coefficient of restitution $e$:
  $$y(t) = y_0 + v t - \frac{1}{2} g t^2, \quad v' = -e \cdot v$$
  Volume-preserving squash & stretch deformation upon floor impact: $r_x \cdot r_y = R^2$.
- **Modern Twist:** `BOUNCE`, reconstructed: perspective elliptical ground shadow projection scaling with altitude, 3D spherical Lambertian diffuse shading with Blinn-Phong specular highlight, multiple interactive spheres, and variable gravity/restitution (<kbd>D</kbd>: drop a ball, <kbd>Up</kbd>/<kbd>Down</kbd>: gravity, <kbd>Left</kbd>/<kbd>Right</kbd>: restitution, <kbd>C</kbd>: colour theme, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles two balls, a source each: the `BOUNCE` reconstruction, and Turpeau's `bball`, a jelly ball bouncing for ever: it falls and drifts in floats until it touches the floor, flattens there along an eased spring for $\pi\sqrt{m/k}$ of its time, then leaves at a random speed, wobbling as a damped spring $e^{-6t}\cos(16\pi t)$ on the way up, its ellipses drawn as the x86 framework draws them, at 70 frames a second on 320×200. `bball` is checked frame for frame against the sample built with Turpeau's framework on a fixed clock; the reconstruction is not a port.

### 18. Electric Field Lines & Equipotential Contours (`FIELD.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Coulomb's law vector field numerical integration and scalar potential equipotential heatmap:
  $$\vec{E}(\vec{r}) = \sum q_i \frac{\vec{r} - \vec{r}_i}{|\vec{r} - \vec{r}_i|^3}, \quad V(\vec{r}) = \sum \frac{q_i}{|\vec{r} - \vec{r}_i|}$$
- **Modern Twist:** Real-time Runge-Kutta/Euler field line integration emerging from positive charges and terminating on negative charges, animated orbital charge dynamics, and scalar equipotential contour heatmap overlay.

### 19. Spiral & Twister (`SPIRAL.PAS`, `SCR_SPRL.PAS`, `twister2.cpp` & `twister`)
- **Author:** Bas van Gaalen (1994–1995), Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish); the twisting column, polar spiral and ribbon are the gallery's own
- **Math Principle:** A scroll text turned on its side and strung along a sine: each column $x$ holds a row of the 8x8 ROM font, the rows moving a column left a retrace, and the row's 8 bits are drawn as 8 pixels from $x$ on, on the sine's scanline, so where the sine is flat the next columns cover most of them:
  $$\text{pixel}\left(x + k,\ s[x]\right) = \text{row}[x] \text{ bit } (7 - k) \ ?\ \text{colour} : 0$$
  `SPIRAL` keeps the sine still, $s[x] = 168 + \operatorname{round}\left(22 \sin\tfrac{5\pi x}{320}\right)$ over 2.5 periods; `SCR_SPRL` ("an oldy a-la Amiga") moves it a step a retrace, $s = 50 + \operatorname{round}\left(20 \sin\tfrac{4\pi (x + j)}{255}\right)$, clearing the last retrace's pixels first. Both colour a column light cyan where the sine's cosine is positive and cyan elsewhere.
- **Modern Twist:** <kbd>Space</kbd> cycles five spirals, a source each: `SPIRAL` and `SCR_SPRL` in mode 13h at the original's 70 retraces a second, quirks kept (`SPIRAL` never shows its text's last character; `SCR_SPRL` starts with its text's length byte, `;`); Gardhage's `twister2.cpp`, a square bar twisting along the screen, each column turned by sines of its position and the time, a line of text scrolling round its faces, each face shaded by its depth, the text drawn in the VGA's 8x16 font, each row twice, where the program wraps a 320×32 picture of it round the bar, at 60 frames a second on 320×240; Turpeau's `twister`, a square bar 90 pixels wide twisting down the screen, its faces in red, green, magenta and blue ramps, with a black outline at its edges and its middle and a drop shadow, at 70 frames a second on 320×200 (<kbd>T</kbd>: the sample's three styles, each face shaded from edge to edge in 16.16 fixed point, one shade a face by its far edge, or the face's own colour); and the gallery's own (<kbd>M</kbd>: mode, <kbd>C</kbd>: palette, <kbd>Up</kbd>/<kbd>Down</kbd>: twist, <kbd>Left</kbd>/<kbd>Right</kbd>: speed, <kbd>R</kbd>: reset) — a Gouraud-shaded twisting column $\theta(y, t) = \omega t + y \cdot k_t + A \sin(k_w y)$, a logarithmic polar spiral vortex ($r = |z|, \theta = \arg(z)$ via `euler::complex<float>`) and a sine ribbon. `twister2.cpp` is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock; `twister` is checked frame for frame against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames.

### 20. Radar Scope Sweep (`SWEEP.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** 360-degree rotating polar beam with Bresenham line sweep, analog CRT phosphor persistence decay, and dynamic radar targets:
  $$x = x_0 + R \cos(\omega t), \quad y = y_0 + R \sin(\omega t), \quad I_{k+1} = \max(0, I_k - \delta)$$
- **Modern Twist:** Rotating beam with soft edge trails, concentric range rings, azimuth crosshairs, dynamic drifting target blips with heading vectors and illuminated phosphor decay trails, and multiple phosphor modes (P31 Green, P20 Amber, Sonar Blue).

### 21. 3D Vectorballs (`VECTBALL.PAS`)
- **Author:** Maple Leaf (Gruian Radu), 1996-97, with his units ENGINE3D and XMODE, the latter his adaptation to Pascal of Kaos of Black Magic's C++; the shaded vectorballs are the gallery's own
- **Math Principle:** 48 balls turned by the rotation $\theta$ about $z$ and the tilt $\varphi$ about $x$, from tables of 256 times each degree's sine and cosine, each product integer and each sum shifted down 8 bits, then projected:
  $$x' = x\cos\theta - y\sin\theta, \quad u = x\sin\theta + y\cos\theta, \quad y' = u\sin\varphi + z\cos\varphi + y_0, \quad z' = 300 + u\cos\varphi - z\sin\varphi,$$
  $$(X, Y) = \left(160 + \frac{250\,x'}{z'},\; 100 - \left\lfloor \frac{14\,q}{16} \right\rfloor\right), \qquad q = \frac{250\,y'}{z'},$$
  the quotients rounded toward 0, the balls drawn far to near in eleven sizes, $\lfloor (z' - 270)/16 \rfloor$ held to 0 to 10. Part one morphs through eight forms, each coordinate stepping 1 a pass toward the next form's; part two sends the balls round and up and down through a table of heights, $h_k = \lfloor 100 \sin(\pi k / 256) \rfloor$, at 1 to 4 places a pass, the viewer's $y_0$ coming from $-40$ to 0 as the heights fall.
- **Modern Twist:** The program as it ran, a pass a retrace, on mode 13h unchained: four pages drawn in turn, the VGA showing the one drawn the pass before, and Maple Leaf's logo drawn on each. Its tables are worked out in Turbo Pascal's software Reals, the System unit's sum, product, quotient and sine series ported bit for bit (`runtime/turbo_pascal_real`), so the cosine of 0° and the sine of 90° come to 255 and the sine of 150° to 128, where doubles give 256, 256 and 127; the engine's shifts make 14/16 of the height, where its comment says 13/16. Its fades wait for horizontal retraces: FadeOut steps every scanline and FadeIn every 128, so on a VGA a frame showed FadeOut's 64 steps down its top, or FadeIn's in bands of 128 scanlines; here a frame shows the step its first scanline showed. Its timer moved the balls 70 times a second, out of step with the VGA's 70.086 retraces; here each retrace's pass moves them once, as a timer in step would. Its `Randomize` reads 12:00:00.00; the logo, which it asked at its start whether to show, is shown (<kbd>Enter</kbd>: a key, which ends a part after the pass it is pressed for; one pressed during the fade before part two waits in the BIOS's buffer for part two's first pass, and a key held counts once, where the BIOS repeated it). After part two it fades in on a black screen and writes its credits in text mode; here it starts again. Checked frame for frame against the program built with Borland Pascal 7 and the units its archive ships, its timer's work done at each retrace, run in an emulated PC with the VGA's four planes: all 4588 frames of both parts and the fades between and after them, 340 frames with <kbd>Enter</kbd> pressed in part one and again during the fade, and 458 with it pressed once.
- **Programs:** <kbd>Space</kbd> cycles two vectorball programs, a source each: `VECTBALL`; and the gallery's own vectorballs, a hollow cube, a double helix and a torus knot of balls turned by `euler::quaternion<float>` and projected with perspective,
  $$\vec{P}'_i = q \cdot \vec{P}_i \cdot q^{-1}, \quad x_s = \frac{x D}{z + z_0}, \quad r_s = \frac{R D}{z + z_0},$$
  sorted far to near and each drawn as a sphere lit diffuse and specular (<kbd>M</kbd>: shape, <kbd>C</kbd>: theme, arrows: rotate, <kbd>W</kbd>/<kbd>S</kbd>: zoom, <kbd>R</kbd>: reset).

### 22. 2D Wave Equation Fluid Caustics (`water.cpp` / `symwater`)
- **Author:** Johan Gardhage & Tran / Renaissance (1990s Demoresearch)
- **Math Principle:** Numerical integration of 2D discrete wave equation finite difference approximation:
  $$h_{t+1}(x, y) = \left(\frac{h_t(x-1, y) + h_t(x+1, y) + h_t(x, y-1) + h_t(x, y+1)}{2} - h_{t-1}(x, y)\right) \cdot d$$
  Surface normal gradient $\nabla h = (\partial h / \partial x, \partial h / \partial y)$, and Snell's law optical ray-bending $(x', y') = (x, y) - r \nabla h$.
- **Modern Twist:** Procedural mosaic pool tiles with dynamic caustic refraction, interactive rain droplets, viscosity damping controls, and multiple fluid themes (Azure Pool, Emerald Lagoon, Molten Lava).

### 23. 2D Scalar Potential Field Metaballs (`metaballs.cpp`, `blobs.cpp`, `metaballs2.cpp` & `metaball`)
- **Author:** Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish); the iridescent field is the gallery's own
- **Math Principle:** `metaballs.cpp` sums, at every pixel, each ball's radius over its distance, and lights the pixel white where the sum reaches the threshold:
  $$\sum_{i=1}^{5} \frac{50\, r_i}{\left\| p - p_i \right\|} \ge 50$$
  `blobs.cpp` adds a radial blob, $255\,(0.7 - f^2)^{3.3}$ with $f = d^2 / R^2$, to the screen for each of 160 blobs, clamped at 255, so the overlaps glow; each blob steps $-2$ to $2$ a frame at random, and one that reaches an edge starts again from the middle.
- **Modern Twist:** <kbd>Space</kbd> cycles five fields, a source each: `metaballs.cpp` and `blobs.cpp` on the RETRO library's 320×240 screen at 4:3, a frame a retrace of a 60 Hz display, with glibc's `rand()`, the originals' generator on Linux, from seed 1 (the library seeds it with the time, so the originals start differently each run; the ports start the same); Gardhage's `metaballs2.cpp` on the same screen, four balls of strength 1000 to 10000 on fixed ellipses of one angle, their fields $r_i / d^2$ added at every pixel and lit through a palette of a cosine and a sharp specular power of it, the angle moving 100 degrees a second, a whole degree at a time; Turpeau's `metaball`, eight metaballs on Lissajous paths, each pixel the sum of their fields $m^2 / r^2$ in 20.12 fixed point, through a lit palette, at 70 frames a second on 320×200 (<kbd>T</kbd>, the sample's <kbd>Space</kbd>: its six styles, a white core, hard edges, a black core, an outline, terraces and contour lines; <kbd>L</kbd>: its three shininesses); and the gallery's own inverse-square field $V(x, y) = \sum_i R_i^2 / \left((x - x_i)^2 + (y - y_i)^2 + \epsilon\right)$ in three styles (<kbd>M</kbd>): iridescent chrome, solid blobs with a specular rim, and contour rings. `metaballs2.cpp` is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock; `metaball` is checked frame for frame against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames.

### 24. Realtime Phong Bump Mapping (`bump.cpp` / `bump2d`)
- **Author:** Classic demoscene effect (Gardhage / Turpeau)
- **Math Principle:** Surface normal gradient displacement and Phong specular illumination:
  $$\vec{N} = \left(-\frac{\partial h}{\partial x}, -\frac{\partial h}{\partial y}, 1\right), \quad I = \vec{N} \cdot \vec{L} + (\vec{N} \cdot \vec{H})^\alpha$$
- **Modern Twist:** Fast spherical normal lightmap lookup table, interactive spotlight tracking, and 3 procedural heightmaps (Emblem, Circuit Board, Maze Labyrinth).

### 25. Texture Rotozoomer (`TEXTURE.PAS`, `LABER.PAS` & `rotozoom.cpp`)
- **Author:** Stefan Ohrhallinger, "The Faker" of AARDVARK (1993), and Daniel Vollmer, Fusion (1996), after Paul H. Kahler's rotozoomer; the procedural rotozoomer is the gallery's own, after Johan Gardhage's `rotozoom.cpp` (retro-demoeffects) and Pierre-Jean Turpeau's `rotozoom` (oldskewlish)
- **Math Principle:** `TEXTURE` steps one 32-bit sum along each row, a texel's row the top byte of its high half and its column the top byte of its low half:
  $$r = \frac{\text{IncX}\,(x - 159) + \text{IncY}\,y}{256}, \quad c = \frac{\text{IncY}\,(x - 99) - \text{IncX}\,y}{256}, \quad \text{IncX} = 4d \sin d^\circ, \ \text{IncY} = 4d \cos d^\circ$$
  `LABER` steps 8.8 fixed-point coordinates over an XOR texture, $\text{texel}(u, v) = u \oplus v$, by a 'right' vector a pixel and a 'down' one, 0.6 as long and a quarter turn on, a row:
  $$(u, v) \leftarrow (u, v) + z\,(\cos\theta, \sin\theta) \text{ a pixel}, \qquad (u_0, v_0) \leftarrow (u_0, v_0) + 0.6\,z\,(-\sin\theta, \cos\theta) \text{ a row's start}$$
  The gallery's own is an affine 2D transformation:
  $$\begin{pmatrix} u \\ v \end{pmatrix} = \frac{1}{s(t)} \begin{pmatrix} \cos \theta(t) & -\sin \theta(t) \\ \sin \theta(t) & \cos \theta(t) \end{pmatrix} \begin{pmatrix} x - x_c \\ y - y_c \end{pmatrix}$$
- **Modern Twist:** The gallery's own rotozoomer, not a port: constant scanline differential stepping $(\Delta u_x, \Delta v_x)$, 3 procedural textures (Checker Rosette, Cyber Circuit, Geometric Labyrinth: <kbd>T</kbd>), 3 colour themes (<kbd>C</kbd>), turned with <kbd>Left</kbd>/<kbd>Right</kbd> and zoomed with <kbd>Up</kbd>/<kbd>Down</kbd> (<kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles three rotozoomers, a source each: Stefan Ohrhallinger's `TEXTURE`, AARDVARK's mascot from `KEWLAARD.SPR`, its first 256 columns a 256×256 texture, tiled and turned over the whole screen by a degree $d$ that goes from 0 to 360 and back, one a retrace, its steps $4d$ long, so that a texel is a pixel near $d = 64$ and the picture shrinks as it turns further, a carry from the column's half of the sum into the row's as the program's 32-bit add gives, at 70 retraces a second in mode 13h (<kbd>Enter</kbd>: a key, which ends it, and it starts again); Daniel Vollmer's `LABER`, which redraws a pass only every fourth pixel of every second row, from one of the eight offsets of a 4×2 cell, onto a buffer it never clears, so the turning, zooming, wandering pattern smears, and with two planes draws two offsets a pass, the second plane turned the other way, so the planes interleave as a dither (<kbd>1</kbd>/<kbd>2</kbd>: one plane or two, the program's question, starting it again; it starts with two). Its wait for a retrace read 3D4h, the CRTC's index, in place of the input status at 3DAh; the index the mode set leaves has bit 3 on and nothing writes it again, so it never waited; here a pass takes a retrace. Then the gallery's own. `TEXTURE` is checked frame for frame against the program built with Borland Pascal 7 and its author's MCGA unit, run in an emulated PC, over all 720 frames of its cycle; `LABER`, built with Borland Pascal 7 and run the same way, over a full cycle of 1024 passes in two planes and 297 in one.

### 26. 3D Textured Cylinder Rototunnel (`rototunnel.cpp` & `wormhole`)
- **Author:** Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish, after Calogiuri Enzo Antonio); the plasma tunnel is the gallery's own
- **Math Principle:** Polar-to-Cartesian cylinder coordinate mapping:
  $$u = \frac{\text{atan2}(y, x)}{\pi} \cdot 128 + u_0(t), \quad v = \frac{D}{\sqrt{x^2 + y^2}} + v_0(t)$$
- **Modern Twist:** `rototunnel.cpp`, reconstructed as the classic effect: Lissajous camera sway displacement, $1/z$ distance attenuation with linear depth fog, and 3 seamless procedural 256×256 textures (Checkered Stone, Cyber Hex, Organic Ribs) (<kbd>P</kbd>: pattern, <kbd>C</kbd>: theme, <kbd>Up</kbd>/<kbd>Down</kbd>: speed, <kbd>Left</kbd>/<kbd>Right</kbd>: roll, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles three tunnels, a source each: the `rototunnel.cpp` reconstruction; Turpeau's `wormhole`, a 16×16 texture scrolled through a map of bent rings, so the tunnel's mouth sits off the middle, the palette fading to black and back every ten seconds on another of two maps and three textures, at 70 frames a second on 320×200 (<kbd>M</kbd>, the sample's <kbd>Space</kbd>: the map itself, in greys); the maps are the sample's generator's, the textures made in code in place of the sample's pictures of unknown origin, and the scroll's steps wrap in unsigned ints as on the x86; and the gallery's own plasma tunnel, a fractal plasma grown by midpoint displacement (`fill_fractal`, the landscape's) lining the tunnel of the upper half, $u = 128 \cdot \text{atan2}(dy, dx)/\pi$ and $v = 6000/\sqrt{dx^2 + dy^2}$ moving with time, the far end black within 6 pixels of the middle, row $100 + k$ showing row $99 - k$ in darker, bluer colours as water would, the 127 colours turning a step every 40 ms (<kbd>P</kbd>: palette, <kbd>+</kbd>/<kbd>-</kbd>: speed, <kbd>R</kbd>: a new plasma). `wormhole` is checked frame for frame, on the port's textures, against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames; the reconstruction is not a port.

### 27. Environment-Mapped 3D Objects (`TEX.PAS`, `TEX3.PAS` & `3D/TEX.PAS`)
- **Author:** Daniel Vollmer, Fusion (1996), with his GRAPH.ASM and CALC.ASM and 3D/TEX's own GRAPH.ASM, his engine's fixed-point routines after Tigerturtle (Christian Schmidt), with thanks to Tigerturtle and Krash for their help; the chrome polyhedra are the gallery's own, after Johan Gardhage's `environcube.cpp`
- **Math Principle:** An object turned by $a$ about $x$, $2a$ about $y$ and $-a$ about $z$, $a$ one 512th of a turn more each pass, from tables of $65535 \sin$ and $65535 \cos$, in 16.16 fixed point, each product bits 16 to 47 of the 64-bit one, then projected:
  $$\mathbf{p}' = R_z(-a)\,R_y(2a)\,R_x(a)\,\mathbf{p}, \qquad (X, Y) = (160, 100) + \frac{128\,(p'_x, p'_y)}{p'_z + 40},$$
  the quotients rounded toward 0. Each corner's normal $\mathbf{n}$, its faces' averaged, turned with it, reads the environment at $(n_x + 1,\, n_y + 1) \cdot 16384$. Each face whose turned normal's $z$ is under $\tfrac15$ is filled a row at a time over a depth buffer, its corners' depths $z/64$, its texture's corners fixed by the edges' numbers; a pixel nearer than the buffer holds takes the shade of its texel $t$, 0 to 9, and its environment value $e$, 0 to 127:
  $$\text{shade}(t, e) = \left\lfloor \tfrac12 \operatorname{round}\left(28t \cdot \frac{e}{355}\right) \right\rfloor \;(e \le 100), \qquad \left\lfloor \tfrac12 \operatorname{round}\left(28t \cdot \frac{e}{355 - \frac{e - 101}{0.26}} + \frac{e - 101}{1.6875} + \frac{4\,(e - 101)(9 - t)}{27}\right) \right\rfloor,$$
  or 63 where the second rounds to 127 or more. `TEX3` moves each turned point $k$, counted from 1, on pass $t$, counted from 0, and bends its normal before it is shown, its angles in 512ths modulo 512:
  $$\mathbf{p}' \mathrel{+}= \bigl(S(64t + 128k),\; C(32t + 64k),\; 2S(64t + 128k)\bigr), \qquad (n_x, n_y) \mathrel{+}= (u, -u), \quad u = \tfrac14 S(8t + 128k),$$
  $S$ and $C$ the tables' $65535 \sin$ and $65535 \cos$, $u$ rounded toward 0, the normal's two held to $\pm 65535$. `3D/TEX` shows the object twice a pass, $X = 160 + 128\,(p'_x \mp 2)/(p'_z + 40)$: shifted left in red on the even columns, then, the depth buffer cleared, shifted right in blue on the odd ones.
- **Modern Twist:** `TEX` as it ran, on mode 13h. Its tables are worked out in Turbo Pascal's software Reals (`runtime/turbo_pascal_real`), each sine, cosine and shade checked against BP7's own. Its texture is TEXTURE.002's first 32 rows, each texel 2 pixels wide and 4 high, the loop that reads it copying its last rows past the segment's end and so round to its start, where its first two rows become its last; the environment is the left half of `128X256.RAW`. Its normals are made length 1 over a square root of their squares' sum, which wraps in 32 bits, so the cube's faces' come out about 9 long, and the facing test sees them so. It asked at its start, in text mode, for an object, then whether to show it twice and in two colours, which change nothing in it: the first answer is never read and the second's line is commented out. Here it starts as after Return, N and N, with the torus BOINGTOR (<kbd>O</kbd>: the next object, starting it again as its answer would: the cube its C answer made, then CUBOID, FACE, TOR4, VDOPC, X and Y, then BOINGTOR again). It ran as fast as it could; here a pass takes a retrace. It ran until Esc, then wrote how fast it had run; here it runs until the card is left. Checked frame for frame against the program built from its source with Borland Pascal 7 and its archive's GRAPH.OBJ and CALC.OBJ, run in an emulated PC and answered at its start: all 593 passes of a run with BOINGTOR, 523 with each of the cube, CUBOID, TOR4, VDOPC, X and Y, and 1182 with FACE, each object's whole cycle of 512 passes, the faces of FACE, X and Y reaching past the screen's top and bottom; the program as shipped gives the same passes for BOINGTOR.
- **Programs:** <kbd>Space</kbd> cycles four programs, a source each: `TEX`; `TEX3`, TEX's program wobbling, with its own palette, a blue ramp and a violet one 128 on, and its two answers live: Double draws the object a second time each pass, turned by $-2a$ about $x$, $a$ about $y$ and $2a$ about $z$, over the first in the same buffers, and Two Colours gives the first, third and every other face the second ramp (<kbd>O</kbd> as `TEX`'s; <kbd>D</kbd>: Double, <kbd>T</kbd>: Two Colours, each starting it again with the answers so far, as answering them would; it starts as after Return, N and N); `3D/TEX`, TEX's objects for red and blue glasses, each view on every other column, the spans' counts halved and their steps over the half: its palette makes entries 0 to 63 red and 64 to 127 blue, so the blue view's darkest shade, 63, is red; its third answer, Wobble, turns on TEX3's wobble, and its second, Double, is set again each pass by its own draw, so changes nothing and gets no key (<kbd>O</kbd> as `TEX`'s; <kbd>W</kbd>: Wobble, starting it again; it starts as after Return, N and N). Both ran as fast as they could; here a pass takes a retrace. They ran until Esc, then wrote how fast they had run; here they run until the card is left. `TEX3` is checked frame for frame against the program built from its source with Borland Pascal 7 and the TEX directory's GRAPH.OBJ and CALC.OBJ, run in an emulated PC and answered at its start: all 586 passes of a run with BOINGTOR, 516 with each of the cube, CUBOID, TOR4, VDOPC, X and Y, and 541 with FACE, 516 answered Y to Double, to Two Colours and to both for BOINGTOR, 563 to both for FACE and 516 for X, each a whole cycle of 512 passes, the wobble's too; the program as shipped gives the same passes for BOINGTOR. `3D/TEX` against its program built with its own directory's GRAPH.OBJ and CALC.OBJ: all 586 passes with BOINGTOR, 516 with each of the cube, CUBOID, TOR4, VDOPC, X and Y, and 513 with FACE, and answered Y to Wobble, 516 for BOINGTOR and X and 543 for FACE; a run answered Y to Double gives the same passes as N, and the program as shipped the same passes for BOINGTOR. Then the gallery's own chrome polyhedra, spherical environment reflection mapping,
  $$\vec{R} = 2(\vec{N} \cdot \vec{V})\vec{N} - \vec{V}, \quad (u, v) = \left(R_x \cdot 115 + 128, R_y \cdot 115 + 128\right),$$
  with 3D quaternion rotation via `euler::quaternion<float>`, triangle rasterization interpolating the map's coordinates at each pixel's centre, Painter's algorithm depth sorting, and multiple geometric solids (Chrome Cube, Diamond Octahedron, Hexagonal Prism) (<kbd>M</kbd>: shape, <kbd>C</kbd>: environment map, arrows: rotate, <kbd>W</kbd>/<kbd>S</kbd>: zoom, <kbd>R</kbd>: reset).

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

### 31. 100 Additive Transparent Sprites (`SPRITES2.PAS`, `SPRITES.PAS`, `SPRITES1.PAS`, `SPRITES3.PAS` & `bobs`)
- **Author:** Bas van Gaalen (1994–1995), David Dahl (`SPRITES2.PAS`, 1995) & Pierre-Jean Turpeau (oldskewlish)
- **Math Principle:** Hardware-free additive transparency on 256-color VGA via bit-mask channel combining:
  $$P \leftarrow P_{\text{bg}} \mid S_{\text{rgb}}, \quad \text{Red} (8) \mid \text{Green} (16) \to \text{Yellow}, \quad \text{Red} (8) \mid \text{Blue} (32) \to \text{Magenta}, \quad \dots$$
- **Modern Twist:** `SPRITES2`, reconstructed: 100 concurrent Lissajous figure-8 trajectories, translucent bit 7 (128) backdrop overlay with authentic 1995 message, swirling gravitational whirlpool, and customizable swarm formations (<kbd>F</kbd>: formation, <kbd>+</kbd>/<kbd>-</kbd>: sprite count, <kbd>B</kbd>: backdrop, <kbd>C</kbd>: palette, <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles five sprite programs, a source each: the `SPRITES2` reconstruction; Bas's `SPRITES`, ten 17×17 rings bouncing at random speeds over a pattern of squares' differences that scrolls a pixel left a retrace, its quirks kept (the pattern's copy reads as far past its end as it has scrolled, so the first sprites' pictures show at the end of the bottom line; the second picture starts on the first's last pixel; $|x^2 - y^2|$ wraps in words), `SPRITES1`, 100 8×8 balls on sums of a sine and a cosine over a diagonal gradient, and `SPRITES3`, 200 solid 3×3 sprites lit on their top left over diagonal bands — all three drawn into a screen in memory and copied to the VGA a retrace, at 70 retraces a second in mode 13h, the border colours `SPRITES1` and `SPRITES3` set to time their drawing left outside the picture (<kbd>Enter</kbd>: a key); and Turpeau's `bobs`, a snake of shaded 32×32 bobs on two sines in each axis, two from the 52nd frame and one more each frame after, until 1025 and 1024 alternate, drawn opaque over teal, at 70 frames a second on 320×200 (<kbd>R</kbd>, the sample's <kbd>Space</kbd>: start again with new steps). `SPRITES`, `SPRITES1` and `SPRITES3` are checked frame for frame against the programs built with Borland Pascal 7 and Bas's units, run in an emulated PC; `bobs` is checked frame for frame against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames. The reconstruction is not a port.

### 32. Blinking / Twinkling Stars (GFXFX2's `STARS.PAS`)
- **Author:** Bas van Gaalen (1995); the constellations and shooting stars are the gallery's own, after `STARS2.PAS`, `STARS`'s earlier version on the CRT unit, which puts a star out a phase sooner
- **Math Principle:** Asynchronous stellar scintillation with 21-phase luminance envelopes and dual $5 \times 5$ diffraction flare bitmasks:
  $$P(x, y) = \text{bitmask}[\text{phase} > 10, \Delta x, \Delta y] + \text{col} + \text{phase}$$
  Stars take one of six palette bands of 30 entries (red, green, blue, yellow, cyan, white): 10 rising to 60, 10 falling, 10 black, so a star brightens, fades and goes out in its band.
- **Modern Twist:** <kbd>Space</kbd> cycles two skies, a source each. GFXFX2's `STARS`: 100 stars, each waiting a random 0 to 19 passes, then lit at a random place in a random band and moved a phase a pass through its 21, a pass every two retraces, nothing cleared, its random numbers seeded from the time of day, which starts at 12:00:00.00, so the first sky is always the same (<kbd>Enter</kbd>: a key; the next run lights a sky of its own). And the gallery's own: constellation lines between neighbouring stars (<kbd>M</kbd>), shooting stars (<kbd>S</kbd>), three themes (<kbd>C</kbd>) and the star count (<kbd>+</kbd>/<kbd>-</kbd>). `STARS` is checked frame for frame against the program built with Borland Pascal 7 and Bas's units, run in an emulated PC, and after <kbd>Enter</kbd> against a run started at that time of day.

### 33. 3D Point-Cloud Particle Morphing (`dotmorph.cpp`)
- **Author:** Classic demoscene effect (oldskewlish / Gardhage)
- **Math Principle:** 4,096 3D particles smoothly morphing across geometrical manifolds via quintic Hermite polynomial interpolation ($s(t) = 10t^3 - 15t^4 + 6t^5$):
  $$\vec{P}(t) = (1 - s(t)) \cdot \vec{P}_{\text{src}} + s(t) \cdot \vec{P}_{\text{dst}}$$
  Continuous 3D transformation via `euler::quaternion<float>` with hoisted $3 \times 3$ matrix rotation:
  $$\begin{pmatrix} x' \\ y' \\ z' \end{pmatrix} = \mathbf{M} \begin{pmatrix} x \\ y \\ z \end{pmatrix}, \quad x_s = x_c + \frac{x' D}{z' + Z_0}$$
- **Modern Twist:** Seamless morphing between 5 geometric manifolds (Sphere, Torus, Cube, Double Helix, Trefoil Knot), depth-cued color indexing, CRT phosphor persistence decay, and interactive manual morph controls.

### 34. Optical Moiré Interference Patterns (`MODEX.PAS`, `HICOL2.PAS` & `moire.c`)
- **Author:** Bas van Gaalen (1994), Daniel Vollmer, Fusion (1996); the moiré is the gallery's own, after Pierre-Jean Turpeau's `moire.c` (oldskewlish)
- **Math Principle:** `MODEX` fills a screen twice the display's height with two zone plates, $c = 128 + (x^2 + y^2) \bmod 128$ below and $c = (x^2 - y^2) \bmod 128$ above, and moves two of the CRTC's registers each retrace: the start address to row $400 + 80 + \mathrm{round}(80\cos\frac{\pi t}{50})$, over the circles, and the line compare, after which the display starts again from memory's first row, to scanline $140 + 4\,\mathrm{round}(30\sin\frac{\pi t}{50})$. `HICOL2` takes each of three colours from a sine of the squared distance to its own centre, adding $2(x - x_k)$ along each row to a sum that starts at $(y - y_k)^2 + x_k^2$:
  $$c_k = S\!\left[\frac{(x + 1 - x_k)^2 + (y - y_k)^2 - (x + 1)}{8} \bmod 256\right], \qquad S[i] = 32 + 31 \sin\frac{i\pi}{128}$$
  The gallery's own is physical optical interference generated by overlapping periodic geometric lattices:
  Concentric circular wave interference:
  $$I(x, y) = \sin(k \cdot d_1(x, y) - \omega_1 t) + \sin(k \cdot d_2(x, y) - \omega_2 t) + \sin(k \cdot d_3(x, y) - \omega_3 t)$$
  Bitwise XOR fringe lattice:
  $$I_{\text{xor}}(x, y) = \left(\lfloor d_1 / s \rfloor \oplus \lfloor d_2 / s \rfloor\right) \bmod 2$$
- **Modern Twist:** The gallery's own, not a port: real-time dual and triple Lissajous moving focal centres, three interference modes (flat XOR rings, continuous wave superposition and a three-centre lattice: <kbd>M</kbd>), the first centre moved with the arrows, the density with <kbd>+</kbd>/<kbd>-</kbd>, and four palettes (<kbd>C</kbd>; <kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles three moirés, a source each: Bas's `MODEX`, his first mode X routines, the VGA unchained with each pixel its own and a row a scanline, the circles sliding over 160 rows while the hyperbolas of the split screen below them rise and fall over 240 scanlines; the VGA takes a new start address as a retrace begins, and the program set it as one ended, so the split moves a pass ahead of the circles, as here (it set the sync polarities of 350 lines, so a monitor stretched its 400 past the screen's edges; here all 400 show; <kbd>Enter</kbd>: a key, which it read after each turn of 100 passes, ending it there, and it starts again); Daniel Vollmer's `HICOL2`, three sets of rings worked out on 133 rows of 80 cells, each row's red on one scanline, its green on the next and its blue on the third, in mode 13h unchained with each row of memory on one scanline, so the eye mixes them into colour as the three centres wander (the program wrote them to a buffer and copied it; its retrace wait was never called, so it ran as fast as it could, here a pass a retrace); and the gallery's own. `MODEX` is checked frame for frame against the program built with Borland Pascal 7, run in an emulated PC with the VGA's four planes, over 287 passes; `HICOL2` against the program built with Borland Pascal 7 and its author's assembler, run in an emulated PC, over 1090 passes and again over passes 6493 to 6692, across the pass where ten times its counter wraps at 16 bits.

### 35. Harmonic Spring Line Dance (`linedance3.cpp`)
- **Author:** Classic demoscene effect; the Qix is the gallery's own
- **Math Principle:** A 180-node spring chain whose head runs a Lissajous orbit turned about the middle, each node then pulled toward the one before it, with 4-way kaleidoscopic mirror symmetry:
  $$P_i \leftarrow \frac{P_i + P_{i-1}}{2 + k/N}, \quad k = 0.8 \sin\frac{2t}{15} + d$$
  Mirrored 4-way across horizontal and vertical axes: $(x, y)$, $(W - x, y)$, $(x, H - y)$, $(W - x, H - y)$.
- **Modern Twist:** Bresenham line connectivity between consecutive nodes, CRT phosphor decay persistence, phase velocity modulation, and interactive spring damping $d$.
- **Programs:** <kbd>Space</kbd> cycles two line dances, a source each: the spring chain (<kbd>M</kbd>: symmetry mode, <kbd>+</kbd>/<kbd>-</kbd>: damping, <kbd>A</kbd>: motion blur, <kbd>C</kbd>: theme, <kbd>R</kbd>: reset); and the gallery's own Qix, a line whose ends move 70 steps a second and bounce off the screen's edges, each bounce drawing that axis's speed again between 1.5 and 4.5 pixels a step, so the figure never repeats, trailing its last $n$ lines, the $k$-th oldest at $k/n$ of the colour of the step it was made at, the colours running through 16 every 96 steps (<kbd>+</kbd>/<kbd>-</kbd>: $n$ from 8 to 96, <kbd>C</kbd>: theme, <kbd>R</kbd>: restart).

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

### 40. Stretch & Wobble Scroller (`STRSCR.PAS`, `EFFECT4.PAS`, `EFFECT2.PAS`, `STRETCH.PAS`, `SCR_UP.PAS` & GFXFX2's `STRETCH.PAS`)
- **Author:** Bas van Gaalen (1994–1995); the harmonic `STRSCR` is the gallery's own
- **Math Principle:** Non-linear scanline expansion using trigonometric differential table `diffsin[64]` and horizontal sine wobble wave displacement `stab[256]`:
  $$\text{offset} = \text{diffsin}[(y + \text{idx}_1 + \text{idx}_2) \ \& \ 63], \quad \text{pos} = \left(\text{add} + \text{repy} + \text{stab}[(\text{idx}_2 + \text{add} + x) \ \& \ 255]\right) \cdot 320$$
  Rubber-band accordion scanline pulling down the screen from `EFFECT4.PAS`.
- **Modern Twist:** `STRSCR` from its tables: vertical continuous text feed using 8x8 BIOS font glyph rasterization, horizontal pixel doubling ($160 \to 320$ Mode 13h width), a copper bar background (<kbd>B</kbd>), and interactive wobble amplitude (<kbd>W</kbd>), stretch (<kbd>Up</kbd>/<kbd>Down</kbd>) and speed (<kbd>Left</kbd>/<kbd>Right</kbd>) controls.
- **Programs:** <kbd>Space</kbd> cycles seven stretchers, each made fresh, a source for each program: `STRSCR`; Bas's `EFFECT4`, the 102×32 logo at the screen's foot pulled down like an accordion, from the screen's last row up to the logo's first one row's 104 pixels copied over all the rows below it, a retrace after each 50 ms delay; the gallery's own `STRSCR`, with a second sine, moving in time, added to its wobble (in `STRSCR`'s source, with its keys); `EFFECT2`, the logo melting down the screen in 22 strips five pixels wide, one at random lifted a pass, a pass a retrace where the program drew as fast as it ran, its copy of row 199 into the memory past the screen left out; `STRETCH`, the 157×41 logo of `EXPLORER.INC`, its pixels doubled across, stretched scanline by scanline by a differential sine, each column bobbing by it, each row of memory on four scanlines (<kbd>Enter</kbd>: a key); and `SCR_UP`, a credits scroll of 45 lines in the BIOS's 8x8 font rising a pixel a retrace up a Mode Q screen, the VGA chained at 256×256, in the BIOS palette's hues, a line centred one character right of the middle as the program centres it (<kbd>Enter</kbd>: a key); and GFXFX2's `STRETCH` of 1995, its "full screen hardware stretch": the picture of `GFXFX2.PCX` unrolled down the screen by the CRTC's offset, the memory a row starts on from the row before, 40 for the first $i + 1$ scanlines after the vertical retrace and 0 after, so the last row reached repeats to the bottom, $i$ rising a scanline a retrace to 399, then falling back, a second between the phases (<kbd>Enter</kbd>: a key; after the last it starts again). Bas's ports run at 70 retraces a second, and those that ended start again. `STRETCH`, `SCR_UP` and GFXFX2's `STRETCH` are checked frame for frame against the programs built with Borland Pascal 7 and Bas's units, run in an emulated PC, GFXFX2's `STRETCH` under the offset its run set on each scanline; `EFFECT2`'s passes and `EFFECT4`'s steps are checked picture by picture, in their order, against the programs run in the emulated PC.

### 41. 3D Glenz Vector Polyhedron (`glenzcube.cpp` & `glenzshadedcube.cpp` / Red Sector)
- **Author:** Classic Amiga Megademo (Red Sector) & Johan Gardhage (retro-demoeffects); the glenz polyhedra are the gallery's own, after both
- **Math Principle:** Additive translucent polygon rasterization:
  $$\vec{P}' = \mathbf{M} \cdot \vec{P}, \quad \text{fb}[y, x] = \min(255, \text{fb}[y, x] + \text{facet\_color})$$
  Both front and back faces are sorted and drawn; overlapping facets create luminous internal seams and gem-like refraction.
- **Modern Twist:** The gallery's own glenz vectors, not a port: 3D quaternion rotation via `euler::quaternion<float>`, 3 switchable polyhedra (Glenz Cube, Diamond Octahedron, and a star, the stellated cube: <kbd>P</kbd>), bright wireframe edge seams, and 4 crystal color themes (<kbd>C</kbd>), turned with the arrow keys and zoomed with <kbd>W</kbd>/<kbd>S</kbd> (<kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles three glenzes, a source each: the gallery's own; Gardhage's `glenzcube.cpp`, a cube with a pyramid on each face, its 24 triangles in colours 1 and 2 added far to near to a screen cleared each frame, so a pixel comes to the sum of the faces over it, in reds and whites; and `glenzshadedcube.cpp`, a glenz cube lit from the viewer, a face's colour $30 + 64\cos\theta$, $\theta$ between its normal and the light, half the cosine for a face turned away, in 120 purples whose first seven reds, below 0, are the low bytes of their integers, as the x86 build gives — both turning 2 radians a second about $x$, $y$ and $z$, at 60 frames a second on 320×240, and checked frame for frame against the programs built with Gardhage's RETRO library on a fixed clock.

### 42. 3D Texture-Mapped Cube (`3D_TMAP2.PAS`, `3D_TMAP3.PAS`, `plasmacube.cpp` & `scrollercube.cpp`)
- **Author:** Jeroen Bouwens & Bas van Gaalen (1994) and Johan Gardhage (retro-demoeffects); the texture-mapped cube is the gallery's own, after `3D_TMAP2.PAS` and Gardhage's `texturecube.cpp`
- **Math Principle:** Real-time affine $(u, v)$ scanline texture mapping across 12 triangles forming a 3D solid cube:
  $$u(x) = u_L + (x - x_L) \cdot \Delta u, \quad v(x) = v_L + (x - x_L) \cdot \Delta v, \quad c = \text{tex}[u \ \& \ 63, v \ \& \ 63] \cdot (\vec{N} \cdot \vec{L})$$
- **Modern Twist:** The gallery's own cube, not a port: 2D screen cross-product backface culling (`(x1-x0)(y2-y0) - (y1-y0)(x2-x0)`), Lambertian directional lighting (<kbd>L</kbd>), and 3 procedural 64x64 textures (Gold Checkerboard, Cyber Grid, Mandala: <kbd>T</kbd>), turned with the arrow keys and zoomed with <kbd>W</kbd>/<kbd>S</kbd> (<kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles four cubes, a source each: the gallery's own; Gardhage's `plasmacube.cpp`, its faces mapped with a 256×256 plasma redrawn every frame, its phase moving on 200 a second, each texel a product of sums of sines kept as its integer's low byte, as the x86 build gives, and `scrollercube.cpp`, its faces mapped with the words “scroll text” scrolling 100 pixels a second in blocks of a shaded 5×5 square inside a frame whose lines stop short of the texture's last 16 rows, clipped to the library's screen height as the program's are — both the RETRO model's cube of twelve triangles turning 2 radians a second about $x$, $y$ and $z$, at 60 frames a second on 320×240; and Jeroen Bouwens's `3D_TMAP3` on Bas's units, a cube whose faces are the tiles of GFXFX2.PCX's “GFX FX2”, darker as they are farther, the tiles' corners breathing in and out, filled by the gallery's Gouraud fill, RETRO's, in place of `u_vga`'s, a frame a retrace at 70 retraces a second in mode 13h where the program waits for no retrace. `plasmacube.cpp` and `scrollercube.cpp` are checked frame for frame against the programs built with Gardhage's RETRO library on a fixed clock; `3D_TMAP3` is checked against the program's polygon calls.

### 43. 3D Fractal Landscape Flight Simulator (`SCAPE.PAS` / `SCAPE2.PAS`)
- **Author:** Bas van Gaalen (1994)
- **Math Principle:** Recursive diamond-square midpoint displacement 2D fractal heightmap generation with perspective column projection:
  $$y_s = y_h - \frac{(H(u, v) - z_{\text{cam}}) \cdot S_z}{d}, \quad \text{draw\_column}(y_s, \text{old\_y}, \text{col})$$
- **Modern Twist:** Full 6-DOF flight camera (pitch, yaw, altitude, speed), altitude zoning (deep water, sand beach, emerald valleys, rocky ridges, snow glaciers), and atmospheric distance fog.

### 44. 3D Waving Cloth & Dot Flag (`dotflag.cpp` & `EFFECT.PAS`)
- **Author:** Johan Gardhage (retro-demoeffects) & Bas van Gaalen (1994); the waving cloth is the gallery's own, after `dotflag.cpp`
- **Math Principle:** 4,000-node particle lattice simulating cloth aerodynamics with compound traveling waves:
  $$z(u, v, t) = u^{0.75} \cdot \left[A \sin(k_1 u - \omega_1 t) + B \cos(k_2 v - \omega_2 t)\right]$$
- **Modern Twist:** The gallery's own cloth, not a port: specular wind crest highlighting, perspective 3D depth, metallic flagpole finial, and 4 flag designs (<kbd>P</kbd>: Swedish Flag, Jolly Roger, Demoscene Banner, Holographic Pride), with wind speed (<kbd>Up</kbd>/<kbd>Down</kbd>) and wave amplitude (<kbd>+</kbd>/<kbd>-</kbd>) controls (<kbd>R</kbd>: reset).
- **Programs:** <kbd>Space</kbd> cycles three flags, a source each: the gallery's own; Gardhage's `dotflag.cpp`, the Swedish flag as 64×40 dots, 16×10 cells of 4×4 dots 4 pixels apart, each dot moved right and down by a sine of 10 pixels, on a screen cleared each frame, at 60 frames a second on 320×240; and Bas's `EFFECT` (“Bitmap effect, no1”), every other pixel of every other row of the 102×32 logo drawn as a dot on a 640×480 screen, each row moved across and each column down by a sine whose phases move on each pass, the screen never cleared, so the dots smear the logo into ribbons; the program drew through the BGI's SVGA256 driver as fast as it ran, here a pass a retrace of the 60 a second the VGA shows 480 lines at (<kbd>Enter</kbd>: a key; it starts again). `dotflag.cpp` is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock; `EFFECT` is not checked, as it needs a BGI SVGA driver.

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

### 48. Text-Mode Scrollers (`SCR_TXT2.PAS`, `SCR_HUGE.PAS`, `SCR_SMTH.PAS`, `SCR_TXT1.PAS`, `SCROLL.PAS`, `SCROLL2.PAS`, `BIGSCROL.PAS`, `CHARTEST.PAS`, `SMTSCR.PAS` & `SCRBUMP.PAS`)
- **Author:** Bas van Gaalen (1994–1995; `SCR_SMTH.PAS` and `SMTSCR.PAS` with Sven van Heel)
- **Math Principle:** Scrolling in character cells, with the VGA's registers doing what text mode cannot:
  - Redefined-glyph sine (`SCR_TXT1`): characters 128–135 become dashes on glyph rows 0–7, so a font pixel lands on its exact scanline: $s(x) = 250 + 75 \sin\left(\frac{4\pi (x - t)}{255}\right)$, cell row $\lfloor s / 8 \rfloor + y$, character $128 + (s \bmod 8)$
  - Hardware smooth scroll (`SCR_SMTH`): pel panning $p = 3t \bmod 8$ moves the band pixel by pixel, a line-compare split after scanline 256 keeps the caption still, the CRTC shows 79 columns to hide the incoming one, and horizontal blanking run into the next line hides columns 0–1
  - Raster bars (`TXTSCR2`): DAC entry 59 rewritten in each horizontal retrace, $\text{DAC}_{59}(y) = (k \mathbin{\&} 35,\ 0,\ k \mathbin{\&} 10)$, $k = 201 - y$ on scanlines 1–200 and $k = 1$ on the rest
- **Modern Twist:** An emulated VGA text screen (`text_mode_canvas`: video memory, character generator, start address, pel panning, line compare, per-scanline DAC) shows nine scrollers, a source each, that <kbd>Space</kbd> cycles, each at the original's 70 retraces a second (<kbd>R</kbd>: restart) — the TheDraw multicolour font (<kbd>C</kbd>: raster bars), giant ROM-font blocks coarse (`SCR_HUGE`) and smooth (`SCR_SMTH`), the redefined-glyph sine and the C64-style “Oldy” font (<kbd>T</kbd>: `SCROLL2`, “the same as scroll.pas, but smaller”, a cell a font column, in `SCROLL`'s source); then `BIGSCROL`, the 8x16 ROM font in 5×3 grey block cells a pixel, coarse scrolled a cell a retrace in 80×50; `CHARTEST`, “one of the very firsts”, the 8x8 ROM font in white blocks a cell wide and two rows tall a pixel on the top 16 rows of 80×25, a cell a retrace, each retrace showing the rows moved and the next column written, as the program has done both before the beam reaches them; `SMTSCR`, a band of 8 rows of the 8x8 ROM font at the top of 80×25 scrolled smoothly by pel panning above a line-compare split that keeps the caption still, its panning of 9-pixel characters, 1, 4 and 7, here 0, 3 and 6 of 8, and its end horizontal blanking come to 2, blanking columns 0 and 1, as the program's sync write leaves it; and `SCRBUMP`, a sine scroll in 80×50, each font pixel a two-pixel dash in one of eight redefined characters, the sine standing still a retrace each lap, as the program's byte phase makes it. `BIGSCROL`, `SMTSCR` and `SCRBUMP` are checked against the emulated PC's text screen; `CHARTEST` and `SCROLL2` are not checked, as they need Bas's `tpfast` unit, which the collection lacks.

### 49. Shaded Solids (`3DCUBE.PAS` … `3D_TMAP1.PAS`, `hiddenlinecube.cpp` … `phongcube.cpp` & `DEMO1.C`)
- **Author:** Bas van Gaalen (1994–1995), Jeroen Bouwens (`3D_TMAP1.PAS`), Johan Gardhage & Michael Abrash (`DEMO1.C`, the demo of his X-Sharp 21 from his Graphics Programming column in Dr. Dobb's Journal, 1992)
- **Math Principle:** Solids turned in 3D and filled far to near, shaded more finely from program to program:
  - Bas's integer pipeline (`u_3d`): $x' = 160 + \frac{d \cdot x}{d - z}$, faces sorted by their mean depth $\bar z$ and filled far to near (`3DCUBE`, `3DL4A`), in colour $\bar z + k$ (`3DCUBESH`, `3DHEXASH`, `3DHOLESH`, `3D_13H`)
  - Hidden lines (`3D_LINE`, `hiddenlinecube`): a face is drawn where its corners turn one way on the screen, $(x_1 - x_0)(y_0 - y_2) - (y_1 - y_0)(x_0 - x_2) > 0$
  - Flat shading (`flatshadedcube`): one colour a face, $c = 64 \cos(\vec N, \vec L)$, the light from the viewer
  - Gouraud shading (`3D_TMAP1`, `gouraudcube`): a colour at each corner, $c = c_0 + k \cos(\vec N_i, \vec L)$ or its depth, interpolated along the edges and across each row
  - Phong shading (`phongcube`): the normal interpolated instead and lit at each pixel, from a palette of $d \cos\theta + s \cos^{12}\theta$
  - Spotlights (`DEMO1`): X-Sharp's 16.16 fixed point, each product rounded, $\lfloor (ab + 2^{15}) / 2^{16} \rfloor$, each quotient truncated; a ball of 72 faces projected $(x', y') = (160, 120) - \frac{320}{z}(x, -y)$, its faces turned to the viewer filled in white times their light, each channel held to 255:
    $$I = a + \sum_k s_k \max(0,\, \vec N \cdot \vec L_k),$$
    $a$ the ambient light and $s_k$ each spotlight's, its index a pure primary's in 64 levels or one of the 64 mixes 2-2-2, gamma-corrected
- **Modern Twist:** Fourteen programs, a source each, that <kbd>Space</kbd> cycles (<kbd>M</kbd>: the next object of `3D_13H` and `3D_LINE`), each drawing its original's frames pixel for pixel — Bas's at 70 retraces a second on his units' ports, Gardhage's at 60 on his RETRO library's, Abrash's at 60 on mode X's 320x240 and two pages — with one Gouraud fill, RETRO's, for every Gouraud program: `3D_TMAP1` has it in place of `u_vga`'s. In `DEMO1`, X-Sharp's rounded product is ported into `geometry/fixed_math`, and its transforms, fills, textured fill, face drawing, lights and colours from its C and assembler into `geometry/xsharp_object`, `raster/xsharp_polygons` and `screen/xsharp_color`; its cosine table and its ball are worked out as GENCOS and GENBALL did, in doubles, and match COSTABLE.INC and BALVERT0.INC number for number, and its bear and pattern are INITBALL.C's arrays. It starts with the ambient light on and the spotlights off (<kbd>0</kbd>, <kbd>1</kbd>, <kbd>2</kbd>: a spotlight; <kbd>B</kbd>: the ambient light; arrows: move; <kbd>A</kbd>/<kbd>T</kbd>: away and toward; <kbd>S</kbd>: the next axis to spin about). The program listed its keys and waited for one; here it starts as after a key, showing its blank first page for a retrace, as it did. The keys pressed in a pass are read after it is shown. It showed each page at the next retrace, so on a PC fast enough a pass took a retrace, as here. The program ran until Esc; here it runs until the card is left, and a key held down acts once, where the BIOS repeated it. Checked frame for frame against the program built with Open Watcom C from its sources, as Borland C++ 3.0 was not at hand, run in an emulated PC: every frame of nine runs, 13728 in all, one of 7200 left alone and the others pressing each key, the spotlights and the ambient light one at a time, the spin's axis eight times, the moves each way, off each side of the screen, the ball toward and away to its nearest and farthest, and all of them mixed.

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
- **Author:** Pierre-Jean Turpeau; the feedback zoom is the gallery's own
- **Math Principle:** Feedback: each frame every pixel takes the one it turns to under $R(\pi + 0.1 \sin 0.6t \cos 0.9t)$ scaled by $s = 0.98 + 0.02 \sin 0.75t + 0.01 \cos 1.5t$ about the middle, read in place, so what was drawn spirals and streams; 4x4 noise from the next of 64 colour segments feeds the middle, over a cosine palette $c = 255(a + b \cos 2\pi(f t + \varphi))$
- **Modern Twist:** <kbd>P</kbd>, the sample's <kbd>Space</kbd>, swaps its two cosine palettes; the port draws its frames pixel for pixel at 70 frames a second.
- **Programs:** <kbd>Space</kbd> cycles two zooms, a source each: `chaoszm`, checked frame for frame against the sample built with Turpeau's framework on a fixed clock, keys pressed at the same frames; and the gallery's own feedback zoom, each of 70 steps a second every pixel the mean of the four round the point it comes from, $c + k R(a)(x - c)$ with $k < 1$, each row's point moved by a jitter of up to a pixel drawn afresh, less 1, so a word stamped at the palette's top streams outward in glowing trails (<kbd>P</kbd>: palette, <kbd>+</kbd>/<kbd>-</kbd>: zoom, <kbd>R</kbd>: clear).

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

### 57. Mask (`maskdemo.cpp`)
- **Author:** Johan Gardhage
- **Math Principle:** A mask of 976 vertices and 1612 triangles from an OBJ file, turned on three axes, projected and drawn far to near, the faces that turn away culled, in RETRO's pipeline:
  - Shading: each of the texture's 32 colours lit 128 ways, $I = 0.83\,(0.9\,c\cos\theta + 0.7\cos^{150} 2\theta)$, the highlight only for $\theta < \pi/4$, $\theta = \frac{127 - s}{128} \cdot \frac{\pi}{2}$; a median cut of the colour cube picks the 256 colours nearest all 4096, so a shade table gives each texel and shade its colour. Flat shading lights a face by its normal, Gouraud each corner by its own, interpolated
  - Environment maps: each corner looks up a 256×256 map where its normal faces, $(e, w) = c + c_i \cdot (n'_x, n'_y) / |n|$; a small Phong map shades the texture, or a metal or a Phong map is the picture, in its own palette
  - Bump map: a pixel looks up the map at $(e, w)$ moved by the bump map's slopes across and down, held to the map
- **Modern Twist:** The program's keys, read as it reads them, its help text on until <kbd>H</kbd>: <kbd>D</kbd> dots, <kbd>W</kbd> wireframe, <kbd>T</kbd> texture, <kbd>1</kbd>/<kbd>2</kbd>/<kbd>3</kbd> texture shaded flat, Gouraud or by the small Phong map, <kbd>M</kbd>/<kbd>P</kbd>/<kbd>O</kbd> the metal, the Phong or the small Phong map as the picture (<kbd>O</kbd> is not in the help text), <kbd>B</kbd> the bump map, <kbd>R</kbd> rotation, <kbd>I</kbd>/<kbd>K</kbd>, <kbd>J</kbd>/<kbd>L</kbd>, <kbd>Z</kbd>/<kbd>X</kbd> turning while held, <kbd>,</kbd>/<kbd>.</kbd> the distance. The faces have no colour of their own: the library leaves them as its allocation left them, zeroed. Moved far enough (<kbd>,</kbd> held a second), the mask passes the eye's plane, where a corner projects millions of pixels away and the library walks every row and column to it, seconds a frame; the port takes the steps more than 4096 pixels before the screen at once and none past it, so only those frames can differ from the program's. The port draws the program's frames pixel for pixel at 60 frames a second on 320×240, the model and its five maps embedded (see THIRD_PARTY_NOTICES); it is checked frame for frame against the program built with Gardhage's RETRO library on a fixed clock, through every mode and key.

### 58. Dwitter One-Liners (`dwitter`, after dwitter.net)
- **Author:** Pierre-Jean Turpeau, after the dweets' authors
- **Math Principle:** Size-coding: a dweet is a demo of at most 140 characters of JavaScript, its `u(t)` called each frame with the time in seconds, drawing through `fillRect` on a canvas with the shortcuts $C = \cos$, $S = \sin$, $T = \tan$ and $R$ for a colour. Turpeau's sample turns 27 into C on a canvas 1920 wide, or as wide as the dweet sets it, scaled to 320 pixels across, a rectangle under a pixel both ways drawn as a pixel, its variables floats that keep their values from frame to frame
- **Modern Twist:** <kbd>Space</kbd> cycles the 27 dweets in the sample's order, a source each, each starting at $t = 0$ as it is shown, where the sample's clock runs on from dweet to dweet. The sample's conversions to integers and to colours are kept as the x86 build makes them, where C leaves them undefined: a number past an int's range, or none, is $-2^{31}$, its colour the low byte. Each draws the sample's frames pixel for pixel at 70 frames a second, checked frame for frame against the sample built with Turpeau's framework on a fixed clock. The credits are the sample's and dwitter.net's: `u26` is d/11886 by katkip (a remix of d/11885); `u01` is d/15798 by smtsjhr; `u02` is d/9427 by katkip (a remix of d/9426); `u03` is d/1494 by Renaud___; `u04` is credited to smtsjhr; `u06` is credited to katkip; `u10` is d/135 by icecuber; `u18` is d/113 by icecuber; `u22` is d/2556 by cantelope (a remix of d/2554); `u23` is d/193 by lionleaf (a remix of d/192); `u24` is d/7275 by lionleaf (a remix of d/7272); `u25` is d/1978 by recursive (a remix of d/1976); the sample names no author for the others. dwitter.net states no licence for its dweets (see THIRD_PARTY_NOTICES).

### 59. Dragonball (`BALL.PAS`)
- **Author:** Daniel Vollmer, Fusion (1996), after the dragonball in Kefrens' *Desert Dreams*; its fixed-point routines after Tigerturtle (Christian Schmidt)
- **Math Principle:** 1024 spikes from random points, each with an outer end on the unit sphere and an inner end at 2/3, the ones drawn turned by one angle about the three axes and projected in 16.16 fixed point:
  $$\mathbf{p}' = R_z(a)\,R_y(a)\,R_x(a)\,\mathbf{p}, \qquad (x, y) = (159, 99) + \frac{\mathrm{dist}\,(p'_x, p'_y)}{p'_z + 30}$$
  A spike whose outer end is farther than the disc's centre adds 2 to each pixel it crosses, so over the disc it shows lighter, as through glass; a nearer one is drawn over it.
- **Modern Twist:** The program as it ran, in mode 13h on a buffer copied to the screen at each retrace: the disc a circle by the midpoint rule, its rows between edge pixels of a darker colour, and the spikes by Bresenham's rule on 16-bit screen offsets. For 379 passes the ball grows and comes nearer; then <kbd>+</kbd>/<kbd>-</kbd> draw a spike more or fewer, from 64 up to 1024 and down to 1, and <kbd>.</kbd>/<kbd>,</kbd> bring the ball nearer or take it farther, <kbd>.</kbd> growing the disc on every 7th of the two keys together and <kbd>,</kbd> shrinking it when read on a pass whose number is a multiple of 7. Keys pressed while it grows wait in the BIOS's buffer of 15, as they did; keys other than its own are not counted, and a key held counts once, where the BIOS repeated it. Its `Randomize` reads 12:00:00.00. Its fixed point is its 386 assembler's: a product keeps bits 16 to 47, a quotient rounds toward 0, a square root is at most 8 of Newton's steps. Checked frame for frame against the program built with Borland Pascal 7 and the `MATH.OBJ` its archive ships, run in an emulated PC with each of its keys pressed, over 899 passes, and again with all 1024 spikes, + pressed until they showed, over 200 passes more.

### 60. Star Wars Scroller (`STARWAR2.PAS`)
- **Author:** Bjarke Viksoe (1994); font by SLIDE
- **Math Principle:** A text crawl going away from the viewer, each of 101 screen lines a row of a ring of text scaled across. Line $i$, on screen row $90 + i$, spans the pixels from $104 - i$ to $215 + i$ and shows the ring's row and columns
  $$r_i = s + i + \sum_{k \le i} p_k \bmod 190, \qquad x_{\text{src}} = \mathrm{round}\!\left(\frac{319\,(x - 104 + i)}{111 + 2i}\right),$$
  the $p_k$ a table of 0, 1 and 2 that thins the rows out toward the top, its colours from the copy of the font's palette $(\lfloor i/4 \rfloor + 1)/32$ as bright.
- **Modern Twist:** The program as it ran, in mode 13h unchained, a pass a retrace: each pass the scroll position $s$ goes on a row and the next row of the text, 13 characters of 24 pixels from SLIDE's 32x32 cells, goes into the ring 185 rows past it. It drew each line a plane at a time as words, leaving out a plane's odd last pixel; those all show the ring's columns 311 to 319, black as every line of the text ends in a space, so here every pixel is drawn. Its Danish text: "DETTE ER EN STARWARS-SCROLLER!!!", "this is a Star Wars scroller". Checked pass for pass against the program built with Borland Pascal 7 without its timer interrupts, waiting for each retrace itself, run in an emulated PC with the VGA's four planes, over 398 passes. That its timer caught every retrace was measured in DOSBox: 1,400 passes in 20 seconds.

### 61. Rubber Vector (`RUBBER2.PAS`)
- **Author:** Bjarke Viksoe (1994)
- **Math Principle:** A turning cube drawn each pass into a frame of 160x100, one of a ring of 101; the window's row 0, on screen row 50, shows row 0 of this pass's frame and its row $y$ row $y$ of the frame drawn $101 - y$ passes before, so from row 2 down each row shows the cube a pass later than the one above it, and it wobbles like jelly. At pass $n + 1$ the corners turn about $z$, $x$ and $y$ by $2n$, $-2n$ and $n$ of 1024 a turn and project as
  $$(x, y) = \left(80 + \frac{256\,x'}{z' + 800},\; 50 + \frac{256\,y'}{z' + 800}\right),$$
  and a face facing the viewer fills its rows with colours rising from $1 + \lfloor A/70 \rfloor$ one a pixel, $A = (p_1 - p_2) \times (p_3 - p_2)$ of its first three corners, in a palette of green ramps.
- **Modern Twist:** The program as it ran, a pass a retrace, its fixed point included: products of a coordinate and a sine of 32767 floored to their bits from 15 up, the edges stepped in 16.16 by $\lfloor 65536/h \rfloor (\Delta x + 1)$ (<kbd>Enter</kbd>: a key, read after a pass once let go, which ends it after the next pass, and it starts again). It copied the rows into the page on show, so on a slow PC the beam could overtake the copy and show rows of the pass before last; here each pass shows whole. It needed Borland Pascal 7's protected mode for its 1.6 MB of frames; its reference run kept them in emulated EMS, one frame mapped at a time, and waited for each retrace itself, as the emulator runs no timer. Checked pass for pass against that program, built with Borland Pascal 7, run in an emulated PC with the VGA's four planes, over 327 passes, and 199 more across pass 1025, where the turn starts over. That its timer caught every retrace was measured in DOSBox: 1,400 passes in 20 seconds.

### 62. Snow (the gallery's own)
- **Author:** The gallery's own, written from Secret's description of his snow (`snow.txt`, which has no code)
- **Math Principle:** A cellular automaton on the screen's pixels: each of 70 steps a second, $n$ flakes are planted at random places of the top row where it is free; then the rows are walked from the second from the bottom up, each the other way from the one below it, and each flake moves a row down, to the left or the right below it, chosen at random, else to the other side, else straight down, else it stays. A pixel is free when it holds neither a flake nor the scene, so the snow lies on the scene's shapes and on the ground in slopes of 45°.
- **Modern Twist:** Three scenes drawn once, a word over hills, ledges over a funnel and a village, under a sky graded down the screen (<kbd>Space</kbd>: scene, <kbd>+</kbd>/<kbd>-</kbd>: $n$ from 1 to 40, <kbd>R</kbd>: melt).

### 63. Line Art (the gallery's own)
- **Author:** The gallery's own, after an idea in Micky Handoko's Mathematical Art (Cyest Team, 1997) and Jou-Nan Chen's SVGA/VESA Graph Demo (1994), written anew from a description of what they show
- **Math Principle:** Figures of one-pixel lines, each drawn once in an entry of the band 1 to 255 by its place in the sweep, $c(i) = 1 + 255 i / N$; then the band turns an entry or so a retrace, so the colour streams along the lines. Six figures: two mirrored fans of 72 rays, a chord rosette $r = 60(1 + 0.45 \cos 5\varphi)(1 + 0.1 \sin 15\varphi)$ each point joined to itself turned 0.15 of a turn, a ribbon between two Lissajous-like loops, 48 swirling roses $r = 96 s (\sin 4\varphi + 0.1 \sin 20\varphi)/1.1$, a ring of 17×5 tiles and eight string-art webs whose strings make parabolic envelopes.
- **Modern Twist:** Each figure grows over 1.5 seconds; four smooth themes whose ends meet, so the turning has no seam (<kbd>Space</kbd>: figure, <kbd>C</kbd>: theme, <kbd>+</kbd>/<kbd>-</kbd>: speed of the turn, <kbd>R</kbd>: draw it again).

### 64. Fractal Plasma (the gallery's own)
- **Author:** The gallery's own, after an idea in Jason Trowbridge's CPlasma (1995), written anew from a description of what it shows
- **Math Principle:** A polar plasma grown ring by ring. Four spokes along the axes come first, each a midpoint displacement from the centre's value to its rim point's, a midpoint the mean of its ends $\pm s d/2 - f d$ for its distance $d$. Then each step adds a ring half a pixel out, up to $R = 92$; each quarter of it runs between the spokes' values at $r$ and is halved while its gap $\delta$ is above $0.5/R$, and an empty pixel takes
  $$v = w\,(\bar v \pm s h/2 - f h) + (1 - w)(v_{\text{in}} \pm s k/2), \quad h = 2r \sin\frac{\delta}{4}, \quad w \in [0.5, 0.75],$$
  $\bar v$ the mean of the two brackets, $v_{\text{in}}$ the first filled pixel inward, $k$ pixels in.
- **Modern Twist:** A white-hot core or a random one (<kbd>C</kbd>), then palette shows of 7 ms ticks on their own: the fire ramp slides in from the core, holds and is swept black, turns outward and inward, and a hue wheel turns both ways (<kbd>P</kbd>: the next show, <kbd>Space</kbd>: a new plasma, <kbd>R</kbd>: grow it again; a plasma grown again keeps its show). A strip at the left edge shows the palette.

## 4. Controls & Interactive HUD

The gallery opens on its cards, one for each effect, each with its number, name and a line or
two on what it shows:

| Key | Action |
| :--- | :--- |
| <kbd>Tab</kbd> / <kbd>Left</kbd> / <kbd>Right</kbd> / <kbd>Up</kbd> / <kbd>Down</kbd> | Move between the cards |
| <kbd>Home</kbd> / <kbd>End</kbd> | The first or the last card |
| <kbd>Enter</kbd> or a click | Open the card's effect |
| Mouse wheel | Scroll the cards |

While an effect is shown:

| Key | Action |
| :--- | :--- |
| <kbd>Tab</kbd> / <kbd>PageDown</kbd> | Next effect (1 to 64) |
| <kbd>Backspace</kbd> / <kbd>PageUp</kbd> | Previous effect |
| <kbd>F1</kbd> | Toggle the HUD (the effect's own keys, the gallery's keys, FPS) |
| <kbd>Escape</kbd> | Back to the cards |

While the mouse pointer is near the top of the screen, a status bar there names the source file
of the program shown, such as `effects/shaded_solids/spotlit_ball.cc`.

Each effect has its own keys, which its HUD lists. Most use the arrows (pitch, speed, warp, pan,
frequency or rotation), <kbd>W</kbd> / <kbd>S</kbd> (speed or zoom), <kbd>Space</kbd> (the next
variant, geometry or palette), <kbd>C</kbd> (the colour theme) and <kbd>R</kbd> (reset).

---

## 5. How a Port Is Written

### Where the code lives

```text
demos/demoscene/
  main.cc     the gallery's program
  gallery/    the effect base, the cards' registry, the launcher and the gallery scene, and the
              own effects' base and helpers (canvas_effect, keys, themes, pixels, spin, view3d,
              surfaces, orbit, tunnel_texture)
  screen/     the screen, the display presets, screen_effect, the retrace clock and each family's
              time, palettes and fades (RETRO's and Turpeau's colours among them), copper lists
  raster/     lines, polygon fills, circles, sprites and blits, blurs and decays, scrolls
  geometry/   sine tables, Bas's u_3d turns and projections, RETRO's models, depth sorts, meshes
  text/       the VGA text screen, the ROM fonts and the glyph writers
  runtime/    the programs' own arithmetic and clocks: Turbo Pascal's Real, random and clock, the
              Bas programs' layer, glibc's rand, the x86 conversions and Turpeau's timeline
  pictures/   one picture type, decoded through onyx_image, and the programs' own pictures, maps
              and fonts
  assets/     the embedded files only: the HUD's font, the pictures, the models and the data a
              program included
  effects/    the cards: a directory for a card that shows several programs, a source a program
  tests/      the suite, mirroring the layout: lib/ for the libraries, effects/ a file a card
```

Each routine has one home, named after what it does, and every port calls it there. Where two
programs did a thing differently, both rules are kept and named after the difference, and the
doc comment names the program each one reproduces.

### A port

A port is the program's own frames, pixel for pixel. It is a `screen_effect` on its program's
display:

- **The display** (`screen/display.hh`) is the screen the program set up: `mode_13h`,
  `unchained_80x400`, `mode_q`, `vga_640x480` (Bas's and the BGI's VGA modes, 70 or 60 retraces
  a second), `retro_320x240` (Johan Gardhage's RETRO library) or `oldskewlish_x86` and
  `oldskewlish_x` (Pierre-Jean Turpeau's frameworks). It gives the screen's size, its scanlines,
  the palette it starts with and how its DAC values show. A text-mode program is a
  `text_screen_effect` on its text mode.
- **`frame()`** is the program's work for one vertical retrace, on `screen()`: palette indices
  and a DAC. The base calls it as many times as the frame's time brings retraces, clearing the
  screen first when the program's framework did (`frame_start::clear`). **`keys(in)`** is called
  once a frame, before the retraces, with the keys the program read.
- **`time()`** counts the retraces; each family's clock is made from it (`screen/frame_time.hh`),
  so a program that read a timer reads the time its frames would have read.
- **Bas's programs that ran from start to end** are a `bas_program` (`runtime/`): the program's
  body runs as written, waiting where it waited for the retrace, and calls the routines of his
  units under neutrino's names: `set_mode_13h`, `wait_retrace`, `set_palette`, `cycle_palette`,
  `draw_image`, `draw_sprite`, `random` and the others, with Turbo Pascal's `Real` and random
  sequence.

The shared routines do what the programs did, in their order, so the frames stay the same.
euler does the math where it is the same arithmetic in the same order; a program's integer
tables, its 16-bit wraps, Turbo Pascal's `Real`, x87's `long double` and the programs' random
sequences stay as the programs computed them.

### A card

A card is a `registration` in its source: its number, name, summary, original files, authors,
formula, description, controls and the function that makes its effect. The card shows the number,
name and summary, the HUD the controls; the rest is the effect's record. A card that shows several
programs makes a `variants_effect` over their effects, in the order Space shows them. The status
bar's source file is the one whose class makes the effect, which each base between passes on
(`effect_base`):

```cpp
const registration card{{
    .number = 5,
    .name = "Sine Plasma",
    // ...
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <variants_effect>(std::vector <variants_effect::make_variant>{
            make_full_screen_plasma, make_window_plasma, /* ... */ make_multi_wave_plasma});
    }}};
```

The sources are listed in `demos/demoscene/CMakeLists.txt`, the tests in
`demos/demoscene/tests/CMakeLists.txt`.

### The tests

Every port's frames are checked against its program's. Bas's programs were built with Borland
Pascal 7 and his units and run in an emulated PC; Gardhage's and Turpeau's were built from their
sources on a fixed clock of 60 and 70 frames a second. Each wrote the frames the tests check, and
`tests/effects/test_<card>.cc` holds their hashes:

```cpp
check_frames(run, *effect, 70, {320, 200}, {}, {{1, 0x3d6afa59}, {250, 0xc17c2dc5}, {492, 0xbeb15629}});
```

runs the effect a frame a step at 70 frames a second, presses the keys the reference run
pressed, and compares FNV-1a over the red, green and blue of each listed frame.

### The gallery's own effects

The effects that are no port draw on a `canvas_effect` (`gallery/`): a canvas of palette indices
that the base presents, `time()` from the frames' seconds, and `step(delta, in)` and `draw()` in
place of update and render. They share the gallery's helpers: `keys.hh` (held keys, `cycle`),
`themes` (palettes from gradients and curves), `pixels` (shading, rows, stamps, triangle spans),
`spin` (an orientation the arrows steer), `view3d` (perspective, the painter's order, normals and
culling), `surfaces` (shaded spheres, Blinn-Phong, floors, height maps) and `orbit`. Their frames
are the gallery's own and are not pinned by hashes; their helpers have tests in `tests/lib/`.

---

## 6. Building & Running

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
- **Ideas for the gallery's own effects:** Secret (Snow), Micky Handoko and Jou-Nan Chen (Line Art) and Jason Trowbridge (Fractal Plasma); those effects are written anew and use none of their code.
