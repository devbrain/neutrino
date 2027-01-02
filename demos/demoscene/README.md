# Neutrino Demoscene Gallery

The gallery shows 65 demoscene effects of the 1990s on the Neutrino engine, a card each: most of its programs are ports that draw their originals' frames, the others the gallery's own, most written after the idea of a program.

---

## 1. History: PC Demos of the 1990s

In the early 1990s the demoscene, which had grown up on the Commodore 64 and the Amiga, moved to the IBM PC compatibles running MS-DOS, and its groups wrote real-time graphics for the PC's VGA.

The Dutch coder **Bas van Gaalen** (Fidonet node `2:285/213.8`, *Brain Made Productions*) published his routines as source: short programs in Borland Turbo Pascal with 16-bit x86 inline assembler, an effect each. In 1994–1995 he released **GFXFX2**, a public-domain archive of over 100 of them, which showed how the effects of demos such as Future Crew's *Second Reality* (1993) and Nova's *Catch That Cow* were done, and programmers learned the techniques from it.

The gallery also ports programs by Jeroen Bouwens, Sven van Heel, David Dahl, Daniel Vollmer, Bjarke Viksoe, Maple Leaf, Stefan Ohrhallinger, Frank Jan Sorensen and Michael Abrash, and the later C and C++ samples of Johan Gardhage (*retro-demoeffects*) and Pierre-Jean Turpeau (*oldskewlish*).

### The VGA under MS-DOS

A PC of 1994 had no 3D hardware and often no floating-point unit (the 386 and the 486SX had none), so the CPU computed every pixel and wrote it to video memory:

- **VGA Mode 13h ($320 \times 200$ pixels, 8-bit indexed):** one byte a pixel, in linear memory at `$A000:0000` (64,000 bytes).
- **256-Color DAC Palette:** the video card's DAC (Digital-to-Analog Converter) mapped each pixel value ($0..255$) to a 6-bit RGB triple ($0..63$). Colour cycling and fades rewrote the palette through ports `0x3C8` / `0x3C9` instead of redrawing pixels.
- **70 Hz Refresh & Vertical Retrace:** programs polled port `0x3DA` (bit 3) to wait for the beam to travel from the bottom of the screen back to the top (`vretrace`), and drew then, so the picture did not tear.
- **Fixed Point & Tables:** sines and cosines were worked out once into integer tables of a few hundred entries (`sintab`, `stab`), and products kept in fixed point, as floating-point arithmetic was slow or absent.

---

## 2. How to Read the Sources

Each program is one source file. A card that shows several programs has a directory, `effects/<card>/`, with a source for each program and the file that registers the card; a card of one program is one file, such as `effects/voxel_effect.cc`.

A program's class doc opens with the technique in one sentence, then says how it works: the algorithm, its formulas in the code's own terms, and what is worked out per frame, per row and per pixel. It ends with **Port notes** for a port, the quirks kept so that the frames are the program's, and its keys if it has any; or with **After** for the gallery's own effects, the program whose idea it follows, if any, and its keys.

While the mouse pointer is near the top of the screen, a status bar names the source file of the program shown.

What the programs share lives in libraries, each routine in one place:

- `gallery/` — the effect bases (`effect_base`, `canvas_effect`, `variants_effect`), the cards' registry, the launcher and the gallery scene, and the own effects' helpers: keys, themes, pixels, spin, view3d, surfaces, orbit and the tunnel textures; `gallery/backdrops/` holds the pictures three effects work on (skylines, mosaic scenes, warp pictures).
- `screen/` — the screen of palette indices a port draws on, the displays the programs ran on, `screen_effect`, the retrace clock and each family's time, palettes and fades, and the copper and offset lists that change the DAC or the CRTC a scanline at a time.
- `raster/` — lines, circles, polygon fills, pictures and blits, passes over the pixels (tables, blurs, the fires' means), scrolls, and the drawing of RETRO, oldskewlish, Vollmer's GRAPH.ASM and X-Sharp.
- `geometry/` — sine tables, fixed point, Bas's `u_3d` turns and projections, RETRO's models, Vollmer's and X-Sharp's objects, depth sorts and the shared meshes.
- `text/` — the VGA text screen, the ROM fonts and the scroll texts.
- `runtime/` — the programs' own arithmetic and clocks: Turbo Pascal's `Real`, random numbers and time of day, the layer Bas's programs run on, glibc's `rand`, the x86 conversions and Turpeau's timeline.
- `pictures/` — the picture type and the programs' own pictures, maps and fonts.

---

## 3. Catalog of Effects

### 1. Wormhole (`WORMHOLE.PAS`, `WORMHOL1.PAS` & `wormhole.cpp`)
- **Author:** Bas van Gaalen (1994), homage to Future Crew's *Second Reality* (1993), & Johan Gardhage (retro-demoeffects); the Lissajous wormhole is the gallery's own, after `WORMHOLE.PAS`
- **Math Principle:** Rings of dots from radius 10 to 220, each centred on a Lissajous curve at a point that depends on its radius:
  $$c(r) = \left(160 + a \cos(\varphi_x + k),\ 100 + 45 \sin(\varphi_y + 1.25k)\right), \quad k = 0.02\,(220 - r)$$
- **Technique:** A tunnel drawn as rings, small and dark far in, wide and bright near the viewer; the further in a ring is, the further along a moving curve its centre lies, so the tunnel bends and the bends travel. `wormhole.cpp` instead gives each pixel, once, the cell of a small tile it shows, and scrolls the tile.
- **Programs:** <kbd>Space</kbd> cycles three wormholes, a source each: the gallery's own, after `WORMHOLE`, rings of 90 dots centred on a Lissajous curve; Bas's `WORMHOL1`, rings of 51 dots centred along `u_3d`'s sine and cosine tables; and Gardhage's `wormhole.cpp`, a 15×15 tile scrolled through a map of rings made once.

### 2. Voxel Space (`VOXEL.PAS`)
- **Author:** The gallery's own, after `VOXEL.PAS` by Jeroen Bouwens & Bas van Gaalen (1994)
- **Math Principle:** A height map drawn from near to far: at distance $d$ a height $h$ shows at row
  $$y = 75 + \frac{80\,(z_{\text{cam}} - h)}{d},$$
  and each screen column keeps the topmost row drawn so far, so only terrain that rises above it is drawn.
- **Technique:** The map is 256×256 heights, four sine terms summed, wrapping at its edges, each height also its colour's palette index. A frame walks depths from 6 to 139, reads the line across the 90° view at each at 320 points, one a column, and fills each column from its topmost row up to the new one, so nearer terrain hides what lies behind it. Voxel Space is the name NovaLogic gave the method in *Comanche* (1992).

### 3. 3D Quaternion Polyhedra (`ROTATE1.PAS` & `ROT3.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `ROTATE1.PAS` and `ROT3.PAS` (1994)
- **Math Principle:** Each vertex turned by a unit quaternion, $v' = q v q^{-1}$, and projected in perspective:
  $$x' = x_c + \frac{x \cdot D}{z + 3.5}, \quad y' = y_c + \frac{y \cdot D}{z + 3.5}$$
- **Technique:** An angular velocity turns $q$ each frame, so the solid can spin about any axis. The solids, an octahedron, an icosahedron and a cube, are drawn as antialiased edges shaded from dim at the back to bright at the front by their ends' mean depth.

### 4. Translucent Shaded Bobs (`SHADEBOB.PAS` & `dottorus2.cpp`)
- **Author:** Johan Gardhage (retro-demoeffects); the shade bobs are the gallery's own, after Bas van Gaalen's `SHADEBOB.PAS` (1994)
- **Math Principle:** A bob is a stamp of weights added into a screen that is never cleared, the sums wrapping at 64:
  $$P(x, y) \leftarrow (P(x, y) + K(u, v)) \pmod{64}$$
  so a pixel that bobs pass often climbs the colour ramp, drops back to black and climbs again.
- **Technique:** Bobs are added into the screen instead of drawn over it, so where their paths cross the sums show it: the shade bobs' wraps make bands, and the torus's bobs, held at 163 on a screen blurred and dimmed each frame instead of cleared, leave a fading glow.
- **Programs:** <kbd>Space</kbd> cycles two bobs, a source each: the gallery's own, after `SHADEBOB`, two 17×17 bobs on Lissajous paths; and Gardhage's `dottorus2.cpp`, the 100 vertices of a turning torus as 5×5 bobs.

### 5. Sine Plasma (`PLASMA1.PAS`, `PLASMA.PAS`, `PLASMA2.PAS`, `PLASMA3.PAS`, `PLASMAT.PAS`, GFXFX2's `PLASMA2.PAS`, `plasma2.cpp`, `plasma` & `ADVISORY.ASM`)
- **Author:** Bas van Gaalen (1994–1995), Johan Gardhage (retro-demoeffects), Pierre-Jean Turpeau (oldskewlish) & Daniel Vollmer, FuSi0N, after KRASh's concept (1996); the four-wave plasma is the gallery's own
- **Math Principle:** Bas's table plasma looks a sine table up by a sine table: a row is a sine table shifted by $S_1[y + i]$, a column is a cosine table shifted by $S_1[j]$, and the cell is their sum:
  $$c(x, y) = \left(S_1\left[x + S_1[y + i]\right] + S_2\left[y + S_1[j]\right]\right) \bmod 255, \quad S_1[n] = \operatorname{round}\left(128 \sin\tfrac{2\pi n}{255}\right) + 128$$
  with $i$ falling by 1 a retrace and $j$ rising by 2 (`PLASMA1`) or 1. A table entry is a byte, so the peaks that round to 256 wrap to 0, as in the programs. Each byte written lights four pixels, the VGA unchained with all four planes on, and the CRTC's maximum scan line makes a row of cells 7, 5 or 2 scanlines tall.
- **Technique:** A plasma is a sum of sine waves worked out per cell or per pixel, its phases moved each frame, shown through a palette. Bas's programs read a sine table at an index shifted by a sine of the row, `ADVISORY` sums five table lookups, and `plasma2.cpp` sums its sines once and then only adds a count to every index, so the colours flow through a still pattern.
- **Programs:** <kbd>Space</kbd> cycles nine plasmas, a source each: Bas's `PLASMA1`, 80×57 cells over the whole screen; `PLASMA`, a 70×31 window; `PLASMA2`, its assembler, a 70×150 window; `PLASMA3`, cells checkered in two shades in mode 13h, and on <kbd>P</kbd> GFXFX2's `PLASMA2`, the same plasma under a palette of three sines; `PLASMAT`, in Mode Q, the VGA chained at 256×256; Gardhage's `plasma2.cpp`, four sines summed once and moved by adding a count to every index; Turpeau's `plasma`, four sines drawn four ways (<kbd>V</kbd>) under palettes that fade from one to the next; Vollmer's `ADVISORY`, a plasma in 80×50 text mode made of upper half blocks, and on <kbd>End</kbd> its hidden starfield; and the gallery's own, four sine waves summed per pixel under a turning palette.

### 6. 3D Warp Starfield (`STARS.PAS`, `ROT2.PAS`, `3D_STARS.PAS`, `stars.cpp`, `stars3.cpp` & `starfld`)
- **Author:** Bas van Gaalen (1994–1995), Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish); the warp starfield is the gallery's own, after `STARS.PAS`
- **Math Principle:** Stars at points $(x, y, z)$ in front of the viewer, moved nearer each frame and projected as
  $$(x_s, y_s) = c + \frac{f\,(x, y)}{z},$$
  $f$ the focal length; a star that reaches the viewer starts again at the far end.
