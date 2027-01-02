---
title: Planning a game's picture
description: How to decide, before writing draw calls, how a game's screen is built — its resolution, its scenes, its layers and which are drawn every frame, what goes through the camera, what is baked once, and where effects live — with a checklist and the reasoning behind each choice.
---

# Planning a game's picture

A game's screen looks like one picture, but it is built from parts that change at different speeds and in different ways: scenery that never moves, a world that scrolls, characters that move every frame, a HUD that changes when the score does, a menu that slides in over everything, a flash that whitens the screen for a tenth of a second. Drawing it all every frame, in one list, works for a small game and then stops working: the fade has to dim everything except the HUD, the pause menu has to freeze the game but keep it visible, the minimap has to show the world without drawing it again.

Neutrino gives each kind of change its own tool. This guide is about choosing them **before** you write draw calls: six questions, in order, and the reasoning behind each answer. Three case studies then apply them to whole games:

- [A brick breaker](./an-arcade-games-picture.md): a fixed 320 × 200 screen, a backdrop drawn once, flashes and fades over the playfield.
- [A falling-gem puzzle](./a-puzzle-games-picture.md): a board drawn once per move, animated backgrounds, a board that turns over in 3-D.
- [A strategy map](./a-strategy-maps-picture.md): a scrolling tile map with overlays you can switch off, a minimap, and windows over the map.

The [Drawing concepts](../concepts/drawing/index.md) explain each tool in full; this guide links to them as it goes.

---

## 1. What resolution does the game draw at?

Decide first, because every position in the game is in these units.

| The game | Choose | Why |
|---|---|---|
| pixel art, a fixed screen | `logical_size` of the art's screen (320 × 200, 384 × 216) with `scale_mode::integer_scale` and `pixel_snap::logical` | every art pixel becomes a whole block of screen pixels; nothing blurs or shimmers |
| a fixed design, smooth art | `logical_size` (1280 × 720, 1920 × 1080) with `scale_mode::letterbox` | the layout never changes; bars fill a different aspect |
| more screen shows more world | no `logical_size`: reflow | a bigger window shows more of the map; lay the HUD out in `on_resize()` |

```cpp
neutrino::application_config cfg;
cfg.logical_size = neutrino::dim{320, 200};
cfg.scale = neutrino::scale_mode::integer_scale;
cfg.snap = neutrino::pixel_snap::logical;
```

