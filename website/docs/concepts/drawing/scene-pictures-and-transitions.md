---
title: Scenes, pictures and transitions
description: What happens to a scene's picture after its compositor — the scenes stacked in the window by their flags, overlays and what they can see, paused and hidden scenes, the pinned scene, screenshots — and transitions between scenes, built-in and your own.
---

# Scenes, pictures and transitions

Each scene draws its own **picture**: straight, if it declares no layer, or through its [compositor](./compositor.md). This page is about what happens next — how the engine stacks the pictures of the scenes in the window, what a scene drawn over another can see, and how a **transition** draws one scene changing into another.

The [Scenes](../scenes.md) page explains the scene stack itself: pushing, popping, replacing, the lifecycle and input.

---

## The scenes in the window

Every frame the engine finds the topmost scene with `hides_below` — the bottom of what shows — and renders the scenes from there up, each one onto its own picture. Then it draws the pictures into the window, bottom to top, and the pinned scene's last.

```text
    pinned scene     [ FPS counter ]   always on top
    top              [ pause menu  ]   flags: pauses_below  -> blended over the game
                     [ game        ]   flags: hides_below | pauses_below
    (not drawn)      [ main menu   ]   hidden by the game's hides_below
```

A scene's flags (`flags()`, a virtual of `base_scene`) alone decide how its picture is drawn:

| Flags | Its picture | The scenes below |
|---|---|---|
| `hides_below` | copied as it is: a plain copy | not drawn |
| no `hides_below` (an overlay) | blended over the pictures below, by its alpha | drawn |
| `pauses_below` | — | drawn, but not updated: no `fixed_update()`, no input |
| `none` | blended over the pictures below | drawn and updated |

The default is `hides_below | pauses_below`: a full-screen scene. A pause menu returns `pauses_below`; a loading spinner over a running game returns `none`. `passes_input` lets the input through to the scene below as well.

- **A full screen costs little.** A full-screen scene at the bottom that declares no layers draws straight into the window; one with layers is combined onto its picture, which is copied into the window once.
- **In a transparent window** every scene's picture is blended, so the window stays transparent where nothing was drawn.

### What an overlay sees

An overlay is drawn on its own, then blended over what is below:

- **What it draws translucent lets the scenes below show through**, and where it draws nothing they show as they are. To cover them, draw opaque colour.
- **Its `mul` and `mod` draws and layers see only its own pixels.** They cannot darken or tint the game below. To dim the game under a pause menu, draw a translucent black rectangle over the whole screen first:

```cpp
class pause_scene final : public neutrino::base_scene {
    public:
        [[nodiscard]] neutrino::scene_flags flags() const override {
            return neutrino::scene_flags::pauses_below;          // the game stops, and still shows
        }
        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::color{0, 0, 0, 150});
            neutrino::draw_text(neutrino::point{320, 170}, "PAUSED", m_font,
                                {.align = neutrino::text_align::center, .scale = 2.0f});
        }
        // ...
};
```