- **Technique:** Dividing by the depth spreads the stars out from the centre as they near and speeds them up on the screen, and the nearer are drawn brighter: as dots, as streaks from where they were a frame before, or as lines over a screen dimmed instead of cleared. `stars.cpp` fakes the depth instead with three layers moving sideways at three speeds.
- **Programs:** <kbd>Space</kbd> cycles six starfields, a source each: the gallery's own, after `STARS`, 250 stars drawn as streaks; Bas's `ROT2`, 101 stars streaming through a box that turns about all three axes; `3D_STARS`, 300 stars behind the GFXFX2 logo, drawn and put out only on its dark colours; Gardhage's `stars.cpp`, 999 stars in three parallax layers; `stars3.cpp`, a cloud of 999 stars tumbling about three axes; and Turpeau's `starfld`, 500 stars drawn as lines from where they were a frame before, over a screen dimmed, blurred or cleared (<kbd>T</kbd>).

### 7. Spherical Refraction Lens (`LENS.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `LENS.PAS` (1994)
- **Math Principle:** A table made once holds, for each pixel of a disc of radius $R = 32$, an offset toward the centre of length
  $$0.45\,(R - z), \quad z = \sqrt{R^2 - x^2 - y^2},$$
  $z$ the height of a hemisphere over the pixel: none at the centre, most at the rim.
- **Technique:** Each frame the backdrop is copied, and each pixel inside the disc takes the backdrop's pixel that much nearer the centre, so the picture under the lens spreads outward from its middle. The lens swings on two waves, or follows the arrows.

### 8. Fire (`3D_FCUBE.PAS`, `firecube.cpp`, `firelogo.cpp`, `fire.cpp`, `fire` & `BURN.PAS`)
- **Author:** Bas van Gaalen (1994), Johan Gardhage (retro-demoeffects), Pierre-Jean Turpeau (oldskewlish) & Frank Jan Sorensen, with Joachim Fenkes and Stefan Goehler (`BURN`); the convection fire is the gallery's own
- **Math Principle:** Two cubes set on fire, each burning through a filter that carries colours up a screen never cleared. Bas's `3D_FCUBE` fills its faces: his `u_3d` unit turns the corners in integer steps of $\tfrac{1}{256}$ turn, projects them through an eye 200 units away, sorts the faces by the mean depth $\bar z$ of their corners and fills them far to near in colour $200 + 2\bar z$, then fades
  $$c(x, y) \leftarrow \frac{c(x, y) + c(x - 2, y + 1) + c(x + 1, y + 1) + c(x, y + 2)}{4} - 1$$
  over columns 65 to 269 of rows 0 to 174, the palette running from yellow and orange through purple and blue to black. Gardhage's `firecube` draws a wireframe: his RETRO library turns the model 2 radians a second about each axis in float, draws each edge with every pixel in colour $80 + \text{RANDOM}(100)$, then blurs each pixel, in place, to the mean of the 2 beside it and the 3 under it on each of the next 2 rows, less 3 where the mean is above 3.
- **Technique:** A fire is a screen of heat that is never cleared: each frame every pixel takes its heat from the pixels around and below it, a mean of a few or, in `BURN`, one moved up at random, less a little. So heat seeded at the bottom, or drawn by a shape, rises and cools through the palette to black.
- **Programs:** <kbd>Space</kbd> cycles seven fires, a source each: Bas's `3D_FCUBE`, a cube's faces filled into the fire; Gardhage's `firecube.cpp`, a wireframe cube drawn in random flame colours; `firelogo.cpp`, the word NEUTRINO seeding the flames; `fire.cpp`, heat flared at random along the bottom; Turpeau's `fire`, a four-pixel mean moved up a row again so it burns taller, in two algorithms (<kbd>A</kbd>); Sorensen's `BURN`, each pixel moved up a row and drifting a column at random, over roots that flare and die down; and the gallery's own, a mean of four pixels below with wind, cooling and three emitters.

### 9. Rainbow Copper Bars (`COPPER5.PAS`, `COPPER.PAS`, `COPPER2.PAS`, `COPPER3.PAS`, `COPPER4.PAS` & GFXFX2's `COPPER3.PAS` and `COPPER4.PAS`)
- **Author:** Bas van Gaalen (1994–1995); the metallic bars are the gallery's own
- **Math Principle:** A copper in text mode: DAC entry 0, the background and the border, rewritten on each of 350 scanlines. Bar $n$ is a ramp of one channel ($n \bmod 3$: red, green, blue), 64 lines up and 64 down, from a line on one sine, the bars 25 steps apart on it:
  $$\text{line}\left(s[t + 25n] + i\right)_n = i, \quad \text{line}\left(s[t + 25n] + 64 + i\right)_n = 63 - i, \quad s[t] = 112 + \operatorname{round}\left(105 \sin\tfrac{2\pi t}{255}\right)$$
  Where bars cross, their channels add up to the colours between: red and green to yellow, red and blue to magenta.
- **Technique:** A copper bar needs no pixels: the program rewrites a palette entry in the horizontal retrace after each scanline, so the colour changes down the screen as the beam draws it, and the bars are ramps in that list of colours, moved along a sine each frame. `COPPER4` and the gallery's own draw such bars in pixels instead.
- **Programs:** <kbd>Space</kbd> cycles six coppers, a source each: `COPPER5`, a red, a green and a blue bar on one sine that mix where they cross; `COPPER`, `COPPER2` and `COPPER3`, one loop (<kbd>T</kbd>: the next), bars of one line, then two, then three and so on down the screen; `COPPER4`, those bars drawn once into mode 13h's pixels, dithered, under a shadowed title; GFXFX2's `COPPER3`, `COPPER5`'s bars steeper and closer together on 360 scanlines; GFXFX2's `COPPER4`, two copper lists at once, bars behind the text and a rainbow in the text's colour; and the gallery's own, bars drawn in pixels, each lit like a cylinder, over a floor that mirrors them.

### 10. DYPP Sinus Scroller (`SCR_DYPP.PAS`, `DYCP.PAS`, `SCR_SIN.PAS`, `GRAPHSCR.PAS`, `VGASCROL.PAS` & `SCR_VGA.PAS`)
- **Author:** Bas van Gaalen (1994–1995); the DYPP scroller is the gallery's own, after `SCR_DYPP.PAS`
- **Math Principle:** DYPP, different Y pixel positions: each pixel column of the scrolling text is drawn at its own height, on a sum of two sines,
  $$y(x, t) = 100 + A_1 \sin(0.024x + 2.5t) + A_2 \cos(0.045x - 1.6t) - 12,$$
  so the letters bend along the wave; a DYCP, different Y character positions, moves whole characters instead, each at its own point of a sine.
- **Technique:** A scroller moves its text a column at a time, the next column of the current character's glyph coming in at the edge. The sine scrollers then place each column, each character or each dot at its own height from a sine whose phase moves, so the wave runs along the text.
- **Programs:** <kbd>Space</kbd> cycles six scrollers, a source each: the gallery's own, after `SCR_DYPP`, the 8x8 font with each column on a sum of two sines; Bas's `DYCP`, each character of a line at its own height on a sine; `SCR_SIN`, after the scroll of Future Crew's Unreal, the font as loose dots two pixels apart on two sines; `GRAPHSCR`, the 8x8 font at twice its size through fixed stripes; `VGASCROL`, the 8x8 font through stripes from blue to light cyan; and `SCR_VGA`, the 8x16 font in hues that shift with the line, the column and the character.

### 11. Realtime Julia Fractal (`FRACTAL3.PAS`, `FRACZOOM.PAS` & `mandelbrot.cpp`)
- **Author:** Bas van Gaalen (1994) & Johan Gardhage (retro-demoeffects); the real-time Julia set is the gallery's own, after `FRACTAL3.PAS`
- **Math Principle:** Iterated complex quadratic mapping:
  $$z_{n+1} = z_n^2 + c, \quad z, c \in \mathbb{C}$$
  A point has escaped once $|z_n|^2 > 4$.
- **Technique:** Each pixel is a point of the complex plane: a Julia set fixes $c$ and iterates from the pixel's $z$, the Mandelbrot set iterates from $z = 0$ with the pixel's $c$. The steps before $|z|$ passes 2 pick the pixel's colour, and the points that never leave are the set.
- **Programs:** <kbd>Space</kbd> cycles three fractals, a source each: the gallery's own, after `FRACTAL3`, a Julia set worked out each frame while $c$ moves on a Lissajous path and the palette turns; Bas's `FRACZOOM`, the Julia set of $c = 0.3 - 0.5i$ drawn six times at widening windows, then played back and forth as a zoom; and Gardhage's `mandelbrot.cpp`, a zoom into the Mandelbrot set's edge until a double no longer resolves it and the picture breaks into blocks.

### 12. Sine Warp (`SINMAP.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `SINMAP.PAS` (1994)
- **Math Principle:** Inverse mapping: each screen pixel $(x, y)$ shows the texel under $(x - d_x, y - d_y)$, for the amplitude $A$ and the frequency $f$,
  $$d_x = A \sin(0.045 f y + 2.8t) + 0.35 A \cos(0.040 f x - 2.2t)$$
  $$d_y = 0.75 A \cos(0.040 f x - 2.2t) + 0.225 A \sin(0.025 f (x + y) + 1.5t)$$
- **Technique:** A pixel whose point falls outside the 160×100 texture shows the backdrop. The texture's colours sit in the middle of ramps of 32 entries, and each pixel moves 12 times the cosine of its first wave's phase along its ramp, so the folds look lit.

### 13. 3D Checkerboard Plane (`3DCHKBRD.PAS`)
- **Author:** The gallery's own, after `3DCHKBRD.PAS` by Bas van Gaalen & Sean Palmer (1994)
- **Math Principle:** A 7×7 grid of vertices 14 apart, each lifted by a wave,
  $$z = 16 \sin(0.07x + 3.2t) \cos(0.07y + 2.4t),$$
  or by $12 \sin(0.002xy + 2.8t)$ in ripples along hyperbolas, or left flat, then turned and projected in perspective.
- **Technique:** The 36 tiles are sorted by the mean depth of their four corners and filled from the farthest, the painter's algorithm, each as two triangles. A tile's light is $0.2 + 0.8\,|N \cdot L|$, its normal against the light from either side, and picks an entry of its colour's ramp.

### 14. Phosphor Lissajous Trails (`FADEPLOT.PAS`, `PLOT.PAS`, `DOTS3.PAS`, `linedance2.cpp` & `lissajou`)
- **Author:** Bas van Gaalen (1994), Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish); the phosphor curves are the gallery's own, after `FADEPLOT.PAS`
- **Math Principle:** A curve whose coordinates are sums of sines of whole multiples of $t$, so it closes at $2\pi$,
  $$\vec p(t) = \sum_k \vec a_k \sin(n_k t + \varphi_k),$$
  drawn as dots over a screen that fades instead of clearing:
  $$\text{pixel}(x, y, t) \leftarrow \max(0, \text{pixel}(x, y, t-1) - \text{decay})$$
- **Technique:** Dots drawn where the curve is now, over what earlier frames left, leave a trail as the older dots fade or are cleared. The gallery's own fades every pixel by the decay, `PLOT` draws ten shades of its chain ahead of the dots it clears, `lissajou` dims its screen to 0.7 each frame, and `DOTS3` and `linedance2.cpp` redraw their dots a step on.
- **Programs:** <kbd>Space</kbd> cycles five curves, a source each: the gallery's own, after `FADEPLOT`, 160 dots along a 3D knot or Lissajous curve; Bas's `PLOT`, a chain of 76 dots on sums of two sines, a bright head running ahead of nine dimmer shades; `DOTS3`, a random Lissajous figure of dots on one sine table, passing behind “ press a key ”; Gardhage's `linedance2.cpp`, 360 dots on sums of three sines, coloured by how far right they are; and Turpeau's `lissajou`, 3D knots of 3×3 splats added on a screen dimmed each frame (<kbd>K</kbd>: the next knot).

