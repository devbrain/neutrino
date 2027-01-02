---
sidebar_position: 4
title: "Part 4: Offscreen Render Textures"
description: Draw a picture once into a target texture and use it many times — a drone drawn six times, turned and tinted, and a minimap drawn small — and give each texture a restorer, so a GPU reset brings it back.
---

# Part 4: Offscreen Render Textures

A target texture is a picture the GPU draws into. You make it once, then draw it as often as you like: anywhere, scaled, turned and tinted. In this part you use two, one for each job a texture does that a [layer](../../concepts/drawing/layers.md) does not, and you give each one the thing every target texture needs: a way to draw it again.

| Picture | How it is made | How it is drawn |
|---|---|---|
| A drone, in six colours, one of them twice the size | drawn once, in white and greys, into a 32 × 32 texture | six `draw_texture` calls a frame, each with its own place, size, turn and tint |
| A minimap of the land | the land drawn once at a fifth of its size into a 128 × 72 texture; drawn again when the land changes | one `draw_texture` into a corner, then the moving blips over it |
| The sky, the hills and the ground | — | drawn every frame, straight onto the screen |

The full source is `tutorials/drawing/04_render_textures.cc`. Everything it uses is described under [Textures](../../concepts/drawing/pictures-and-textures.md#textures) on the Pictures and textures concept page.

---

## The theory

### A texture the GPU draws into

A texture is an image the GPU keeps in its own memory. Most textures are filled from an image you load. A **target** texture is filled by drawing: while it is bound, every draw call lands in it instead of on the screen. Once drawn, it is a picture like any other. One `draw_texture` call puts it anywhere, stretched to any size, turned about its centre, and tinted.

That makes two jobs cheap:

- **A picture used many times.** Draw it once, then copy it: each copy is one textured rectangle, however many calls the picture took to draw.
- **A small picture of something big.** A minimap draws the whole level, scaled down. Drawing it once into a small texture, and again only when the level changes, leaves one copy a frame.

### A texture, a layer or a canvas

A [layer](../../concepts/drawing/layers.md) is a texture too, but one the engine owns: it is as big as the screen (or the size you give it), it belongs to one scene, and the scene's compositor draws it in place. An on-demand layer keeps its picture between frames and tells you when to draw it again.

A [canvas](../../concepts/drawing/canvas.md) (`rgba_canvas`, `indexed_canvas`) is a picture whose pixels are on the CPU. The program sets them itself, with the canvas's own calls or with the painter's shapes inside `WITH_TARGET(canvas)`, and they stay until it changes them; `present()` shows the canvas on the GPU target bound then. An indexed canvas holds palette entries, so a change to its palette recolours what is drawn without drawing it again. So:

| You want | Use |
|---|---|
| a backdrop that fills the screen, drawn once | an on-demand layer (part 6) |
| a picture drawn many times, at different places, sizes, turns or tints | a target texture |
| a small picture to draw in a corner, such as a minimap | a target texture |
| a picture shared by several scenes | a target texture |
| pixels the program sets one by one, or colours changed through a palette | a canvas |

This program draws its backdrop every frame: a sky, 200 stars, two rows of hills and the ground strip are cheap, and part 6 shows how to keep them in a layer.

### What a reset takes away

The GPU can lose what a target texture holds. A driver update, a laptop switching graphics cards, Android sending the app to the background: SDL reports a *device reset* (or a *render-targets reset*), and every target texture is empty. Nothing records what was drawn into it, so only its owner knows how to draw it again.

That is what `on_lost` is for. You give each target texture a **restorer**, a function that draws it again. After a reset the engine makes the texture again, empty, behind the same `texture` object, and calls the restorer with it. A target texture without a restorer ends the application at a reset, with a message naming it and the line that made it: drawing garbage would be worse.

A restorer draws from the state the program has **now**. Press Space and the land changes; the minimap is drawn again from the new land. If a reset comes after that, the restorer must bring back the new land, not the land the program started with. So the restorer is the same function the program uses to draw the texture, reading the same data.

---

## The mechanics

### Step 1: Making a target texture

```cpp
m_drone = neutrino::texture::create(neutrino::dim{drone_size, drone_size},
                                    neutrino::texture_access::target);
```

`texture::create` returns `std::optional<texture>`: empty when the driver cannot make it (no render-target support, or no memory). The program keeps it as an optional and draws nothing from it if it is empty.

A new target texture's pixels are undefined. `compose()` clears it before you draw.

### Step 2: Drawing into it with `compose()`

```cpp
m_drone->compose(draw_drone);
```

`compose(fn)` binds the texture, clears it to transparent, runs `fn`, and binds the previous target again, also when `fn` throws. Inside, coordinates are the texture's own pixels: (0, 0) is its top-left. The drone is drawn in white and greys, with a black eye:

```cpp
void draw_drone() {
    const color arm{150, 150, 150, 255};
    constexpr int c = drone_size / 2;
    neutrino::draw_line(point{6, 6}, point{25, 25}, arm);
    neutrino::draw_line(point{25, 6}, point{6, 25}, arm);
    for (const point rotor : {point{6, 6}, point{25, 6}, point{6, 25}, point{25, 25}}) {
        neutrino::draw_circle(circle{rotor, 5}, neutrino::colors::white);
    }
    neutrino::draw_circle_fill(circle{point{c, c}, 7}, neutrino::colors::white);
    neutrino::draw_circle(circle{point{c, c}, 7}, arm);
    neutrino::draw_circle_fill(circle{point{c, c - 3}, 2}, neutrino::colors::black);
}
```

A tint multiplies each pixel's colour, so white takes the tint's colour, grey a darker shade of it, and black stays black. The eye shows which way a drone faces when it turns.

### Step 3: Saying how to draw it again

```cpp
m_drone->on_lost([](neutrino::texture& t) { t.compose(draw_drone); });
```

The restorer gets the texture, made again and empty, and draws it the way Step 2 did. The drone never changes, so its restorer needs nothing else.

### Step 4: One picture, many copies

Each drone flies around an ellipse, described by a `flight`: its centre and radii, how fast it goes round, how fast it turns, its size and its tint. Every frame draws the one texture once per drone:

```cpp
for (const flight& f : flights) {
    const render_pos at = position_of(f);
    const render_rect place{at.x - f.size / 2.0f, at.y - f.size / 2.0f, f.size, f.size};
    neutrino::draw_texture(*m_drone, place,
                           {.rotation_degrees = std::fmod(m_time * f.spin, 360.0f), .tint = f.tint});
}
```

`draw_texture` stretches the texture over `place`, so the sixth drone, 64 pixels wide, is the 32-pixel picture at twice its size. The texture is nearest-filtered, so it stays crisp: each pixel becomes a 2 × 2 block. `rotation_degrees` turns the copy clockwise about the centre of `place`; `tint` colours this copy only.

### Step 5: A minimap

The minimap's texture is the screen at a fifth of its size, 128 × 72. It is drawn by the function that draws the screen's land, given a scale:

```cpp
void bake_minimap(neutrino::texture& t) const {
    t.compose([this] {
        draw_land(m_land, minimap_scale);
        neutrino::draw_rect(rect{0, 0, minimap_size.width, minimap_size.height},
                            color{200, 210, 230, 255});
    });
}
```

The program calls it in three places: in `on_enter()`, when the scene starts; in `fixed_update()`, when Space makes new land; and, through `on_lost`, as the restorer the engine calls after a reset. Each call is behind `if (m_minimap)`, because the texture may not have been made:

```cpp
// 2. The minimap: drawn again when the land changes, or the GPU loses it. The
//    restorer draws the land the program has when the reset comes.
m_minimap = neutrino::texture::create(minimap_size, neutrino::texture_access::target);
if (m_minimap) {
    bake_minimap(*m_minimap);
    m_minimap->on_lost([this](neutrino::texture& t) { bake_minimap(t); });
}
// ...
if (in.pressed(neutrino::key::space)) {
    m_land = make_land(++m_seed);
    if (m_minimap) {
        bake_minimap(*m_minimap);
    }
}
```

Each time it draws `m_land` as it is then: that is what makes the restorer bring back the land you see, whichever it is.

Every frame, the texture is drawn into its corner and the blips over it. The blips move, so they are not part of the texture:

```cpp
/// The baked minimap in its corner, then the blips, drawn every frame over it.
void draw_minimap() const {
    if (!m_minimap) {
        return;
    }
    neutrino::draw_texture(*m_minimap, minimap_place);
    const auto on_minimap = [](render_pos p) {
        return render_pos{static_cast <float>(minimap_place.x) + p.x / minimap_scale,
                          static_cast <float>(minimap_place.y) + p.y / minimap_scale};
    };
    for (const flight& f : flights) {
        neutrino::draw_circle_fill(on_minimap(position_of(f)), 1.5f, f.tint);
    }
    neutrino::draw_circle_fill(on_minimap(m_ship), 2.0f, neutrino::colors::lime_green);
}
```

`minimap_place` is as big as the texture, so the minimap is drawn 1:1. `on_minimap` takes a position on the screen to the same place on the minimap: divided by `minimap_scale`, 5, and moved to the minimap's corner.

---

## The engine side

- **What `compose()` does.** It binds the texture, clears it (to transparent by default; `std::nullopt` keeps what is there), runs your function, and binds the previous target again. Bindings nest. `bind()` does the same for drawing that spans several calls, and `WITH_TARGET(tex[, clear]) { … }` for a block.
- **The painter state inside `compose()` is the caller's.** A colour set while drawing into the texture stays set afterwards, unless the drawing uses `scoped_state()`.
- **A target texture is premultiplied.** Blended drawing into a transparent target leaves colour already multiplied by alpha, so the texture says so (`alpha_mode()`), and `draw_texture` picks the blend form that draws it correctly. A tint works on it like on any texture.
- **After a reset,** the engine makes every texture again behind the same object, then calls each restorer with its texture. Restorers run outside every scene, with a painter state of their own: the defaults (opaque black, `blend`, no clip, solid lines, no camera). What a restorer sets stays with it.
- **Without a restorer,** a target texture is lost at a reset, and a lost texture ends the application, naming each texture and where it was made. `application_config::texture_loss` chooses what a reset costs: `producers` (the default: restore from restorers and producers), `cpu_images`, or `abend` (any reset ends the application).
- **Layers and scenes' pictures** are the engine's own textures: it restores them itself, and an on-demand layer's `needs_redraw()` says when to draw it again.

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 4
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 4` opens this part at once, and Escape goes back to the launcher's cards.

| Key | Action |
|---|---|
| Arrows or WASD | Move the ship |
| Space | New land: the screen and the minimap change together |
| Escape | Back to the cards |

You see a night sky over two rows of hills and a landing strip, a green ship, and six drones circling and turning, each its own colour; the orange one is twice the size. In the top-right corner is the minimap: the hills and the strip at a fifth of their size, a blip for each drone in its colour, and a green one for the ship.

---

## Summary

- A target texture is a picture you draw once with `compose()` and use with `draw_texture()`: many copies, each placed, sized, turned and tinted its own way, or a small picture of something big.
- A backdrop that fills the screen is a layer's job (part 6), not a texture's.
- Every target texture gets a restorer with `on_lost`: the function that draws it, reading the program's current state. The engine calls it after a reset; without one, a reset ends the application.

Continue to **[Part 5: Colors](./05-colors.md)** to mix, fade and brighten the colours you draw with.
