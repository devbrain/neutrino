---
sidebar_position: 1
title: "A starfield"
description: The smallest whole Simplex program — one class and SIMPLEX_MAIN, stars set up in on_create, moved and drawn in perspective in on_update on a screen cleared every frame.
---

# Part 1: A starfield

Stars fly out of the middle of the screen towards the viewer, the near ones faster: the
starfield every DOS intro and screen saver had. It is the smallest whole Simplex program, and
it shows the parts every one of them has:

1. **One class and `SIMPLEX_MAIN`:** the program is a class derived from
   `simplex::application`, started by one line.
2. **`on_create()`:** the stars are set up once, when the screen's size is known.
3. **`on_update(dt, input)`:** once a frame, the stars move by the time that has passed, and the
   screen is cleared and drawn again.

The full source is `tutorials/simplex/01_stars/starfield.cc`. The reference for everything here
is the [Simplex](../../concepts/simplex.md) concept page.

---

## Step 1: One class, one line to start it

The program includes the entry point, the application, the engine's random numbers and euler's
vectors:

```cpp
#include <neutrino/simplex/entry_point.hh>
#include <neutrino/simplex/application.hh>
#include <neutrino/random.hh>
#include <euler/vector/vector.hh>

using namespace neutrino;
```

The `using namespace` lets the program write the engine's names without `neutrino::`:
`simplex::application`, `random::between`, `colors::red`.

`<neutrino/simplex/entry_point.hh>` belongs in exactly one source file: the one with
`SIMPLEX_MAIN`, which gives the program its `main()`. The last line of the file starts the
program:

```cpp
SIMPLEX_MAIN(starfield, 640, 480, "Stars...", 1.0);
```

`SIMPLEX_MAIN` default-constructs `starfield`, then gives it a 640 × 480 screen, the title
"Stars..." and a scale of 1, so the window opens at 640 × 480 window points. Nothing says how
many colours, so the screen has 256, with the VGA palette.

The class derives from `simplex::application` and overrides its callbacks:

```cpp
class starfield : public simplex::application {
    public:
        starfield()
            : m_stars(250) {
        }
```

---

## Step 2: The stars

A star is a point in front of the viewer, who sits at the origin looking along z, and a speed
of its own:

```cpp
struct star {
    euler::vec3 <float> pos;
    float speed_scale = 1.0f;
};
```

The class keeps 250 of them:

```cpp
std::vector <star> m_stars;
```

`reinit_star()` puts a star somewhere in front of the viewer, around the line of sight: as wide
and as high as the screen, and, at the start, at any depth from 100 to 1000. A star that comes
back later comes back at the far end, 1000:

```cpp
// A star somewhere in front of the camera, around the line of sight. At the start it
// can be at any depth; one that flew past or off the screen comes back at the far end.
void reinit_star(star& s, bool random_z) const {
    const auto [w, h] = canvas_size();
    const float half_w = static_cast <float>(w) / 2.0f;
    const float half_h = static_cast <float>(h) / 2.0f;
    const float rx = random::between(-half_w, half_w);
    const float ry = random::between(-half_h, half_h);
    const float rz = random_z ? random::between(100.0f, 1000.0f) : 1000.0f;

    s.pos = {rx, ry, rz};
    s.speed_scale = random::between(0.8f, 1.2f);
}
```

`canvas_size()` is the screen's size, as `SIMPLEX_MAIN` set it. `random::between(min, max)`
gives a float from `min` up to, not including, `max`, from a generator seeded anew each run,
so every run shows another sky.

---

## Step 3: `on_create()`

The stars are set up in `on_create()`, which runs once, before the first frame:

```cpp
bool on_create() override {
    for (auto& s : m_stars) {
        reinit_star(s, true);
    }
    return true;
}
```

It could not be done in the constructor. `SIMPLEX_MAIN` sets the screen's size after the
constructor has run, so there `canvas_size()` is still `{0, 0}`. From `on_create()` on, the
screen is there and has its size. Returning `false` would end the program before it starts.

---

## Step 4: `on_update()`

`on_update(dt, input)` runs once a frame. `input` is the frame's input snapshot; a key's
`pressed` is true in the one frame the key went down. Escape ends the program, because
`on_update()` returns `false`:

```cpp
if (input.key(neutrino::key::escape).pressed) {
    return false;
}
```

Then the screen is cleared:

```cpp
const auto [w, h] = canvas_size();
// The screen persists between frames: clear it, or the stars leave trails.
clear();
```

A Simplex screen keeps its pixels from frame to frame. A program that draws its whole picture
every frame, as this one does, starts with `clear()`: palette entry 0, black in the VGA
palette.

### Moving the stars

Each star comes nearer by 20 units a second, times its own speed:

```cpp
for (auto& s : m_stars) {
    s.pos.z() -= 20.0f*s.speed_scale*dt;
}
```

`dt` is the seconds since the previous frame, as measured, so the stars move at the same speed
whatever the frame rate.

### Drawing them in perspective

A star at depth z shows at `focal_length / z` times its distance from the line of sight, from
the middle of the screen. As z gets smaller, the star moves out from the middle, faster and
faster:

```cpp
// Perspective divide: screen = center + (world * focal) / z
const float inv_z = focal_length / s.pos.z();
const float x = center_x + s.pos.x() * inv_z;
const float y = center_y + s.pos.y() * inv_z;
```

With `focal_length` 400, a star at depth 400 shows at its own distance from the middle; at
depth 1000, at two fifths of it. A star almost at the viewer would divide by nearly zero, so it
goes back to the far end before that, and so does one that has left the screen. The others are
drawn, a pixel each:

```cpp
if (std::abs(s.pos.z()) < 1) {
    reinit_star(s, false);
} else {
```

```cpp
if (x <= 0 || x >= static_cast <float>(w) || y <= 0 || y >= static_cast <float>(h)) {
    reinit_star(s, false);
} else {
    draw_point(static_cast <int>(x), static_cast <int>(y), colors::red);
}
```

`draw_point()` is the application's own: inside the class, the unqualified name draws on the
screen. The screen has 256 colours, so `colors::red` is stored as the VGA palette's nearest
entry. A palette entry, a number from 0 to 255, would be written as it is.

`on_update()` returns `true` to go on.

### `on_destroy()`

The program has nothing to release, so its `on_destroy()` is empty:

```cpp
void on_destroy() override {
}
```

It runs once, when the program ends. Left out, the default does the same.

---

## Build and run

```bash
cmake --build build --target simplex_starfield
./build/bin/simplex_starfield
```

A 640 × 480 window opens, black, with red stars streaming out of its middle. The window can be
resized: the screen keeps its 640 × 480 pixels and is shown scaled by a whole number, with black
bars around it.

| Key | Action |
|---|---|
| Escape | Quit |

---

## Things to try

- **Take out `clear()`.** Every star leaves a trail, because the screen keeps its pixels.
- **Light the stars by depth.** Pass `draw_point()` a palette entry in place of `colors::red`.
  Entries 16 to 31 of the VGA palette are a grey ramp from black to white: an entry from 16
  for a star at depth 1000 to 31 for one at the viewer makes the near stars brighter.
- **Make the near stars bigger.** Draw a star nearer than 200 with `draw_rect_fill(x, y, x + 2,
  y + 2, c)`: a 2 × 2 square, four pixels (the second corner's own column and row are not
  drawn).
- **Fly faster.** Keep the speed, 20, in a member, and change it while Up or Down is held:
  `input.held(key::up)`.
- **Steer.** Move `center_x` and `center_y` to `input.pointer().render`, the pointer's position
  in the screen's pixels, while `input.pointer().on_screen` is true.
- **The same sky every run.** Call `random::seed(42)` at the start of `on_create()`.
- **Bigger pixels.** Start with `SIMPLEX_MAIN(starfield, 320, 200, "Stars...", 3.0f)`: a
  320 × 200 screen in a 960 × 600 window. The stars need no change: they take their place from
  `canvas_size()`.

---

## Summary

- A Simplex program is one class derived from `simplex::application` and one `SIMPLEX_MAIN`
  line, which gives it its screen's size, its title and its scale.
- Those settings apply after the constructor: the screen's size is known from `on_create()` on.
- `on_update(dt, input)` runs once a frame with the seconds measured since the previous one;
  returning `false` ends the program.
- The screen keeps its pixels: `clear()` for a fresh frame.
- On the default 256-colour screen a `color` is stored as the palette's nearest entry.

Continue to **[Part 2: An oldschool intro](./02-intro.md)**, which makes the palette do the
work. Back to the **[Simplex track](./index.md)**.