### 15. 3D Translucent Glass (`TRNSVECT.PAS`, `3D_TRANS.PAS` & `3D_HOLE.PAS`)
- **Author:** David Dahl (1994) & Bas van Gaalen (1994); the glass polyhedra are the gallery's own, after Bas's programs
- **Math Principle:** `TRNSVECT`'s facets are bits of the palette index, ORed over the background, so each overlap shows in entries of its own:
  $$I(x, y) = B(x, y) \mid 32 f_1(x, y) \mid 64 f_2(x, y) \mid 128 f_3(x, y), \quad x' = 160 + \frac{200 x}{z + 200}$$
  The gallery's own glass adds its faces' tints, saturating:
  $$I(x, y) \leftarrow \min(255, I_{\text{cur}}(x, y) + I_{\text{poly}})$$
- **Technique:** Transparency in a palette blends no colours: the index is built so that each overlap has entries of its own, by ORing in a bit a facet or by adding a tint a face. An OR or a saturating add gives the same result in any order, so the faces need no sorting.
- **Programs:** <kbd>Space</kbd> cycles two glasses, a source each: David Dahl's `TRNSVECT`, three facets of a box in red, green and blue over a grey grid that scrolls by its palette alone; and the gallery's own, after `3D_TRANS` and `3D_HOLE`, a cube, an octahedron or a ring whose lit faces add their tint.

### 16. Sine Wave Dot Matrix (`DOTS1.PAS` & `DOTS2.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `DOTS1.PAS` and `DOTS2.PAS` (1994)
- **Math Principle:** Each dot's place is a sum of sines of its index and the time, as on the ribbon,
  $$x_i = 85 \sin(1.6u + 2.2t) + 30 \cos(2.8u - 1.4t), \quad u = 0.018\,i,$$
  with $y$ and $z$ sums of the same kind, turned by a steady spin and projected in perspective.
- **Technique:** A dot's colour grows as it nears, a dot nearer than 170 adding 3/4 of it to the pixels right of and below it, and each frame takes 4 from every colour instead of clearing, so the dots leave fading trails. The patterns are a ribbon of 850 dots, a ring wound five times round with a wave running round it, and a 9×9×9 grid rippling out from its centre.

### 17. Bouncing Physics Spheres (`BOUNCE.PAS` & `bball`)
- **Author:** Pierre-Jean Turpeau (oldskewlish); the bouncing spheres are the gallery's own, after Bas van Gaalen's `BOUNCE.PAS` (1994)
- **Math Principle:** Gravity stepped a small time $\Delta t$ at a time, and a rebound that keeps the fraction $e$ of the speed:
  $$v \leftarrow v + g\,\Delta t, \quad y \leftarrow y + v\,\Delta t, \quad v' = -e \cdot v \text{ at the floor}$$
  On each landing a squash $s$ springs back, the ball $R(1 + s)$ wide and $R(1 - 0.75s)$ high, about the area of its circle.
- **Technique:** The gallery's balls are stepped 120 times a second, shaded per pixel as spheres, over shadows that widen and thin with their height. `bball`'s jelly ball instead has semi-axes $m \pm e$ that a spring drives, flattening on the floor and wobbling in the air as $e_0 e^{-6t} \cos 16\pi t$.
- **Programs:** <kbd>Space</kbd> cycles two balls, a source each: the gallery's own, after `BOUNCE`, lit balls bouncing on a checkered floor; and Turpeau's `bball`, a jelly ball that flattens on the floor and wobbles in the air.

### 18. Electric Field Lines (`FIELD.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `FIELD.PAS` (1994)
- **Math Principle:** The field and the potential of point charges, the distance softened so they stay finite at a charge:
  $$\vec{E}(\vec{r}) = \sum_i 1000\, q_i \frac{\vec d_i}{r_i^3}, \quad V(\vec{r}) = \sum_i \frac{120\, q_i}{r_i}, \qquad \vec d_i = \vec r - \vec r_i, \quad r_i^2 = |\vec d_i|^2 + 4$$
- **Technique:** From each positive charge 16 lines start, each plotting a pixel and stepping 1.5 pixels along $\vec E / |\vec E|$, up to 140 times, until it leaves the screen or enters a negative charge. Behind them the heatmap colours each 2×2 block by $|V|$ plus a sine of $V$, which lays bands along the equipotentials.

### 19. Spiral & Twister (`SPIRAL.PAS`, `SCR_SPRL.PAS`, `twister2.cpp` & `twister`)
- **Author:** Bas van Gaalen (1994–1995), Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish); the twisting column, polar spiral and ribbon are the gallery's own
- **Math Principle:** A scroll text turned on its side and strung along a sine: each column $x$ holds a row of the 8x8 ROM font, the rows moving a column left a retrace, and the row's 8 bits are drawn as 8 pixels from $x$ on, on the sine's scanline, so where the sine is flat the next columns cover most of them:
  $$\text{pixel}\left(x + k,\ s[x]\right) = \text{row}[x] \text{ bit } (7 - k) \ ?\ \text{colour} : 0$$
  `SPIRAL` keeps the sine still, $s[x] = 168 + \operatorname{round}\left(22 \sin\tfrac{5\pi x}{320}\right)$ over 2.5 periods; `SCR_SPRL` ("an oldy a-la Amiga") moves it a step a retrace, $s = 50 + \operatorname{round}\left(20 \sin\tfrac{4\pi (x + j)}{255}\right)$, clearing the last retrace's pixels first. Both colour a column light cyan where the sine's cosine is positive and cyan elsewhere.
- **Technique:** A spiral scroller lays each glyph row of the text flat at its own column of a sine, so the text stands up where the sine is steep and folds where it turns. A twister draws a square bar a row or a column at a time, each turned by its own angle, and shows the faces turned toward the viewer.
- **Programs:** <kbd>Space</kbd> cycles five spirals and twisters, a source each: Bas's `SPIRAL`, the scroll text on a still sine; `SCR_SPRL`, the text on a sine that moves the other way; Gardhage's `twister2.cpp`, a square bar along the screen with a line of text scrolling round its faces; Turpeau's `twister`, a square bar down the screen, outlined and shadowed, in three shadings (<kbd>T</kbd>); and the gallery's own, a lit twisting column, a polar spiral and a sine ribbon (<kbd>M</kbd>).

### 20. Radar Scope Sweep (`SWEEP.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `SWEEP.PAS` (1994)
- **Math Principle:** A beam from the centre to the scope's edge at $(x_0 + R\cos\theta,\ y_0 + R\sin\theta)$, $\theta$ turning, drawn into a screen that is never cleared, where 60 times a second every index above 33 drops by 3 and 31 to 33 drop to 0:
  $$I \leftarrow I - 3$$
- **Technique:** A palette index is a brightness, so the fading trail is arithmetic on the indices: what the beam drew fades to black in about a second and a quarter, and the grid is drawn again only over dark pixels. A contact lights up when the beam passes within 0.12 radians of it and dims over about two seconds.