- **To use the game's picture itself** — blurred, small on a card, bent — read it in the overlay's compositor with [`composition::below()`](./compositor.md#the-scenes-below). Other scenes are reachable only as finished pictures, never through their layers.

### Paused and hidden scenes

- **A paused scene is still drawn.** Its `render()` runs every frame; only its `fixed_update()` stops. A scene that draws only from the state its `fixed_update()` keeps freezes whole when paused, effects and layer styles included. So keep `render()` free of game state changes: it must draw the same picture when called twice.
- **A hidden scene is not drawn at all.** Under a scene with `hides_below`, its `render()` is not called, and its every-frame layers and picture give their textures back to the engine's pool until it shows again. Its on-demand layers keep theirs, with what is drawn on them.

### The pinned scene

`neutrino::pin_scene(std::make_unique<fps_counter>())` puts one scene above the stack: an FPS counter, a debug console. Push, pop and replace act on the stack below it. It is drawn last, over everything, with all its flags — a console with `pauses_below` stops the game while it is open — and it takes no part in transitions. `unpin_scene()` removes it.

---

## Taking a picture of the screen

`neutrino::screenshot()` (`<neutrino/video/texture/screenshot.hh>`) returns what the window shows as an `image`: every visible scene, the pinned one included, drawn again at the window's size and read back opaque. Call it where no scene is being drawn — `fixed_update()`, an event handler, a test:

```cpp
void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
    if (in.pressed(neutrino::key::f12)) {
        neutrino::save_bmp(neutrino::screenshot(), "shot.bmp");
    }
}
```

- It costs one extra drawing of the scenes, only when called.
- It relies on `render()` not changing the game: it renders every scene once more.
- `texture::from_image(neutrino::screenshot(), producer)` makes a texture of it: a save slot's thumbnail, a frozen frame to shatter. Give it a producer that can make the image again — for a save slot, one that loads the picture saved with the game. Under the default `texture_loss_policy::producers`, a texture made without one is lost at a GPU reset, which ends the application; under `cpu_images` the engine keeps a copy of the image and restores the texture from it (see [When the GPU loses textures](./pictures-and-textures.md#when-the-gpu-loses-textures)).
- Calling it in `render()`, in a compositor or with a texture bound fails: frames do not nest.
- To keep the screenshot in memory, let the producer return a copy of it. An `image` is move-only; `copy_image` (`<neutrino/video/image/image.hh>`) makes an independent one, with the same size, format, pixels and palette:

```cpp
auto shot = std::make_shared <neutrino::image>(neutrino::screenshot());
m_frozen = neutrino::texture::from_image(*shot, [shot] { return neutrino::copy_image(*shot); });
```

---

## Transitions

`push_scene`, `pop_scene` and `replace_scene` take an optional transition. While it runs, it draws the **old picture** — the window's last frame before the change — over the new scene:

```cpp
#include <neutrino/scene/builtin_transitions.hh>

neutrino::replace_scene(std::make_unique<level_scene>(), neutrino::melt{.seed = 7});
neutrino::pop_scene(neutrino::crossfade{.duration = neutrino::sim_duration{0.3f}});
neutrino::push_scene(std::make_unique<map_scene>(),
                     neutrino::slide{.direction = neutrino::transition_direction::up});
```

| Built-in | Fields (defaults) | What it does |
|---|---|---|
| `crossfade` | `duration` (0.5 s) | the old picture fades out over the new scene |
| `fade_through` | `duration` (1 s), `color` (black) | the old picture fades to the colour in the first half, the colour to the new scene in the second |
| `wipe` | `duration` (0.5 s), `direction` (left) | an edge moving across uncovers the new scene; the old picture stays still |
| `slide` | `duration` (0.5 s), `direction` (left) | the whole old picture slides out, by whole pixels |
| `melt` | `columns` (160), `speed` (1), `seed` (0) | Doom's: columns fall after random delays, each within one step of its neighbour's; the same seed falls the same way everywhere |

How a change through a transition goes:

- **The change is made at once.** The replaced or popped scene gets `on_exit()` as without a transition; only its picture stays, as the transition's old picture.
- **The new scene is drawn but held**: no `fixed_update()` and no input until the transition ends. It gets `on_pause()` at the change and `on_resume()` at the end, as Doom's game starts when its melt has finished.
- **A change while a transition runs ends it first**; the new change's old picture is the screen as it shows then, the running transition included.
- **The pinned scene takes no part**: it is drawn over a running transition.
- **The fields are checked when the transition is given** — a duration not finite or below 0, a melt's speed not above 0, `columns` outside 1 to 4096, a `fade_through` colour that is not opaque — and a check that fails ends the application.
- **The timed ones are linear in time** and end at the fixed step nearest their duration.

### Fade a layer, or transition between scenes?

| You want | Use |
|---|---|
| a level fading in from black at its start, the screen fading to black at a death, within one scene | the scene's layers: `style_of(m_world).tint` or `.opacity` animated in `fixed_update()` |
| a fade from or to white, or any colour, within one scene | a layer over the world filled with the colour, its opacity animated: a tint can only darken. See [Screens and transitions](../../howto/screens-and-transitions.md#fade-the-level-in-from-white-and-out-to-black) |
| one scene changing into another: the menu into the game | a transition |
| the HUD to stay while the world fades | layers: a transition fades the whole old picture |
| a pause menu fading in over the game | the menu's layer's opacity |

### A transition of your own

A transition is any movable type with three members:

```cpp
struct my_transition {
    void update(neutrino::sim_duration dt);               // once per fixed step
    void draw(const neutrino::transition_frame& f) const; // every frame, over the new scene
    bool finished() const;                                // read after each update
};
```

Give one to a scene call as it is: `replace_scene(std::make_unique<level_scene>(), my_transition{})`. The `transition_frame` it draws with gives the old picture:

| Member | Gives |
|---|---|
| `area()` | the render area, in render units: where the old picture lands whole |
| `old_picture()` | the old picture as a texture: the window's pixels in the render area, opaque |
| `pixels(part)` | which of the old picture's pixels a part of `area()` covers |
| `draw_old(part, dst, tint)` | draws `part` of the old picture, in render units of `area()`, onto `dst`, multiplied by `tint` |

`draw_old` draws in whole pixels of the window: a part drawn in place lands on the pixels it came from, parts moved by whole pixels still meet, and a part drawn at another size is stretched. `draw()` runs with the default painter state onto the new scene's picture, so the painter's draw calls work there too — a colour over everything, say. `old_picture()` is a texture spread over `area()`, so `draw_geometry` shows it through any shape: see [The old picture in a circle](../../howto/screens-and-transitions.md#the-old-picture-in-a-circle).

Venetian blinds: the old picture in twelve strips, each closing toward its middle.

```cpp
struct blinds {
    int strips = 12;
    neutrino::sim_duration duration{0.6f};
    float elapsed = 0.0f;

    void update(neutrino::sim_duration dt) {
        elapsed += dt.count();
    }

    [[nodiscard]] bool finished() const {
        return elapsed >= duration.count();
    }

    void draw(const neutrino::transition_frame& f) const {
        const neutrino::render_rect a = f.area();
        const float t = std::min(1.0f, elapsed / duration.count());
        const float h = a.h / static_cast <float>(strips);
        for (int i = 0; i < strips; ++i) {
            const neutrino::render_rect part{a.x, a.y + h * static_cast <float>(i), a.w, h};
            const float shown = h * (1.0f - t);                      // the strip's height now
            f.draw_old(part, neutrino::render_rect{part.x, part.y + (h - shown) / 2.0f, part.w, shown});
        }
    }
};

neutrino::replace_scene(std::make_unique <level_scene>(), blinds{});
```

- **A transition is a value.** Keep its state in its members, advance it in `update()`, and draw from it in `draw()`, which is `const`.
- **A transition can hold another** — `neutrino::transition inner = neutrino::crossfade{};` — and draw through it.
- **A transition that throws ends the application**, like a scene.
- **If the GPU resets during a transition**, the old picture is lost; the transition ends at the next fixed step and is not drawn meanwhile.
- **The old picture covers the render area only.** Where the render area reaches past the window (an overscan, an integer scale on a small window), it holds nothing: a slide or a melt that moves that part into view shows the new scene there.
- **A translucent clear shows darker in the old picture.** The scenes are drawn again for it into a target texture, which holds colour premultiplied as every target texture does, while the window holds colour as it is drawn. Where a bottom scene's translucent clear shows, the old picture holds it times its alpha, so the transition's first frame is darker there than the window was. An opaque clear shows as on the window; `screenshot()` shows the window as it is.

[Drawing tutorial, part 16](../../tutorial/drawing/16-layer-effects-and-transitions.md) switches between two scenes through each built-in transition.

---

## Next

- [Screens and transitions](../../howto/screens-and-transitions.md): pause screens, loading overlays, fades within a scene and an iris transition, with their code.
- [Scenes](../scenes.md): the stack, the lifecycle and input.