Everything you draw is in these **render units**. Part of the screen can also have a resolution of its own: a layer with its own `size` draws a 320 × 200 picture in a 1280 × 720 game. See [The painter: coordinates](../concepts/drawing/painter.md#coordinates).

---

## 2. Which scenes are there, and what shows under each?

A scene is a **part of the game**: the title, the level, the pause menu, the map editor. Split the game where the input and the update change hands, not where the pictures differ. Then decide, for each scene, what shows below it:

| A scene that | Flags | Example |
|---|---|---|
| fills the screen | `hides_below \| pauses_below` (the default) | the title, a level |
| shows the game, stopped, under it | `pauses_below` | a pause menu, an inventory, a console |
| shows the game, running, under it | `none` | a loading spinner, a toast, a debug overlay |

A pause menu as its own scene gets its own input, its own update and its own layers, and the game under it stops without a single `if (paused)` in its code. Something on the screen permanently — an FPS counter, a debug console — is the **pinned** scene. See [Scenes, pictures and transitions](../concepts/drawing/scene-pictures-and-transitions.md).

---

## 3. What changes how often?

List what the scene shows, and for each part ask how often it changes:

| Changes | Examples | Draw it |
|---|---|---|
| every frame | characters, bullets, particles, the board's moving pieces | on an every-frame layer, from the game's state |
| sometimes | the level's scenery, the board's settled pieces, a score, a minimap | on an **on-demand** layer: drawn when it changes, kept otherwise |
| never, after loading | a procedural texture, a baked map overview, a title made of text | into a **texture**, once, with `compose()`, and again from its `on_lost()` restorer |

An on-demand layer keeps what was drawn on it between frames, so you redraw it only when it changes, or when the engine says it lost it (`needs_redraw`). Its cost per frame is one copy, however much is on it. A texture made once is the same idea, but it is yours to draw where you like, at any size, as often as you like; and yours to make again when the GPU loses it, so give it a restorer or a producer ([When the GPU loses textures](../concepts/drawing/pictures-and-textures.md#when-the-gpu-loses-textures)). See [Layers: every frame or on demand](../concepts/drawing/layers.md#every-frame-or-on-demand).

---

## 4. What moves together?

Now group the parts into **layers** by what happens to them as a whole:

- **What fades, shakes, tints or slides as one** is one layer: the playfield that fades at a death, the world that shakes at an explosion, the menu that slides in.
- **What must not** is another: the HUD stays still and bright while the world shakes and darkens.
- **What sits behind or in front of a group, whatever order the code draws in**, is a layer below or above it: a light layer over the world, a UI under the cursor.

A layer's [style](../concepts/drawing/layers.md#the-style) — opacity, tint, offset, scale, rotation, blend, effects — then does to the whole group what you would otherwise do to each draw. A fade is one field; a shake is one field; night is one layer with `blend_mode::mod`.

**Do not make a layer per kind of object.** Characters, bullets and items that only need to be drawn in some order are one layer, drawn in that order (or [sorted](../concepts/drawing/painter.md#drawing-order)). A layer is for a group that something happens to as a group.

| Usually its own layer | Usually not |
|---|---|
| the world (it shakes, fades, tints) | each kind of sprite |
| the HUD (it does not) | each enemy |
| scenery drawn once (on demand) | the background colour (clear to it) |
| light or darkness (a blend of its own) | a single flash (a rectangle drawn with `add`) |
| a menu or a dialog (it slides, fades) | |

---

## 5. What goes through the camera?

If the world is larger than the screen, give the scene a [camera](../concepts/drawing/camera.md) and draw world objects at `world_pos`: pictures, sprites, shapes, lines and text alike, and areas at `world_bounds`. The camera follows the player in `fixed_update()`; the drawing code never subtracts a scroll offset itself. The HUD keeps drawing at `point`s, on the same layer or its own.

- **Draw only what the camera shows.** `visible_world_bounds()` gives the world area on screen; a tile map draws its visible rows and columns only.
- **Far scenery moves slower**: draw it with `camera.with_parallax(0.3f, 1.0f)`, or on a layer the compositor scrolls.
- **Clicks go the other way**: `to_world_coords()` turns the pointer into the world point under it. For a world drawn into a layer with a size of its own, or one its style places elsewhere, the scene's `world_under(layer, pointer, camera)` undoes the layer's placement first, and gives nothing (`std::nullopt`) where the pointer is off the layer.

---

## 6. Where do the effects live?

Each effect has a natural home. Choosing the right one keeps it a line or two of code:

| Effect | Home |
|---|---|
| screen shake, fade to black, flash to white, darkness, a tinted night | the **layer style** of what it applies to: `offset`, `opacity`, `tint`, a `mod` or `add` layer |
| a wave, a ripple, a heat haze, a tilt in 3-D, a bulge | a **mesh effect**: on one picture with `draw_mesh`, or on a whole layer's style |
| trails, motion blur, things that leave a mark | an **on-demand layer** never cleared, faded in big steps now and then |
| glow, fire, sparks, lasers, light | drawing with `blend_mode::add` |
| a picture in a picture, a reflection, a zoomed view, a scroller that wraps | the **compositor**: draw a layer's texture again, transformed |
| one scene turning into another | a **transition** |
| something the GPU cannot do: a plasma, fire, a palette effect | a **[canvas](../concepts/drawing/canvas.md)** drawn on the CPU, at low resolution, and shown stretched with `present()`; an `indexed_canvas` recolours through its palette |

[Effects](../howto/effects.md) has each of these as a recipe, with its code.

---

## The checklist

Before writing the scene:

1. **Resolution**: logical size, scale mode and snap, or reflow?
2. **Scenes**: which, with what flags? What is pinned?
3. **Rates**: what changes every frame, sometimes, never? Which on-demand layers and textures does that give?
4. **Groups**: what fades, shakes, tints or slides together? What must stay still? That gives the layers, bottom to top.
5. **Camera**: is the world larger than the screen? What follows the camera, what is on the screen?
6. **Effects**: for each one, which home: a style field, a mesh, an on-demand layer, a blend, the compositor, a transition, a canvas?

Then write the scene: declare the layers in the constructor, keep the effects' state in members, change it in `fixed_update()`, and draw in `render()`.

```cpp
class level_scene final : public neutrino::base_scene {
    public:
        level_scene()
            : m_scenery(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),   // 3: drawn when the level changes
              m_world(declare_layer()),                                                // 4: shakes and fades
              m_hud(declare_layer()) {                                                 // 4: stays still
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
        void render() override {
            WITH_LAYER(m_scenery) {
                if (neutrino::needs_redraw(m_scenery) || m_level_changed) {
                    neutrino::clear();
                    draw_scenery();
                    m_level_changed = false;
                }
            }
            WITH_LAYER(m_world) {
                neutrino::set_camera(m_cam);                                           // 5: the world follows the camera
                draw_world();
            }
            WITH_LAYER(m_hud) {
                draw_hud();
            }
        }

    private:
        void draw_scenery();
        void draw_world();
        void draw_hud();

        neutrino::layer_id m_scenery;
        neutrino::layer_id m_world;
        neutrino::layer_id m_hud;
        neutrino::camera m_cam;
        bool m_level_changed = true;                                                   // set when a new level starts
};
```

`fixed_update()` then moves the camera, the characters and the effects: `style_of(m_world).offset` for a shake, `style_of(m_world).opacity` for a fade. Nothing in `render()` knows an effect is running.