### 21. 3D Vectorballs (`VECTBALL.PAS`)
- **Author:** Maple Leaf (Gruian Radu), 1996-97, with his units ENGINE3D and XMODE, the latter his adaptation to Pascal of Kaos of Black Magic's C++; the shaded vectorballs are the gallery's own
- **Math Principle:** 48 balls turned by the rotation $\theta$ about $z$ and the tilt $\varphi$ about $x$, from tables of 256 times each degree's sine and cosine, each product integer and each sum shifted down 8 bits, then projected:
  $$x' = x\cos\theta - y\sin\theta, \quad u = x\sin\theta + y\cos\theta, \quad y' = u\sin\varphi + z\cos\varphi + y_0, \quad z' = 300 + u\cos\varphi - z\sin\varphi,$$
  $$(X, Y) = \left(160 + \frac{250\,x'}{z'},\; 100 - \left\lfloor \frac{14\,q}{16} \right\rfloor\right), \qquad q = \frac{250\,y'}{z'},$$
  the quotients rounded toward 0, the balls drawn far to near in eleven sizes, $\lfloor (z' - 270)/16 \rfloor$ held to 0 to 10. Part one morphs through eight forms, each coordinate stepping 1 a pass toward the next form's; part two sends the balls round and up and down through a table of heights, $h_k = \lfloor 100 \sin(\pi k / 256) \rfloor$, at 1 to 4 places a pass, the viewer's $y_0$ coming from $-40$ to 0 as the heights fall.
- **Technique:** Vectorballs are points drawn as ball pictures, the size picked by depth, sorted and drawn farthest first so the near balls cover the far. `VECTBALL` draws on four pages of unchained mode 13h, the VGA showing the one drawn the pass before.
- **Programs:** <kbd>Space</kbd> cycles two vectorball programs, a source each: `VECTBALL`, 48 balls morphing through eight forms, then rising and falling in a fountain; and the gallery's own, a hollow cube, a double helix or a trefoil knot of balls, each lit as a sphere (<kbd>M</kbd>).

### 22. 2D Wave Equation Water (`water.cpp` / `symwater`)
- **Author:** The gallery's own, after Johan Gardhage's `water.cpp` and the `symwater` of Tran / Renaissance
- **Math Principle:** The discrete wave equation:
  $$h_{t+1}(x, y) = \left(\frac{h_t(x-1, y) + h_t(x+1, y) + h_t(x, y-1) + h_t(x, y+1)}{2} - h_{t-1}(x, y)\right) \cdot d$$
  Each pixel shows the floor at $(x, y) - r \nabla h$, $\nabla h$ the height's differences across the cell.
- **Technique:** Two buffers hold the surface at the last two steps; each step writes the next over the older one and swaps them. The slope bends the floor seen through the water, and where the squared slope passes 0.08 the floor's index is raised, lighting the steepest waves; a drop pushes a dent into the surface.

### 23. Isosurface Metaballs (`metaballs.cpp`, `blobs.cpp`, `metaballs2.cpp` & `metaball`)
- **Author:** Johan Gardhage (retro-demoeffects) & Pierre-Jean Turpeau (oldskewlish); the potential field is the gallery's own
- **Math Principle:** `metaballs.cpp` sums, at every pixel, each ball's radius over its distance, and lights the pixel white where the sum reaches the threshold:
  $$\sum_{i=1}^{5} \frac{50\, r_i}{\left\| p - p_i \right\|} \ge 50$$
  `blobs.cpp` adds a radial blob, $255\,(0.7 - f^2)^{3.3}$ with $f = d^2 / R^2$, to the screen for each of 160 blobs, clamped at 255, so the overlaps glow; each blob steps $-2$ to $2$ a frame at random, and one that reaches an edge starts again from the middle.
- **Technique:** A metaball is a field that falls off with the distance from its centre. Summing the balls' fields at every pixel and thresholding or shading the sum makes blobs that swell toward each other and merge, with no outline ever computed.
- **Programs:** <kbd>Space</kbd> cycles five fields, a source each: Gardhage's `metaballs.cpp`, five balls' fields $50r/d$ turned white where they reach 50; `blobs.cpp`, 160 soft dots added into the screen; `metaballs2.cpp`, four balls' fields $r/d^2$ lit through a palette with a highlight; Turpeau's `metaball`, eight balls' fields $m^2/d^2$ in 20.12 fixed point, in six styles (<kbd>T</kbd>); and the gallery's own, five balls' fields $kR^2/(d^2 + 16)$ as a ramp, a solid blob or contour bands (<kbd>M</kbd>).

### 24. 2D Phong Bump Mapping (`bump.cpp` / `bump2d`)
- **Author:** The gallery's own, after Johan Gardhage's `bump.cpp` and `bump2d`
- **Math Principle:** Each pixel reads a light map, a lit hemisphere made once, at its offset from the light less the height map's gradient:
  $$c(x, y) = \text{light}\bigl(L_x - x + 128 - (H_{x+1} - H_{x-1}),\ L_y - y + 128 - (H_{y+1} - H_{y-1})\bigr),$$
  each texel of the light map $1 + 254\,(0.15 \cdot \text{diffuse} + 0.85 \cdot \text{highlight})$, the highlight Blinn-Phong's to the power 16.
- **Technique:** On flat ground a pixel shows the spot of light round the light's place; on a slope the lookup moves toward or away from the spot's middle, so one side of a ridge shows brighter and the other darker, which reads as relief. The light follows a Lissajous path until the arrows move it.

### 25. Texture Rotozoomer (`TEXTURE.PAS`, `LABER.PAS` & `rotozoom.cpp`)
- **Author:** Stefan Ohrhallinger, "The Faker" of AARDVARK (1993), and Daniel Vollmer, Fusion (1996), after Paul H. Kahler's rotozoomer; the gallery's own rotozoomer is after Johan Gardhage's `rotozoom.cpp` (retro-demoeffects) and Pierre-Jean Turpeau's `rotozoom` (oldskewlish)
- **Math Principle:** `TEXTURE` steps one 32-bit sum along each row, a texel's row the top byte of its high half and its column the top byte of its low half:
  $$r = \frac{\text{IncX}\,(x - 159) + \text{IncY}\,y}{256}, \quad c = \frac{\text{IncY}\,(x - 99) - \text{IncX}\,y}{256}, \quad \text{IncX} = 4d \sin d^\circ, \ \text{IncY} = 4d \cos d^\circ$$
  `LABER` steps 8.8 fixed-point coordinates over an XOR texture, $\text{texel}(u, v) = u \oplus v$, by a 'right' vector a pixel and a 'down' one, 0.6 as long and a quarter turn on, a row:
  $$(u, v) \leftarrow (u, v) + z\,(\cos\theta, \sin\theta) \text{ a pixel}, \qquad (u_0, v_0) \leftarrow (u_0, v_0) + 0.6\,z\,(-\sin\theta, \cos\theta) \text{ a row's start}$$
  The gallery's own is an affine 2D transformation:
  $$\begin{pmatrix} u \\ v \end{pmatrix} = \frac{1}{s(t)} \begin{pmatrix} \cos \theta(t) & -\sin \theta(t) \\ \sin \theta(t) & \cos \theta(t) \end{pmatrix} \begin{pmatrix} x - x_c \\ y - y_c \end{pmatrix}$$
- **Technique:** A pixel's texel is its offset from the centre turned and scaled, which is linear in $x$, so each row works out its first texel and then adds one step a pixel; the texture tiles the plane by wrapping its coordinates. `TEXTURE` lengthens its step with the angle, so the picture shrinks as it turns.
- **Programs:** <kbd>Space</kbd> cycles three rotozoomers, a source each: Stefan Ohrhallinger's `TEXTURE`, AARDVARK's mascot turning and shrinking together; Daniel Vollmer's `LABER`, an XOR texture of which a pass redraws an eighth of the pixels, so the turning picture smears, in one plane or two (<kbd>1</kbd>/<kbd>2</kbd>); and the gallery's own, three textures turned and zoomed.

### 26. Textured 3D Cylinder Tunnel (`rototunnel.cpp` & `wormhole`)
- **Author:** Pierre-Jean Turpeau (oldskewlish, after Calogiuri Enzo Antonio); the textured tunnel, after Johan Gardhage's `rototunnel.cpp` (retro-demoeffects), and the plasma tunnel are the gallery's own
- **Math Principle:** A pixel at angle $\theta$ round the vanishing point and $r$ from it reads the texture at
  $$u = \frac{256\,(\theta + \pi)}{2\pi} + u_0(t), \quad v = \frac{4200}{r} + v_0(t)$$
- **Technique:** Down a cylinder, the pixel at angle $\theta$ and distance $r$ sees the wall at angle $\theta$ and at a depth that grows as $1/r$, so a tunnel is a texture read at those two coordinates: adding to $u$ rolls it and adding to $v$ flies down it. The coordinates need working out only once, into a table or a map.
- **Programs:** <kbd>Space</kbd> cycles three tunnels, a source each: the gallery's own, after `rototunnel.cpp`, three textures fogged toward the far end, its vanishing point swaying; Turpeau's `wormhole`, a 16×16 texture scrolled through a map of bent rings (<kbd>M</kbd>: the map); and the gallery's own plasma tunnel, a fractal plasma lining the upper half and its reflection in the lower.

### 27. Environment-Mapped 3D Objects (`TEX.PAS`, `TEX3.PAS` & `3D/TEX.PAS`)
- **Author:** Daniel Vollmer, Fusion (1996), with his GRAPH.ASM and CALC.ASM and 3D/TEX's own GRAPH.ASM, his engine's fixed-point routines after Tigerturtle (Christian Schmidt), with thanks to Tigerturtle and Krash for their help; the chrome polyhedra are the gallery's own, after Johan Gardhage's `environcube.cpp`
- **Math Principle:** An object turned by $a$ about $x$, $2a$ about $y$ and $-a$ about $z$, $a$ one 512th of a turn more each pass, from tables of $65535 \sin$ and $65535 \cos$, in 16.16 fixed point, each product bits 16 to 47 of the 64-bit one, then projected:
  $$\mathbf{p}' = R_z(-a)\,R_y(2a)\,R_x(a)\,\mathbf{p}, \qquad (X, Y) = (160, 100) + \frac{128\,(p'_x, p'_y)}{p'_z + 40},$$
  the quotients rounded toward 0. Each corner's normal $\mathbf{n}$, its faces' averaged, turned with it, reads the environment at $(n_x + 1,\, n_y + 1) \cdot 16384$. Each face whose turned normal's $z$ is under $\tfrac15$ is filled a row at a time over a depth buffer, its corners' depths $z/64$, its texture's corners fixed by the edges' numbers; a pixel nearer than the buffer holds takes the shade of its texel $t$, 0 to 9, and its environment value $e$, 0 to 127:
  $$\text{shade}(t, e) = \left\lfloor \tfrac12 \operatorname{round}\left(28t \cdot \frac{e}{355}\right) \right\rfloor \;(e \le 100), \qquad \left\lfloor \tfrac12 \operatorname{round}\left(28t \cdot \frac{e}{355 - \frac{e - 101}{0.26}} + \frac{e - 101}{1.6875} + \frac{4\,(e - 101)(9 - t)}{27}\right) \right\rfloor,$$
  or 63 where the second rounds to 127 or more. `TEX3` moves each turned point $k$, counted from 1, on pass $t$, counted from 0, and bends its normal before it is shown, its angles in 512ths modulo 512:
  $$\mathbf{p}' \mathrel{+}= \bigl(S(64t + 128k),\; C(32t + 64k),\; 2S(64t + 128k)\bigr), \qquad (n_x, n_y) \mathrel{+}= (u, -u), \quad u = \tfrac14 S(8t + 128k),$$
  $S$ and $C$ the tables' $65535 \sin$ and $65535 \cos$, $u$ rounded toward 0, the normal's two held to $\pm 65535$. `3D/TEX` shows the object twice a pass, $X = 160 + 128\,(p'_x \mp 2)/(p'_z + 40)$: shifted left in red on the even columns, then, the depth buffer cleared, shifted right in blue on the odd ones.
- **Technique:** Environment mapping gives each corner a place on a picture of light, picked by where its turned normal points, and steps those places across each face, so the light slides over the object as it turns. Vollmer's programs also step a texture across each face and combine the two through a shade table, over a depth buffer.
- **Programs:** <kbd>Space</kbd> cycles four programs, a source each: Vollmer's `TEX`, an object textured and environment-mapped over a depth buffer (<kbd>O</kbd>: the next object); `TEX3`, the object wobbling, its points moved and its normals bent by sines (<kbd>D</kbd>: drawn twice, <kbd>T</kbd>: in two colours); `3D/TEX`, the object as a red and blue anaglyph on interleaved columns (<kbd>W</kbd>: `TEX3`'s wobble); and the gallery's own, after `environcube.cpp`, solids that reflect the picture of a sphere, $\vec R = 2(\vec N \cdot \vec V)\vec N - \vec V$.

### 28. 3D Strange Attractors (`attractors.c`)
- **Author:** The gallery's own, after Pierre-Jean Turpeau's `attractors.c` (oldskewlish)
- **Math Principle:** A point stepped through a chaotic system: the flows of Lorenz ($\dot{x}=\sigma(y-x), \dot{y}=x(\rho-z)-y, \dot{z}=xy-\beta z$), Rössler and Aizawa by Euler's method, $p \leftarrow p + f(p)\,\Delta t$, and Pickover's map by $p \leftarrow f(p)$.
- **Technique:** A ring of 8192 points keeps the path, each update's 80 new steps writing over the oldest. Each frame the points are turned, projected and added as 3×3 splats into a screen whose indices are first scaled by 210/256, so what was drawn fades and the parts the point passes most glow white.

### 29. 3D Gravitational Well (`ROT7.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `ROT7.PAS` (1994)
- **Math Principle:** `ROT7`'s 169 points, a 13×13 grid 12 apart under a bump of heights rising to 99 at the middle, turned and projected with the camera $Z_c = 300$ away:
  $$x' = 160 + \frac{x\, Z_c}{Z_c - z}, \quad y' = 100 + \frac{y\, Z_c}{Z_c - z}$$
- **Technique:** The points are drawn as dots in entry $30 + z/8$, brighter the nearer, or joined to their neighbours in a wireframe. The third mode adds 160 particles circling the middle at $45/\sqrt r$ radians a second, at heights $55 - 320/(r + 6)$ that fall toward the middle like a funnel.

### 30. Compound Sine Wavy Ribbon (`WAVY.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `WAVY.PAS` (1995)
- **Math Principle:** Three sine tables read at the column plus their own phases and summed,
  $$y(x) = T_1[x + \varphi_1] + T_2[x + \varphi_2] + T_3[x + \varphi_3],$$
  $T_1$ one turn of $99 + 50 \sin$, $T_2$ and $T_3$ two turns of $25 \cos$ and $25 \sin$, the indices modulo 255.
- **Technique:** Sixty times a second the first phase steps on and the other two step back, so the parts slide against each other and the wave changes shape as it moves. It is drawn four ways: a dot a column (`WAVY`'s way), a shaded ribbon, a wave whose old frames fade, and the three sines apart beside their sum.

### 31. 100 Additive Transparent Sprites (`SPRITES2.PAS`, `SPRITES.PAS`, `SPRITES1.PAS`, `SPRITES3.PAS` & `bobs`)
- **Author:** Bas van Gaalen (1994–1995) & Pierre-Jean Turpeau (oldskewlish); the ORed sprites are the gallery's own, after `SPRITES2.PAS` by Bas van Gaalen and David Dahl (1995)
- **Math Principle:** Translucency by palette bits: an index's low three bits are a shade, bits 3, 4 and 5 are red, green and blue, and bit 7 a grey backdrop; a sprite ORs its bit into the screen and the palette shows each mix of bits as the mix of their colours:
  $$P \leftarrow P_{\text{bg}} \mid S_{\text{rgb}}, \quad \text{Red} (8) \mid \text{Green} (16) \to \text{Yellow}, \quad \text{Red} (8) \mid \text{Blue} (32) \to \text{Magenta}, \quad \dots$$
- **Technique:** An OR gives the same result whichever sprite is drawn first, so the ORed sprites need no order. Bas's sprite programs draw on a page in memory, putting back the background kept apart, drawing each sprite at its new place with colour 0 left out, and copying the page to the screen each retrace.
- **Programs:** <kbd>Space</kbd> cycles five sprite programs, a source each: the gallery's own, after `SPRITES2`, 20 to 150 balls ORed over a backdrop in three formations; Bas's `SPRITES`, ten 17×17 rings bouncing over a pattern that scrolls a pixel left a retrace; `SPRITES1`, 100 8×8 balls on sums of a sine and a cosine over a gradient; `SPRITES3`, 200 solid 3×3 sprites over diagonal bands; and Turpeau's `bobs`, a snake of shaded 32×32 bobs that grows to 1025.

### 32. Blinking / Twinkling Stars (GFXFX2's `STARS.PAS` & `STARS2.PAS`)
- **Author:** Bas van Gaalen (1995); the constellations and shooting stars are the gallery's own, after `STARS2.PAS`, `STARS`'s earlier version on the CRT unit, which puts a star out a phase sooner
- **Math Principle:** A star's 5×5 cross is drawn at its band plus its phase plus a mask:
  $$P(x, y) = \text{mask}[\text{phase} > 10, \Delta x, \Delta y] + \text{band} + \text{phase}$$
  Stars take one of six palette bands of 30 entries (red, green, blue, yellow, cyan, white): 10 rising to 60, 10 falling, 10 black, so a star brightens, fades and goes out in its band.
- **Technique:** Stepping the phase alone brightens and fades a star: each redraw moves its pixels a phase along the band, a few phases apart from one another, and after phase 10 the mask turns inside out, so the arms' ends go black first.
- **Programs:** <kbd>Space</kbd> cycles two skies, a source each: GFXFX2's `STARS`, 100 stars lighting at random places on a screen never cleared; and the gallery's own, after `STARS2`, stars on a screen cleared each frame, with lines between neighbours and shooting stars.

### 33. 3D Particle Morphing (`dotmorph.cpp`)
- **Author:** The gallery's own, after Johan Gardhage's `dotmorph.cpp`
- **Math Principle:** Every shape is the same $N$ points, 1024 to 4096, and point $i$ of one shape glides to point $i$ of the next:
  $$\vec{P}_i = \vec A_i + (\vec B_i - \vec A_i)\,\frac{1 - \cos \pi\alpha}{2}, \quad \alpha: 0 \to 1,$$
  so the dots start and stop slowly.
- **Technique:** The five shapes, a sphere on a Fibonacci spiral, a torus, a cube, a double helix and a trefoil knot, are each made once as $N$ points. The points are turned, projected and coloured by their depth, on a screen cleared each frame or, with trails, with every colour scaled by 210/256.

### 34. Moiré Optical Interference (`MODEX.PAS`, `HICOL2.PAS` & `moire.c`)
- **Author:** Bas van Gaalen (1994), Daniel Vollmer, Fusion (1996); the moiré is the gallery's own, after Pierre-Jean Turpeau's `moire.c` (oldskewlish)
- **Math Principle:** `MODEX` fills a screen twice the display's height with two zone plates, $c = 128 + (x^2 + y^2) \bmod 128$ below and $c = (x^2 - y^2) \bmod 128$ above, and moves two of the CRTC's registers each retrace: the start address to row $400 + 80 + \mathrm{round}(80\cos\frac{\pi t}{50})$, over the circles, and the line compare, after which the display starts again from memory's first row, to scanline $140 + 4\,\mathrm{round}(30\sin\frac{\pi t}{50})$. `HICOL2` takes each of three colours from a sine of the squared distance to its own centre, adding $2(x - x_k)$ along each row to a sum that starts at $(y - y_k)^2 + x_k^2$:
  $$c_k = S\!\left[\frac{(x + 1 - x_k)^2 + (y - y_k)^2 - (x + 1)}{8} \bmod 256\right], \qquad S[i] = 32 + 31 \sin\frac{i\pi}{128}$$
  The gallery's own numbers the rings by a pixel's distances $r_k$ to moving centres, times the density, and overlays them:
  $$I_{\text{xor}} = \left(\lfloor r_1 / 16 \rfloor \oplus \lfloor r_2 / 16 \rfloor\right) \bmod 2, \qquad I_{\text{wave}} = \tfrac12\left(\sin\tfrac{2\pi r_1}{28} + \sin\tfrac{2\pi \cdot 1.33\, r_2}{28}\right)$$
- **Technique:** Two sets of rings overlaid cut each other into fringes where their bands cross. `MODEX` draws its plates once and moves them by the VGA's start address and line compare alone, `HICOL2` works out three sets of rings each pass and shows them on scanlines that take turns, and the gallery's own moves its centres on Lissajous paths.
- **Programs:** <kbd>Space</kbd> cycles three moirés, a source each: Bas's `MODEX`, his first mode X routines, circles sliding over hyperbolas on a split screen; Daniel Vollmer's `HICOL2`, rings in red, green and blue on scanlines that take turns, which the eye mixes; and the gallery's own, two or three centres' rings XORed or summed (<kbd>M</kbd>).

### 35. Kaleidoscope Line Dance (`linedance3.cpp`)
- **Author:** The gallery's own, after Johan Gardhage's `linedance3.cpp` (retro-demoeffects); the Qix after the arcade game Qix (Taito, 1981)
- **Math Principle:** A chain of 180 points trailing a head that swings on nested sines, turned about the middle; each other point moves about halfway to the point before it,
  $$P_i \leftarrow \frac{P_i + P_{i-1}}{2 + k/N}, \quad k = 0.8 \sin\frac{t}{15} + d,$$
  $t$ twice the seconds and $d$ the damping, so the chain follows the head like a spring. Mirrored 4-way across horizontal and vertical axes: $(x, y)$, $(W - x, y)$, $(x, H - y)$, $(W - x, H - y)$.
- **Technique:** The lines between the points fade from head to tail, each pixel keeping the brighter of the line and what is there, on a screen dimmed to 220/256 each frame so they leave trails.
- **Programs:** <kbd>Space</kbd> cycles two line dances, a source each: the gallery's own chain, after `linedance3.cpp`, in three sets of mirrors (<kbd>M</kbd>); and the gallery's own Qix, after Taito's, a line whose ends bounce round the screen, trailing its last 8 to 96 lines.

### 36. XOR Fractals & Circles (`xorcircles.cpp`)
- **Author:** The gallery's own, after `xorcircles.cpp` by Johan Gardhage and Sean Palmer
- **Math Principle:** Integers XORed per pixel. XORed rings, for a pixel's distances $r_1$ and $r_2$ to two centres and the scale $s$:
  $$C(x, y) = \bigl(\lfloor 1.6\, s\, r_1 \rfloor \oplus \lfloor 1.6\, s\, r_2 \rfloor\bigr) \bmod 256$$
  The XOR texture $x \oplus y$, whose every bit is a checkerboard of squares of that bit's size, so together they nest; and the shifted XOR $((x + k) \oplus y) \oplus (x \oplus (y + k))$ XORed with bits 7 to 14 of $xy$.
- **Technique:** Each distance alone, as an index, makes rings about its centre; their XOR breaks the two sets into cells where they cross. Both centres follow one Lissajous path, the second 1.66 ahead of the first.

### 37. Water Surface Reflection (`reflet.c`)
- **Author:** The gallery's own, after Pierre-Jean Turpeau's `reflet.c` (oldskewlish)
- **Math Principle:** Water row $j$, counted from the horizon down, copies picture row $99 - j$ moved by waves that grow with $j$, with bit 7 set:
  $$\text{water}(x, j) = \text{picture}\left(x + A \cos\left(\tfrac{j}{4} + \psi\right)\tfrac{j}{22},\ 99 - j + A \sin\left(\tfrac{j}{3} + \varphi\right)\tfrac{j}{18}\right) \mid 128$$
- **Technique:** The picture uses entries 0 to 127, and entries 128 to 255 hold the same colours darker and bluer, so the reflection is the picture's own pixels with bit 7 set. The waves grow toward the viewer, so the near water ripples more.

### 38. 3D Bouncing & Rotating Sphere (`ROT10.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `ROT10.PAS` (1994)
- **Math Principle:** `ROT10`'s 100 points on a sphere of radius 30, turned and projected,
  $$X_p = c_x - \frac{x \cdot D}{z - D}, \quad Y_p = 35 + \text{ptab}[\text{pc}] - \frac{y \cdot D}{z - D}, \quad D = 100,$$
  `ptab` a 256-entry table of a parabola from 123 down to 0 and back to 126.
- **Technique:** The ball bounces by reading its height from the table, `pc` stepping 120 entries a second, and crosses the screen between 45 and 275. Each dot's entry is $z/2 + 32$, so the near side is brighter, over a shadow that narrows as the ball rises.

### 39. Mosaic Pixelation & Decimation (`PIXELATE.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `PIXELATE.PAS` (1994) and Pierre-Jean Turpeau
- **Math Principle:** The screen is cut into blocks of $b_x \times b_y$ pixels from its top left, and each block filled with one colour of the scene: its top left pixel's, as `PIXELATE.PAS` takes it,
  $$c = \text{scene}[j\, b_y][i\, b_x],$$
  its middle pixel's, or the mean of its pixels' indices.
- **Technique:** To dissolve one scene into the next, the block grows from 1 to 48 pixels over 1.2 s as the square of the time, the next scene takes the first's place, and the block shrinks back. The other modes breathe the block with a sine, step it through 1, 2, 4 up to 64, or change its width and height apart.

### 40. Stretch & Wobble Scroller (`STRSCR.PAS`, `EFFECT4.PAS`, `EFFECT2.PAS`, `STRETCH.PAS`, `SCR_UP.PAS` & GFXFX2's `STRETCH.PAS`)
- **Author:** Bas van Gaalen (1994–1995); the two `STRSCR` stretchers are the gallery's own, after `STRSCR.PAS`
- **Math Principle:** A stretcher draws a picture's rows with a pen that each row moves down by a step from a table,
  $$s = \text{diffsin}[(y + i_1 + i_2) \bmod 64],$$
  so the rows spread apart where the steps are large and a row whose step is 0 is left out; each column is moved down by a sine, $\text{stab}[(i_2 + \text{pen} + x) \bmod 256]$, and moving $i_1$ and $i_2$ makes the stretch travel along the picture.
- **Technique:** A stretch moves rows, not pixels: a row is drawn taller, skipped, or copied over the rows below it. GFXFX2's `STRETCH` does it with no copy at all, setting the CRTC's offset, how far in memory a row starts from the row before, to 0, so one row of memory shows down the rest of the screen.
- **Programs:** <kbd>Space</kbd> cycles seven stretchers, a source each but the second `STRSCR`, which shares the first's: the gallery's own, after `STRSCR`, a scroll text stretched by the table and wobbled by a sine over copper bars; Bas's `EFFECT4`, the logo pulled down like an accordion, each of its rows copied over all the rows below it; the gallery's own `STRSCR` again, a second moving sine added to its wobble; `EFFECT2`, the logo melting down the screen in strips; `STRETCH`, the `EXPLORER.INC` logo stretched row by row, each column bobbing; `SCR_UP`, a credits scroll rising a pixel a retrace in Mode Q; and GFXFX2's `STRETCH`, a picture unrolled down the screen by the CRTC's offset register.

### 41. 3D Glenz Vector Polyhedron (`glenzcube.cpp` & `glenzshadedcube.cpp` / Red Sector)
- **Author:** Red Sector (Amiga megademo) & Johan Gardhage (retro-demoeffects); the glenz polyhedra are the gallery's own, after both
- **Math Principle:** Every face of a solid is filled, front and back, each adding its colour to the pixels under it:
  $$\text{fb}[y, x] \leftarrow \min(255, \text{fb}[y, x] + \text{facet\_color})$$
  so a pixel comes to the sum of the faces over it, and the sum does not depend on the order: the faces need neither sorting nor culling.
- **Technique:** The palette turns the sums into colours. In `glenzcube.cpp` a face is colour 1 or 2 and the sums run from black through reds to white; in `glenzshadedcube.cpp` a face's shade is $30 + 64\cos\theta$ to the light, half that for a face turned away; the gallery's own gives each face a colour of its own and adds its border.
- **Programs:** <kbd>Space</kbd> cycles three glenzes, a source each: the gallery's own, a cube, an octahedron or a rhombic dodecahedron (<kbd>P</kbd>); Gardhage's `glenzcube.cpp`, a cube with a pyramid on each face in two colours; and `glenzshadedcube.cpp`, a cube lit from the viewer.

### 42. 3D Texture-Mapped Cube (`3D_TMAP2.PAS`, `3D_TMAP3.PAS`, `plasmacube.cpp` & `scrollercube.cpp`)
- **Author:** Jeroen Bouwens & Bas van Gaalen (1994) and Johan Gardhage (retro-demoeffects); the texture-mapped cube is the gallery's own, after `3D_TMAP2.PAS` and Gardhage's `texturecube.cpp`
- **Math Principle:** Affine texture mapping: along each row of a triangle the texture coordinates step linearly,
  $$u(x) = u_L + (x - x_L) \cdot \Delta u, \quad v(x) = v_L + (x - x_L) \cdot \Delta v,$$
  and the pixel takes the texel at $(u, v)$; in the gallery's own a face's texels are lit by $0.35 + 0.65 \max(0, \vec N \cdot \vec L)$.
- **Technique:** The triangles turned away from the viewer are skipped, the gallery's own by the sign of $(x_1 - x_0)(y_2 - y_0) - (y_1 - y_0)(x_2 - x_0)$ on the screen. `plasmacube.cpp` and `scrollercube.cpp` redraw their textures every frame and `3D_TMAP3` moves its tiles' texture coordinates, so the pictures move on the faces.
- **Programs:** <kbd>Space</kbd> cycles four cubes, a source each: the gallery's own, three 64×64 textures lit by Lambert's law; Gardhage's `plasmacube.cpp`, its faces a plasma redrawn every frame; `scrollercube.cpp`, its faces a scroll text; and Jeroen Bouwens's `3D_TMAP3`, the tiles of GFXFX2.PCX's “GFX FX2”, darker as they are farther, zooming in and out.

### 43. Fractal Landscape Flight (`SCAPE.PAS` / `SCAPE2.PAS`)
- **Author:** The gallery's own, after Bas van Gaalen's `SCAPE.PAS` and `SCAPE2.PAS` (1994)
- **Math Principle:** A 256×256 height map made by diamond-square midpoint displacement, each step's random range 0.53 of the one before, drawn column by column: along a column's ray the height $H$ at distance $d$ projects to
  $$y = \text{horizon} + \frac{115\,(z_{\text{cam}} - H)}{d},$$
  and where that row is above the highest yet drawn in the column, the rows between take the height's colour.
- **Technique:** The ray's distance starts at 8 and grows by 1 plus 1.6% of itself a step up to 260, so the near terrain is read finely and the far coarsely. The colour comes from the height's band, water, sand, grass, rock or snow, and past $d = 140$ a fog table moves it toward the horizon's haze.

### 44. 3D Waving Cloth & Dot Flag (`dotflag.cpp` & `EFFECT.PAS`)
- **Author:** Johan Gardhage (retro-demoeffects) & Bas van Gaalen (1994); the waving cloth is the gallery's own, after `dotflag.cpp`
- **Math Principle:** The gallery's own cloth is 80×50 dots, each moved toward the viewer by travelling waves,
  $$z(u, v, t) = A\,u^{0.75}\left(0.75 \sin(9.5u - \omega t) + 0.25 \cos(6v + 4u - 2.2t)\right),$$
  $u$ from 0 at the pole to 1 at the free edge, so the cloth is still at the pole and waves most at its edge; nothing is simulated, each dot's place is a formula of the time.
- **Technique:** A dot flag draws a flag as a grid of dots, each moved by a sine whose phase runs along the grid, so a wave passes through it. `EFFECT` draws its dots on a screen that is never cleared, so they smear the logo into ribbons.
- **Programs:** <kbd>Space</kbd> cycles three flags, a source each: the gallery's own, after `dotflag.cpp`, a cloth of dots in 3D lit by the wave's slope; Gardhage's `dotflag.cpp`, the Swedish flag as 64×40 dots; and Bas's `EFFECT` (“Bitmap effect, no1”), dots of the logo moved by two sines on a 640×480 screen.

### 45. 3D Concentric Ring Dot Tunnel (`dottunnel.cpp` & `dottunnel2.cpp`)
- **Author:** The gallery's own, after Johan Gardhage's `dottunnel.cpp` and `dottunnel2.cpp`
- **Math Principle:** 48 rings of 64 dots, radius 85, stand 6 apart along $z$; ring $k$ is at depth $(6k - \text{distance}) \bmod 288$, so a ring that passes the camera comes back at the far end, and its dots project to
  $$(x_s, y_s) = c + \frac{165}{z}\bigl(85\cos\theta + s_x(z),\ 85\sin\theta + s_y(z)\bigr),$$
  $s_x$ and $s_y$ sines of the ring's depth and the time.
- **Technique:** Moving each ring aside by sines of its depth bends the tunnel, and the twist turns each ring by an angle that grows with its depth. The rings are drawn farthest first, brighter as they near.

### 46. Image Warp (`distort.cpp`)
- **Author:** The gallery's own, after Johan Gardhage's `distort.cpp`
- **Math Principle:** Each pixel shows the scene's pixel at a displaced place:
  $$(x', y') = (x + \Delta x(x, y, t), y + \Delta y(x, y, t)), \quad \text{fb}[y, x] = \text{src}[y', x']$$
- **Technique:** The displacement is a sum of moving sine waves, scaled by an amplitude. Four fields: waves along the axes and a diagonal, a flag's sway, a swirl about a swinging centre, and rows jittered and swayed more the farther they are from the middle; the scene is drawn once into a buffer of its own.

### 47. Procedural UV Deformations (`uvmapgen.h` / Inigo Quilez)
- **Author:** The gallery's own, after the deformations of Pierre-Jean Turpeau's `uvmapgen.h` (oldskewlish), after Iñigo Quílez
- **Math Principle:** A pixel's place $p = (x, y)$, in units of 100 pixels from the middle, with $r = |p|$ and $a$ its angle, is turned into texture coordinates:
  - Planes: $u = 16 x / |y|, v = 16 / |y|$
  - Swirl tunnel: $u = 23.8 / (r + 0.16 \cos 6a), v = 64a / \pi$, the angle bent by $0.15 \sin(8r - 2t)$
  - Waves: $u = 32a / \pi, v = 32\,(r + r \sin(10r - 4t))$
  - Barrel: $(u, v) = 32\,(x(1 + 0.32 y^2), y(1 + 0.42 x^2)) + 32$
- **Technique:** The pixel reads the 64×64 texture at $(u, v)$ plus a scroll that grows with the time, wrapping, so one formula makes a floor, a tunnel or a warp. A fog scales the texel's place in its bank of 64 entries, dark to bright, toward the horizon, the tunnel's far end or the tube's edge.

### 48. Text-Mode Scrollers (`SCR_TXT2.PAS`, `SCR_HUGE.PAS`, `SCR_SMTH.PAS`, `SCR_TXT1.PAS`, `SCROLL.PAS`, `SCROLL2.PAS`, `BIGSCROL.PAS`, `CHARTEST.PAS`, `SMTSCR.PAS` & `SCRBUMP.PAS`)
- **Author:** Bas van Gaalen (1994–1995; `SCR_SMTH.PAS` and `SMTSCR.PAS` with Sven van Heel)
- **Math Principle:** Scrolling in character cells, with the VGA's registers doing what text mode cannot:
  - Redefined-glyph sine (`SCR_TXT1`): characters 128–135 become dashes on glyph rows 0–7, so a font pixel lands on its exact scanline: $s(x) = 250 + 75 \sin\left(\frac{4\pi (x - t)}{255}\right)$, cell row $\lfloor s / 8 \rfloor + y$, character $128 + (s \bmod 8)$
  - Hardware smooth scroll (`SCR_SMTH`): pel panning $p = 3t \bmod 8$ moves the band pixel by pixel, a line-compare split after scanline 256 keeps the caption still, the CRTC shows 79 columns to hide the incoming one, and horizontal blanking run into the next line hides columns 0–1
  - Raster bars (`TXTSCR2`): DAC entry 59 rewritten in each horizontal retrace, $\text{DAC}_{59}(y) = (k \mathbin{\&} 35,\ 0,\ k \mathbin{\&} 10)$, $k = 201 - y$ on scanlines 1–200 and $k = 1$ on the rest
- **Technique:** Text mode has only character cells, so these scrollers move characters a cell at a time and get finer movement from the VGA: characters redefined as dashes on each glyph row, pel panning between cells, a line-compare split for a still caption, and a palette entry rewritten on every scanline.
- **Programs:** <kbd>Space</kbd> cycles nine scrollers, a source each: `SCR_TXT2`, a font drawn in TheDraw in coloured half-block cells (<kbd>C</kbd>: `TXTSCR2`'s raster bars); `SCR_HUGE`, the 8x16 ROM font in blocks of 4×3 cells, a cell a retrace; `SCR_SMTH`, the 8x16 font a cell a pixel, scrolled smoothly by pel panning above a split; `SCR_TXT1`, a sine scroller of redefined dashes; `SCROLL`, a C64-style font of block characters, two cells a font column, and on <kbd>T</kbd> `SCROLL2`, one cell; `BIGSCROL`, the 8x16 font in blocks of 5×3 grey cells; `CHARTEST`, “one of the very firsts”, the 8x8 font in white blocks; `SMTSCR`, a band of the 8x8 font scrolled by pel panning above a split; and `SCRBUMP`, a sine scroll of two-pixel dashes in eight redefined characters.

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
- **Technique:** Each program turns a solid's corners, projects them and fills its faces, sorted far to near or only those turned to the viewer. From program to program a face's colour comes from its number, its depth, the cosine between its normal and the light, such a colour at each corner blended across the face (Gouraud), or the normal blended across it and lit at each pixel (Phong).
- **Programs:** <kbd>Space</kbd> cycles fourteen programs, a source each: Bas's `3DCUBE`, a cube's three nearest faces filled and erased by filling them again in black; `3DCUBESH`, those faces shaded by depth; `3DHEXASH`, a hexagonal solid swinging past the screen's edges on a clipping fill; `3DHOLESH`, an open solid over rings, every face filled far to near; `3DL4A`, the letters L4A as flat polygons; `3D_13H`, nine objects of depth-shaded faces (<kbd>M</kbd>: the next object); `3D_LINE`, hidden lines (<kbd>M</kbd>: the next object); Jeroen Bouwens's `3D_TMAP1`, a cube Gouraud-shaded by depth; Gardhage's `hiddenlinecube.cpp`, a wireframe cube without its back faces; `flatcube.cpp`, each face a colour of its own; `flatshadedcube.cpp`, each face lit by its normal; `gouraudcube.cpp`, lit at its corners and blended; `phongcube.cpp`, lit at each pixel; and Abrash's `DEMO1`, a ball of 72 faces lit by an ambient light and three spotlights (<kbd>0</kbd>, <kbd>1</kbd>, <kbd>2</kbd>, <kbd>B</kbd>).

### 50. Particles (`particles.cpp` & `particle`)
- **Author:** Johan Gardhage & Pierre-Jean Turpeau
- **Math Principle:** Particles integrated a frame at a time, $\vec v \mathrel{+}= \vec a\,\Delta t$, $\vec p \mathrel{+}= \vec v\,\Delta t$:
  - Explosions (`particles.cpp`): 6000 particles from one point under gravity, $v_y \mathrel{+}= 0.13$; at an edge the speed across it turns back at half, the speed along it keeps a quarter; the screen is then the mean of the 4 pixels about each, less 3, so the trails glow and fade
  - Fountains (`particle`): each particle has its mass and a life spent at a death rate; a cone of ±22.5° emits $\lceil \Delta t \cdot rate \rceil$ a frame, drawn as a radial brush added in, or by the life it has left: a disc of radius $m \cdot \frac{life}{255}$, or a disc added in that brightness
- **Technique:** A particle is a place and a speed stepped under one acceleration; the glow comes from the drawing, a blur that spreads and dims the trails, or brushes added into the screen.
- **Programs:** <kbd>Space</kbd> cycles two programs, a source each: Gardhage's `particles.cpp`, explosions of 6000 dots falling and bouncing on a blurred screen; and Turpeau's `particle`, an emitter sending particles up a cone, in a flow or a wind (<kbd>M</kbd>), drawn three ways (<kbd>D</kbd>).

### 51. Raycast Tunnel (`raycast-tunnel`)
- **Author:** Pierre-Jean Turpeau, after BlackAxe / KoLOr's free-direction tunnel
- **Math Principle:** A ray $\vec o + t\vec d$ from a camera wandering inside a cylinder meets $x^2 + y^2 = r^2$ at the smaller root of $t^2(d_x^2 + d_y^2) + 2t(o_x d_x + o_y d_y) + o_x^2 + o_y^2 - r^2 = 0$ (the camera being inside, a negative one: the wall behind it); the texture is read at $u = 0.15|z|$ along the tunnel and $v = 256|\theta|/\pi$ round it. The camera turns by pitch, yaw and roll ($R_y R_x R_z$), its rays normalised by the fast inverse square root
- **Technique:** A ray cast a pixel finds the wall where the camera looks, so the camera can turn any way. <kbd>Space</kbd> switches between the sample's two algorithms: rays cast on an 8x8 grid with $u$ and $v$ interpolated between them in 16.16 fixed point, down each cell's sides and then along each row, or a ray a pixel.

### 52. Chaos Zoom (`chaoszm`)
- **Author:** Pierre-Jean Turpeau; the feedback zoom is the gallery's own
- **Math Principle:** Feedback: each frame every pixel takes the one it turns to under $R(\pi + 0.1 \sin 0.6t \cos 0.9t)$ scaled by $s = 0.98 + 0.02 \sin 0.75t + 0.01 \cos 1.5t$ about the middle, read in place, so what was drawn spirals and streams; 4x4 noise from the next of 64 colour segments feeds the middle, over a cosine palette $c = 255(a + b \cos 2\pi(f t + \varphi))$
- **Technique:** Each frame the screen is redrawn from itself, turned and scaled about the middle, while new colour is fed in; as the scale is mostly below 1 each pixel reads from nearer the middle, so the colour streams outward. In `chaoszm` the half turn flips the picture every frame, and the small swing about it makes the spiral.
- **Programs:** <kbd>Space</kbd> cycles two zooms, a source each: Turpeau's `chaoszm`, noise fed in at the middle under a half turn (<kbd>P</kbd>: the other palette); and the gallery's own, a word stamped each step streaming outward in blurred, fading trails.

### 53. Palette Fades (`PALTEST.PAS`, `XFADE.PAS`, `COPPER7.PAS` & `fade.cpp`)
- **Author:** Bas van Gaalen (1994–1995) & Johan Gardhage
- **Math Principle:** The pixels stay where they are; only the DAC's colours move:
  - Fades (`PALTEST`, through Bas's palette unit): 64 retraces from one palette to another, each component $c \cdot k / 64$ up from black, $c + (63 - c) \cdot k / 64$ to white and $c_1 + (c_0 - c_1) \cdot k / 64$ between two, $k$ counting the steps; cycling turns the entries round by one a retrace
  - Cross-fade (`XFADE`): each line of text drawn in entry $a$ over the line before, kept in entry $b$, their shared pixels in $a + b$; $a$ rises to green as $b$ falls, so the shared pixels hold their colour
  - Copper fade-in (`COPPER7`): DAC entry 1, the text's colour, rewritten each text row from a table of 20 colours whose first byte rises by one a retrace as every byte moves on one place, so the brightness runs down the rows
  - Fade (`fade.cpp`): each component $c \cdot s / 500$ in and $c \cdot (500 - s) / 500$ out, the step $s$ moving on 200 a second
- **Technique:** A fade rewrites the palette, not the picture, so 256 colours change the whole screen at once. A cross-fade or a fade-in row by row draws the picture's parts in entries of their own, so that changing those entries changes only those parts.
- **Programs:** <kbd>Space</kbd> cycles four programs, a source each: Bas's `PALTEST`, BOTS.PCX faded up, to blues that cycle, to white and back down; `XFADE`, lines of text cross-faded in three entries; `COPPER7`, lines of text faded in row by row by one entry rewritten at each text row; and Gardhage's `fade.cpp`, BOTS.PCX faded in and out.

### 54. Picture Scale & Mirror (`SCALE.PAS`, `EFFECT3.PAS` & `EFFECT5.PAS`)
- **Author:** Bas van Gaalen (1994–1995)
- **Math Principle:** A picture drawn by nearest pixels into any rectangle $(x_1, y_1)$–$(x_2, y_2)$: column $i$ of the rectangle shows the picture's column $\operatorname{round}(i \cdot w / \Delta x)$, $\Delta x = |x_2 - x_1| + 1$, and so for rows; a rectangle given right to left, or bottom to top, mirrors it. Turbo Pascal works the ratios out in its six-byte Reals, whose 40 bits decide on which side of a half a product falls
  - `SCALE`: BOTS.PCX bounced as a 101-pixel square and squashed against the walls and the floor; two copies turned about the vertical and the horizontal axis, $\cos$ of the turn their size; a zoom from the corner to 599x201 pixels, clipped; four mirrored quarters; and random rectangles, mirrored as their corners fall
  - `EFFECT3`: the 102x32 logo blown up a screen pixel a retrace, each of its pixels an $n \times n$ block, $n = 1 \ldots 19$
  - `EFFECT5`: the logo scaled from 2x1 to 200x100 pixels, a size a retrace, its ratios worked out on the 80x87, whose Round takes halves to even
- **Technique:** Each pixel of the rectangle reads the picture at its own coordinates times the picture's size over the rectangle's, rounded; walking the rectangle from the other corner mirrors the picture, and a size that turns negative, as a cosine does, turns it over.
- **Programs:** <kbd>Space</kbd> cycles three programs, a source each: Bas's `SCALE`, BOTS.PCX bounced, turned, zoomed, mirrored and drawn into random rectangles; `EFFECT3`, the logo zoomed by whole pixel sizes; and `EFFECT5`, the logo scaled by a step a pixel.

### 55. Mode-7 Floor (`floor`)
- **Author:** Pierre-Jean Turpeau
- **Math Principle:** A floor plane drawn a row at a time below a 40-row sky: row $y$ is at distance $d = 100h / (y - 40 + 1)$ for a camera $h$ high, and its texture coordinates step along it by $d$ times the camera's turned direction, $(u, v) = d (\sin\theta, \cos\theta) + c$; the fog is in the palette, 16 copies of the texture's 16 colours, each darker, the row's copy $15 (1 - \frac{y - 40}{159})^3$
- **Technique:** Each screen row below the horizon is one distance on the plane, so a row is a straight walk across the texture, in 16.16 fixed point, from the view's left edge to its right, and the fog needs only the row's copy of the palette. The camera circles, bobs and turns on sines of the time.

### 56. Layered Checkerboards (`checkbrd`)
- **Author:** Pierre-Jean Turpeau
- **Math Principle:** Four checkerboards in parallax, each half the size and speed of the one in front; a pixel takes the colour of the nearest board whose square there is odd, $c = 1 + \min\{k : \lfloor (x + 2^{-k}p) / s_k \rfloor + \lfloor (y + 2^{-k}q) / s_k \rfloor \text{ odd}\}$, $s_k = 120 \cdot 2^{-k}$; then each row pushed sideways by a sine; then four checkers rotozoomed together from the top-left corner, each 1.5 times the zoom of the one before
- **Technique:** The smaller, slower boards look farther away, and the first board lit at a pixel hides the ones behind it. <kbd>Space</kbd> moves through the sample's three modes: the boards, the boards with each row pushed sideways by a sine, and four checker layers rotozoomed together.

### 57. Mask (`maskdemo.cpp`)
- **Author:** Johan Gardhage
- **Math Principle:** A mask of 976 vertices and 1612 triangles from an OBJ file, turned on three axes, projected and drawn far to near, the faces that turn away culled, in RETRO's pipeline:
  - Shading: each of the texture's 32 colours lit 128 ways, $I = 0.83\,(0.9\,c\cos\theta + 0.7\cos^{150} 2\theta)$, the highlight only for $\theta < \pi/4$, $\theta = \frac{127 - s}{128} \cdot \frac{\pi}{2}$; a median cut of the colour cube picks the 256 colours nearest all 4096, so a shade table gives each texel and shade its colour. Flat shading lights a face by its normal, Gouraud each corner by its own, interpolated
  - Environment maps: each corner looks up a 256×256 map where its normal faces, $(e, w) = c + c_i \cdot (n'_x, n'_y) / |n|$; a small Phong map shades the texture, or a metal or a Phong map is the picture, in its own palette
  - Bump map: a pixel looks up the map at $(e, w)$ moved by the bump map's slopes across and down, held to the map
- **Technique:** A shade table makes a shaded texel one lookup, and an environment map is read where each corner's turned normal points, stepped across the face. The program's keys, which it lists on the screen until <kbd>H</kbd>, switch between dots, a wireframe, the texture shaded flat, Gouraud or by the small Phong map, the metal and Phong maps, and the bump map.

### 58. Dwitter One-Liners (`dwitter`, after dwitter.net)
- **Author:** Pierre-Jean Turpeau, after the dweets' authors
- **Math Principle:** Size-coding: a dweet is a demo of at most 140 characters of JavaScript, its `u(t)` called each frame with the time in seconds, drawing through `fillRect` on a canvas with the shortcuts $C = \cos$, $S = \sin$, $T = \tan$ and $R$ for a colour. Turpeau's sample turns 27 into C on a canvas 1920 wide, or as wide as the dweet sets it, scaled to 320 pixels across, a rectangle under a pixel both ways drawn as a pixel, its variables floats that keep their values from frame to frame
- **Technique:** A dweet draws its frame from the time, and from the few globals it keeps from frame to frame: its loops often walk a grid or a curve with one counter, sines and cosines place and size the rectangles, and a division by a depth is the whole perspective.
- **Programs:** <kbd>Space</kbd> cycles the 27 dweets, `u26` first and then `u00` to `u25`, a source each, each starting at $t = 0$ as it is shown. The credits are the sample's and dwitter.net's: `u26` is d/11886 by katkip (a remix of d/11885); `u01` is d/15798 by smtsjhr; `u02` is d/9427 by katkip (a remix of d/9426); `u03` is d/1494 by Renaud___; `u04` is credited to smtsjhr; `u06` is credited to katkip; `u10` is d/135 by icecuber; `u18` is d/113 by icecuber; `u22` is d/2556 by cantelope (a remix of d/2554); `u23` is d/193 by lionleaf (a remix of d/192); `u24` is d/7275 by lionleaf (a remix of d/7272); `u25` is d/1978 by recursive (a remix of d/1976); the sample names no author for the others. dwitter.net states no licence for its dweets (see THIRD_PARTY_NOTICES).

### 59. Dragonball (`BALL.PAS`)
- **Author:** Daniel Vollmer, Fusion (1996), after the dragonball in Kefrens' *Desert Dreams*; its fixed-point routines after Tigerturtle (Christian Schmidt)
- **Math Principle:** 1024 spikes from random points, each with an outer end on the unit sphere and an inner end at 2/3, the ones drawn turned by one angle about the three axes and projected in 16.16 fixed point:
  $$\mathbf{p}' = R_z(a)\,R_y(a)\,R_x(a)\,\mathbf{p}, \qquad (x, y) = (159, 99) + \frac{\mathrm{dist}\,(p'_x, p'_y)}{p'_z + 30}$$
  A spike whose outer end is farther than the disc's centre adds 2 to each pixel it crosses, so over the disc it shows lighter, as through glass; a nearer one is drawn over it.
- **Technique:** The disc is not turned: it is a circle filled each pass, and the far spikes, added into its pixels instead of drawn over them, show through it. For 379 passes the ball grows and comes nearer; then the keys draw more or fewer spikes and bring the ball nearer or take it farther.

### 60. Star Wars Scroller (`STARWAR2.PAS`)
- **Author:** Bjarke Viksoe (1994); font by SLIDE
- **Math Principle:** A text crawl going away from the viewer, each of 101 screen lines a row of a ring of text scaled across. Line $i$, on screen row $90 + i$, spans the pixels from $104 - i$ to $215 + i$ and shows the ring's row and columns
  $$r_i = s + i + \sum_{k \le i} p_k \bmod 190, \qquad x_{\text{src}} = \mathrm{round}\!\left(\frac{319\,(x - 104 + i)}{111 + 2i}\right),$$
  the $p_k$ a table of 0, 1 and 2 that thins the rows out toward the top, its colours from the copy of the font's palette $(\lfloor i/4 \rfloor + 1)/32$ as bright.
- **Technique:** The lines widen toward the viewer and skip more rows of the text toward the top, so the plane seems to lie back, and it darkens toward the top through 32 copies of the font's 8 colours. Each pass the scroll goes on a row and the ring takes in the next row of the text.

### 61. Rubber Vector (`RUBBER2.PAS`)
- **Author:** Bjarke Viksoe (1994)
- **Math Principle:** A turning cube drawn each pass into a frame of 160x100, one of a ring of 101; the window's row 0, on screen row 50, shows row 0 of this pass's frame and its row $y$ row $y$ of the frame drawn $101 - y$ passes before, so from row 2 down each row shows the cube a pass later than the one above it, and it wobbles like jelly. At pass $n + 1$ the corners turn about $z$, $x$ and $y$ by $2n$, $-2n$ and $n$ of 1024 a turn and project as
  $$(x, y) = \left(80 + \frac{256\,x'}{z' + 800},\; 50 + \frac{256\,y'}{z' + 800}\right),$$
  and a face facing the viewer fills its rows with colours rising from $1 + \lfloor A/70 \rfloor$ one a pixel, $A = (p_1 - p_2) \times (p_3 - p_2)$ of its first three corners, in a palette of green ramps.
- **Technique:** The ring of frames is a delay line: each row shows the cube a pass later than the row above it, so its motion travels down the screen. A face's light is about its area on the screen, larger the more it turns to the viewer.

### 62. Snow (the gallery's own)
- **Author:** The gallery's own, written from Secret's description of his snow (`snow.txt`, which has no code)
- **Math Principle:** A cellular automaton on the screen's pixels: each of 70 steps a second, $n$ flakes are planted at random places of the top row where it is free; then the rows are walked from the second from the bottom up, each the other way from the one below it, and each flake moves a row down, to the left or the right below it, chosen at random, else to the other side, else straight down, else it stays. A pixel is free when it holds neither a flake nor the scene, so the snow lies on the scene's shapes and on the ground in slopes of 45°.
- **Technique:** Walking the rows from the bottom up moves no flake twice in a step, and walking each row the other way from the one below keeps either side from gaining. The scene is one of three, drawn once: a word over hills, ledges and a funnel, or a village.

### 63. Line Art (the gallery's own)
- **Author:** The gallery's own, after an idea in Micky Handoko's Mathematical Art (Cyest Team, 1997) and Jou-Nan Chen's SVGA/VESA Graph Demo (1994), written anew from a description of what they show
- **Math Principle:** Figures of one-pixel lines, each drawn once in an entry of the band 1 to 255 by its place in the sweep, $c(i) = 1 + 255 i / N$; then the band turns an entry or so a retrace, so the colour streams along the lines. Six figures: two mirrored fans of 72 rays, a chord rosette $r = 60(1 + 0.45 \cos 5\varphi)(1 + 0.1 \sin 15\varphi)$ each point joined to itself turned 0.15 of a turn, a ribbon between two wavy ellipses, 48 roses $r = s (\sin 4\varphi + 0.1 \sin 20\varphi)$, each smaller and turned a little more, a ring of 17×5 tiles and eight string-art webs whose strings make parabolic envelopes.
- **Technique:** Colour cycling: no pixel is drawn again, and at every retrace each colour moves to the entry above it, so the colours run the way the lines were laid. Each theme's gradient ends on the colour it starts with, so the turning band has no seam.

### 64. Fractal Plasma (the gallery's own)
- **Author:** The gallery's own, after an idea in Jason Trowbridge's CPlasma (1995), written anew from a description of what it shows
- **Math Principle:** A polar plasma grown ring by ring. Four spokes along the axes come first, each a midpoint displacement from the centre's value to its rim point's, a midpoint the mean of its ends $\pm s d/2 - f d$ for its distance $d$. Then each step adds a ring half a pixel out, up to $R = 92$; each quarter of it runs between the spokes' values at $r$ and is halved while its gap $\delta$ is above $0.5/R$, and an empty pixel takes
  $$v = w\,(\bar v \pm s h/2 - f h) + (1 - w)(v_{\text{in}} \pm s k/2), \quad h = 2r \sin\frac{\delta}{4}, \quad w \in [0.5, 0.75],$$
  $\bar v$ the mean of the two brackets, $v_{\text{in}}$ the first filled pixel inward, $k$ pixels in.
- **Technique:** Halving each quarter until its samples lie under half a pixel apart leaves no holes, and a filled pixel keeps its value. Then the palette plays shows, a shift of one entry each tick: three ramps of 80 entries, black to red to yellow to white, slide in, are swept black, turn outward and inward, and a wheel of blue, red and green turns both ways; a strip at the left edge shows the palette.

### 65. Fonts of the DOS Era (the gallery's own)
- **Author:** The gallery's own, over the fonts neutrino has built in: the IBM PC BIOS's three (IBM's glyphs, from VileR's Ultimate Oldschool PC Font Pack), XLIB's nine (Themie Gouthas, 1992-1993), Jou-Nan Chen's 34 (1994), Cyest Graph's 61 (Prana's PC, 1997), GrafX's 24 (Stefan Goehler, 1996-1998), the SPX Library's seven (Scott D. Ramsay, 1993) and Pix2's one (Jonathan Nicolas, Ethan Brodsky, Jason Morriss and Yuri Kirsanov, 1997)
- **Math Principle:** A palette screen has no alpha, so coverage becomes a palette entry. Each text is drawn once in white on black, and the red of each pixel is how much the glyphs cover it, $a$ from 0 to 255; the pixel takes entry
  $$e = 32 + \operatorname{round}\!\left(\frac{31\,a}{255}\right)$$
  of a ramp of 32 entries from the background to the ink, and a pixel no glyph covers is left as it is. A bitmap font covers its pixels whole or not at all and shows in the ramp's last entry; GrafX's HYENA, whose pixels are greys, and its vector font LITTN2, antialiased, show its other entries at their edges.
- **Technique:** One font at a time: its library, its place among the 139 and its credit, every character it draws in the order of the PC's character table, going up and coming round when they do not fit, and a scroller in it whose ink turns round the hue wheel, the characters the font lacks left out. <kbd>Left</kbd> and <kbd>Right</kbd> step through the fonts, <kbd>Up</kbd> and <kbd>Down</kbd> to the first font of the library before or after, and <kbd>R</kbd> starts again at the first.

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
              surfaces, orbit, tunnel_texture); backdrops/, the pictures three effects work on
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
  a second), `window_320x240` (Johan Gardhage's RETRO library) or `mode_13h_framework` and
  `window_320x200` (Pierre-Jean Turpeau's frameworks). It gives the screen's size, its scanlines,
  the palette it starts with and how its DAC values show. A text-mode program is a
  `text_screen_effect` on its text mode.
- **`frame()`** is the program's work for one vertical retrace, on `screen()`: palette indices
  and a DAC. The base calls it as many times as the frame's time brings retraces, clearing the
  screen first when the program's framework did (`frame_start::clear`). **`keys(in)`** is called
  once a frame, before the retraces, with the keys the program read.
- **`time()`** counts the retraces; each family's clock is made from it (`screen/frame_time.hh`),
  so a program that read a timer reads the time its frames would have read.
- **Bas's programs that ran from start to end** are a `pascal_program` (`runtime/`): the program's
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
place of update and render. An effect made for a display's rate gives the rate
(`frame_rate{60}`) and does a frame's work in `frame()`, which the base calls that many times a
second. They share the gallery's helpers: `keys.hh` (held keys, `cycle`), `themes` (palettes
from gradients and curves), `pixels` (shading, rows, stamps of dots and of text masks, triangle spans), `spin`
(an orientation the arrows steer), `view3d` (perspective, the painter's order, normals and
culling), `surfaces` (shaded spheres, Blinn-Phong, floors, height maps) and `orbit`. The
pictures `water_reflection`, `pixelate` and `image_warp` work on are in `gallery/backdrops/`,
so their sources show only the technique. Their frames are the gallery's own, some pinned by
hashes in their cards' tests; their helpers and the backdrops have tests in `tests/lib/`.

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
- **Reading beside the sources:** `reference/denthor-asphyxia.txt` is Denthor's VGA trainer
  (Grant Smith of ASPHYXIA, parts 1 to 21): tutorials in Pascal on mode 13h graphics.
- **C++20 Engine:** The Neutrino Game Engine team.
- **Mathematical Foundations:** The `euler` mathematical library.
- **Ideas for the gallery's own effects:** Secret (Snow), Micky Handoko and Jou-Nan Chen (Line Art) and Jason Trowbridge (Fractal Plasma); those effects are written anew and use none of their code.
- **Fonts of the DOS Era:** the fonts are their authors', built into onyx_font byte for byte with the credits its README gives: IBM and VileR, Themie Gouthas, Jou-Nan Chen, Prana's PC, Stefan Goehler, Scott D. Ramsay, and Jonathan Nicolas, Ethan Brodsky, Jason Morriss and Yuri Kirsanov.
