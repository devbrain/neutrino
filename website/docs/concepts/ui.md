---
sidebar_position: 8
title: The UI
description: A scene's UI — Nuklear through lib_nuklearpp, declared on a layer of the scene, views built once per frame before render(), the input the UI takes from the game, ids, fonts, images and styles, what the engine does and what it leaves to lib_nuklearpp, and the build option.
---

# The UI

Menus, panels, dialogs, a shop, a level editor's tools: a game's UI is
[Nuklear](https://github.com/Immediate-Mode-UI/Nuklear), an immediate-mode UI library, through
[lib_nuklearpp](https://github.com/devbrain/lib_nuklearpp), its C++ wrapper and toolkit. The
engine gives the UI a place in a scene's picture, a time in the frame, its share of the input, and
neutrino's fonts and pictures. The windows, rows, widgets and styles are lib_nuklearpp's, called
as they are.

```cpp
#include <neutrino/ui/ui.hh>
```

The header includes lib_nuklearpp's core and toolkit. It is not in `<neutrino/neutrino.hh>`,
because a build may leave the UI out ([the build option](#the-build-option)).
[Drawing tutorial part 14](../tutorial/drawing/14-ui-panel.md) builds a whole panel step by step;
this page is the model behind it.

## What it is built on

**Nuklear is immediate mode.** It keeps no widget objects. Each frame the game describes its
windows again, from its own state: a button is a call that draws the button and returns whether
it was clicked, and a text field is a call that edits the game's `std::string`. A window that is
not described is not there. Nothing has to be kept in sync with the game, because the UI holds no
copy of the game's state. Nuklear keeps only what must outlive a frame: where each window is,
which one is on top, how far a list is scrolled, which field has the keyboard. It records each
frame's drawing as a list of commands for its host to draw.

**lib_nuklearpp has two layers.**
- The core, `nkx::`, wraps Nuklear's widgets one to one: `nkx_window`, `nkx_row`, `nkx_group`,
  `nkx::label`, `nkx::button`, `nkx::edit`, `nkx::custom_widget` and its canvas, the style. Its
  windows, rows and groups are blocks that end themselves.
- The toolkit, `nkx::ui::`, adds what applications otherwise build on Nuklear by hand: menus drawn
  above every window, modal dialogs and message boxes, a keyboard focus with Tab and shortcuts,
  lists, trees, property grids, framed windows (`nkx_ui_window`) with painters of their own, and a
  file selector.

Nuklear's C API (`nk_*`) mixes with both. lib_nuklearpp's README and tutorial hold in neutrino as
they are, except that the engine is the host: it opens the frames, feeds the input and draws
([What the engine does](#what-the-engine-does-and-what-it-leaves)).

## A UI belongs to a scene

A scene declares a UI in its constructor or member initialisers, as it declares layers.
`declare_ui(config)` declares a layer for the UI at its place in the declaration order and
returns a `ui_id`; `ui(id)` reaches the UI, a `ui_context`. Both are protected members of
`base_scene`, for the scene's own code.

```cpp
class shop_scene final : public neutrino::base_scene {
  public:
    shop_scene()
        : m_world(declare_layer()),
          m_ui(declare_ui({.scale = 2, .font = neutrino::ui_font{m_text}})),
          m_panel(m_shop, m_coin) {
        ui(m_ui).show(m_panel);
    }

    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render() override;

  private:
    // Made before the UI and the view that use them: members are made in declaration order.
    neutrino::font m_text = neutrino::font::create(neutrino::bios_font::cga_8x8);
    neutrino::atlas_address m_coin = load_coin();
    shop m_shop;
    neutrino::layer_id m_world;
    neutrino::ui_id m_ui;
    shop_panel m_panel;
};
```

- **Why a scene.** A scene is a part of the game, and its UI is part of that part. The UI follows
  its scene with no code of its own: a pause menu's buttons come and go with the pause scene; a
  game screen's panel is not drawn while a full screen covers it, and gets no clicks while a pause
  menu is over it; popping the scene ends its UI. A scene may have no UI, one, or several.
- **Why a layer.** The layer places the UI in the scene's picture: above the layers declared
  before it, under those declared after it (a cursor layer, say). A UI declared later is above one
  declared before. The layer is what `declare_layer()` makes by default: drawn every frame, at the
  scene's resolution. Its style moves, scales or fades the whole UI, and the mouse follows; see
  [Layers: UIs on layers](./drawing/layers.md#uis-on-layers).
- **A scene with a UI has layers.** If the scene declared none before, the first `declare_ui` also
  makes the [base layer](./drawing/layers.md#the-base-layer): what `render()` draws with no layer
  pushed lands there, under the UI.
- **The default compositor** draws the UI's layer with the others. A compositor of the scene's own
  draws it by `ui(m_ui).layer()`, where it wants it. This one leaves a minimap layer out, to show
  it only as an image in the UI:

```cpp
set_compositor([this](neutrino::composition& c) {
    c.draw_layer(m_map);
    c.draw_layer(ui(m_ui).layer());    // the minimap shows only inside the UI
});
```

The UI lives as long as its scene.

### Units and looks: `ui_config`

| Field | What it is | Unset |
|---|---|---|
| `scale` | Render pixels per UI unit: positions, line widths and text are multiplied by it, mouse positions divided by it | 1 |
| `font` | The UI's default font ([Fonts](#fonts)) | the VGA BIOS font, 8 × 16 |
| `colors` | Nuklear's style colours, an `nkx::color_table` ([Styles](#styles)) | Nuklear's own |
| `theme` | The toolkit's look over the style, an `nkx::ui::theme` | follows the style |

The UI is laid out in its units on its layer. At scale 2, a 640 × 360 scene's UI is 320 × 180
units, and its menus, popups and maximised windows stay inside those. Whole scales keep bitmap
fonts and one-unit lines crisp. A scale that is not finite and positive fails `ENFORCE`.

## Views: the UI, described once per frame

The game's UI is classes deriving `ui_view`. A view's `build(ui_frame&)` describes its windows
from the game's state, once per frame (`confirm`, the dialog it opens, is shown after it and is
declared before it):

```cpp
class shop_panel final : public neutrino::ui_view {
  public:
    shop_panel(shop& state, neutrino::atlas_address coin) : m_shop(state), m_coin(coin) {}

    void build(neutrino::ui_frame& ui) override {
        const nkx::context_ref ctx = ui;
        nkx_window(ctx, "Shop", nkx::rect{200, 0, 120, 180}, nkx::window_flags::border | nkx::window_flags::title) {
            nkx_row(ctx, 14, 2) {
                nkx::image(ctx, m_coin);
                nkx::label(ctx, m_shop.gold);
            }
            nkx_row(ctx, 14, 1) {
                if (nkx::button(ctx, "Sell all")) {
                    confirm& dialog = ui.ui().open <confirm>("Sell everything?");
                    dialog.on_yes = [this] { m_shop.sell_all(); };
                }
            }
        }
    }

  private:
    shop& m_shop;
    neutrino::atlas_address m_coin;
};
```

The dialog is a view the UI keeps, which closes itself:

```cpp
class confirm final : public neutrino::ui_view {
  public:
    explicit confirm(std::string question) : m_question(std::move(question)) {}

    std::function <void()> on_yes;

    void build(neutrino::ui_frame& ui) override {
        const nkx::context_ref ctx = ui;
        nkx_window(ctx, "Confirm", nkx::rect{100, 60, 120, 52}, nkx::window_flags::border) {
            nkx_row(ctx, 14, 1) {
                nkx::label(ctx, m_question);
            }
            nkx_row(ctx, 14, 2) {
                if (nkx::button(ctx, "Yes")) {
                    on_yes();
                    ui.ui().close(*this);          // built no more; destroyed after this frame
                }
                if (nkx::button(ctx, "No")) {
                    ui.ui().close(*this);
                }
            }
        }
    }

  private:
    std::string m_question;
};
```

- **`ui(id).show(view)`** shows a view the scene keeps, a member such as `m_panel`, after the views
  shown before it. Showing a shown view does nothing.
- **`open<T>(args...)`** makes a view of type `T` that the UI keeps, shows it, and returns it to
  wire, as the dialog's `on_yes` above.
- **`close(view)`** stops a view at once: from then on it is not built, not even later in the
  frame being built. It is dropped after that frame, or at once between frames; a view `open` made
  is then destroyed. So a view may close itself in its own build. `shows(view)` says
  whether a view is shown.
- **The `ui_frame`** converts to the toolkit's context (`nkx::ui::context&`) and to the core's
  (`nkx::context_ref`), so lib_nuklearpp's calls take it as it is. `ui.ui()` is the UI whose frame
  it is, for a view that shows, opens or closes views; `ui.scale()` is the UI scale;
  `ui.build(child)` builds a child view now, in this frame.
- A view shown or opened while the views are built is built from the next frame on.

### When in the frame

```mermaid
flowchart LR
    E["Events<br/><small>the scene's UIs first;<br/>handle_event gets the rest</small>"] --> G["Global actions<br/><small>not on a typing field's keys</small>"]
    G --> F["fixed_update<br/><small>the snapshot without<br/>what the UIs took</small>"]
    F --> B["Build<br/><small>each view's build()</small>"]
    B --> R["render()<br/><small>WITH_UI adds windows</small>"]
    R --> D["Draw<br/><small>the UI's frame, on its layer</small>"]
    D --> C["Compositor<br/><small>combines the layers</small>"]
```

- **The views are built after the fixed steps and before any scene's `render()`.** So a click
  changes the game's state outside drawing, and `render()` draws the changed state in the same
  frame: `render()` only draws, as everywhere else in the engine.
- **They are built every frame the scene is drawn**, also in a frame that runs no fixed step.
- **`render()` may add windows** to the same frame with `WITH_UI(id, name)`. Inline windows suit a
  debug overlay or a quick tool; views suit the game's own UI, whose clicks change the game.

```cpp
void render() override {
    WITH_LAYER(m_world) {
        draw_world();
    }
    WITH_UI(m_ui, ui) {
        const nkx::context_ref ctx = ui;
        nkx_window(ctx, "Debug", nkx::rect{0, 0, 90, 24}, nkx::window_flags::border) {
            nkx_row(ctx, 12, 1) {
                nkx::label(ctx, "FPS ", neutrino::frame_rate());
            }
        }
    }
}
```

- **After `render()` the engine ends the frame** and draws it on the UI's layer, before the
  compositor combines the layers. A layer shown as an image in the UI is drawn as it is then, so a
  minimap redrawn in `render()` shows its new pixels in the same frame.

**What a build may do.** A view's build holds lib_nuklearpp calls and the game's state. Drawing
with the painter goes through `draw_in` ([below](#pictures-layers-and-the-painter-in-a-widget)).
`declare_ui()` and `screenshot()` fail in a build: a view that wants a screenshot sets a flag,
and `fixed_update()` takes it. `ui(id).frame()`, which `WITH_UI` uses, fails `ENFORCE` outside the
views' build and the scene's `render()`. A view that throws ends the application, as any call
into a scene does ([Scenes](./scenes.md#a-scene-that-throws-ends-the-application)).

**A scene not drawn, or not reached by input.**
- A scene under one with `hides_below` is not drawn: its views are not built, its UI is not drawn,
  and the UI lets go of what it held.
- A scene the input does not reach ([Scenes](./scenes.md#input-runs-from-the-top-down)), or one a
  transition holds, is still drawn: its views are built and its UI drawn. No event reaches the UI,
  and it lets go of any press or key it held, so none stays stuck.

## The input the UI takes

Every event goes to the scene's UIs before the scene's `handle_event`, the topmost UI first. A UI
takes:
- the mouse while it is over one of the UI's windows, or anywhere while one of its popups, menus
  or modal dialogs is open: every press there, and motion and the wheel unless a press that is not
  the UI's is held;
- the mouse while it holds a press that began on one of its windows, wherever the mouse goes;
- keys while one of its text fields, menus or modal dialogs has the keyboard, and Escape while a
  menu, a popup or a dialog is open, to close it;
- text, and an input method's composition, while a text field has the keyboard.

A release goes where its press went: a drag that starts on the map stays the map's across the
panel, and one that starts on the panel stays the panel's off it. Only a UI drawn in the last
frame is offered events, and whether the mouse is over a window or a field has the keyboard is
what Nuklear knew when it last ended a frame. Nuklear reads a mouse button once per frame, so a
tap whose press and release arrive in one frame clicks a button but neither focuses a text field
nor takes the keyboard from one ([Part 14](../tutorial/drawing/14-ui-panel.md#the-engine-side)).

**What the scene gets.** `handle_event` gets only the events no UI took. `fixed_update` gets the
input snapshot without what the scene's UIs took: their buttons and keys, the wheel they took, and
the pointer, marked not `on_screen`, while it is over them and no press that is not theirs is
held. A scene with `passes_input` passes on only what its UIs left.

**Why.** The game never asks whether a click was on the panel. It reads the snapshot as it always
does, and a click the UI took is not in it: the same rule that gives a covered scene a neutral
snapshot. Code that follows the pointer checks `on_screen`, as it must anyway. What a UI took in a
frame that ran no fixed step stays the UI's ([Input](./input.md#input-across-simulation-substeps)).

**What the UI sees.** A UI is fed every mouse motion, press and key it is offered, taken or not.
So the toolkit's keyboard focus (`nkx::ui::focusable`, `nkx::ui::take_key`) moves on keys the scene
gets as well.

**Global actions and text fields.** [Global actions](./input.md#global-actions) fire before any
scene. While a text field has the keyboard, they skip the keys it uses: its text keys, its
editing keys and its Ctrl shortcuts. Typing "m" in a name field does not toggle a minimap bound to
M; the F keys, Alt combinations and the Ctrl combinations the field does not use fire as before.
[Part 14](../tutorial/drawing/14-ui-panel.md#who-gets-the-input) lists the keys.

**Text input.** While a text field of a UI the input reaches has the keyboard, the engine runs
SDL's text input, and it stops it when no field has the keyboard. It starts and stops it after the
frame is drawn, never while drawing. A toolkit field (`nkx::ui::edit`) says where its caret is,
so an input method's window opens beside the text. `ui(id).typing()` says whether a field of the
UI has the keyboard, as of its last frame.

**The mouse position** is mapped from the window to render space, then through the UI layer's
style, and divided by the UI scale: `nkx::input(ctx)` reads it in UI units.

## Ids

A `ui_id` names one UI of one scene. It is a small value, as a `layer_id` is: the serial of the
scene's UIs and the UI's place in the declaration order. `ui(id)` checks both, so an id of another
scene's UI fails `ENFORCE` instead of reaching the wrong UI. It owns nothing. A default-made
`ui_id` names no UI and tests false; ids compare with `==` and print as `(serial:index)`.

lib_nuklearpp names keyed groups, focus identities and the states the toolkit keeps by an
`nkx::id`. Every handle, a `font_id`, an `atlas_id`, a `sprite_id`, an `action_id` and the others,
converts to one by its value; a `layer_id` or a `ui_id` does not. Two handles of different kinds with the same value are the same id, as two equal integers
are: a window that names its widgets by two kinds of handle puts one kind in an id scope
(`nkx_ui_id_scope`).

## Fonts

A `font`, a `font_id` or a `ui_font` is a font wherever lib_nuklearpp takes one:
`nkx_font_scope`, an `nkx::canvas` text's `.font`, a menu's `.font`. `ui_config::font` is the
UI's default. A `ui_font` is a font with its text params:

```cpp
nkx_font_scope(ctx, neutrino::ui_font{m_title, {.scale = 2}}) {
    nkx::label(ctx, "Shop");
}
```

- **The params that count** are `scale`, `letter_spacing` and `tab_width`. The colour and the
  alignment do not: Nuklear's style colours the text, and its widgets place it.
- **A font must outlive its use.** A temporary `font` is refused: `ui_font{font::create(...)}`
  does not compile, because the font would be unregistered before its text is drawn. Keep fonts as
  scene members declared before the UI that uses them, as `shop_scene` does.
- **Nuklear measures with neutrino.** The engine keeps one Nuklear font per font and params that
  count, for the whole application, made the first time it is asked for. Its widths are
  `measure()`'s and its height is the font's line height, both at the params' scale, so the
  layout fits the text that is drawn.
- **Text is drawn with `draw_text`**, at the font's scale times the UI scale. A bitmap font at a
  whole UI scale stays crisp; an antialiased one is drawn again at the scaled size
  ([Text: fonts](./drawing/text.md#fonts)). Every font the engine makes works, the
  [built-in DOS fonts](./drawing/text.md#the-built-in-dos-fonts) included.
- A font that is not registered, or a scale that is not finite and positive, fails `ENFORCE`. A
  measure that throws inside Nuklear is thrown again after the build, and ends the application.

## Pictures, layers and the painter in a widget

- **An atlas picture is an image** wherever lib_nuklearpp takes one: `nkx::image(ctx, m_coin)`, a
  button's icon, a canvas's `image`, a style's background. The engine gives each picture a small id
  the first time it is used, and the id stays good while its atlas is registered, across a device
  reset too, so an image kept in a style or a theme stays valid.
- **`picture_part(picture, rect)`** is a part of a picture, in its pixels.
  **`nine_slice(picture, insets)`** is a nine-slice for a style's background: the corners kept,
  the edges stretched along, the centre both ways.
- **A layer of the scene is an image**, by its `layer_id`, drawn as the layer is when the frame is
  drawn: a minimap kept on an on-demand layer and redrawn only when the map changes. It is taken
  only inside a UI's build (a view's build, `WITH_UI`). A layer with nothing to show, an every-frame
  layer not pushed this frame or an on-demand one waiting for its redraw, draws nothing.

```cpp
nkx_row(ctx, 48, 2) {
    nkx::image(ctx, m_minimap);                                      // the layer, as the frame is drawn
    nkx::image(ctx, neutrino::picture_part(m_sheet, neutrino::rect{0, 0, 16, 16}));
}
nkx_style_override(nkx::style(ctx).window.fixed_background, neutrino::nine_slice(m_frame, {4, 4, 4, 4})) {
    nkx_group(ctx, "inventory", nkx::group_flags::border) {
        // ...
    }
}
```

- **`ui.draw_in(widget, fn)`** lets the painter draw inside a widget's cell, at once: `fn` draws
  into a render target the size of the cell in render pixels, and the frame shows it at the
  widget's place. `fn` draws with the scene's painter state, its camera, blend and line style,
  without its clip. Only painter calls belong in `fn`: `push_layer`, `pop_layer`, `needs_redraw`
  and `clear()` fail there.
  [Part 14, step 5](../tutorial/drawing/14-ui-panel.md#step-5-a-compass-drawn-by-the-painter-in-a-widget)
  draws a compass this way.
- **World and window positions are no UI coordinates.** lib_nuklearpp takes neutrino's `point`,
  `dim`, `rect`, `render_pos`, `render_rect` and `color` as they are. A `world_pos`,
  `world_delta`, `world_velocity` or `window_pos` does not compile where it takes a point.

## Styles

The look is lib_nuklearpp's, at three levels:
- **The colours.** `ui_config::colors` is Nuklear's table of style colours, an
  `nkx::color_table`; `nkx::theme_colors(nkx::theme_preset::...)` gives one of Nuklear's themes to
  start from. The engine applies it when it makes the UI.
- **The toolkit's look.** `ui_config::theme` overrides the colours that the toolkit's menus,
  dialogs, tabs, lists and window frames are painted with; a slot left unset follows the style. A
  view overrides it for its part with `nkx_ui_theme_override`. `ui(id).toolkit()` reaches the
  toolkit itself: its painters, which draw its widgets in a look of the game's own.
- **One part of the UI.** `nkx::style(ctx)` is the style itself. `nkx::style_override` and
  `nkx_style_override` change one field for a scope and put it back: a tighter padding for one
  field, the nine-slice background above for one group.

```cpp
nkx::color_table grey_colors() {
    nkx::color_table t = nkx::theme_colors(nkx::theme_preset::white);
    t[nkx::style_color::window] = neutrino::color{192, 192, 192, 255};
    t[nkx::style_color::text] = neutrino::color{0, 0, 0, 255};
    return t;
}

// in the scene's member initialisers:
m_ui(declare_ui({.colors = grey_colors(), .theme = {.menu_highlight = nkx::color::rgb(0, 0, 128)}}))
```

## What the engine does and what it leaves

The engine is lib_nuklearpp's host. For each UI it:
- makes the Nuklear context and the toolkit, with SDL's clipboard, the colours and the theme, and
  takes the font at the first build, so a scene may be made on a loading thread;
- opens and ends each frame: Nuklear's input, the toolkit's frame (what `nkx_ui_frame` does in a
  program of lib_nuklearpp's own), the area that menus and popups stay inside, the time between
  frames;
- offers the events, maps the mouse, takes what the UI took out of the scene's input, keeps a
  typing field's keys from the global actions, and starts and stops text input;
- draws the frame with the painter on the UI's layer;
- converts fonts, pictures, layers and handles, and keeps world and window positions out.

It leaves everything else to lib_nuklearpp, called as it is: windows, rows, groups and widgets,
custom widgets and their canvas, the style and the themes, the toolkit's menus, dialogs, focus,
lists, trees and file selector, and Nuklear's C API. A view never opens a frame, feeds input or
draws Nuklear's commands itself.

**Drawn by the painter.** Nuklear can turn its commands into vertex buffers for a GPU, with one
texture for its font. The engine instead walks the command list with the painter, in a painter
state of the UI's own: none of the scene's camera, blend, clip or line style applies. Fills cover
the units between their coordinates, a one-unit border lies inside its rectangle, and a line runs
through the units it names, as `draw_line` runs through pixels. Text is neutrino's, images come
from any atlas or layer, and a clip rectangle is the painter's clip. After a device reset the
pictures keep their ids, because their atlases are rebuilt under them; the UI's layer and the
`draw_in` targets are drawn again in the next frame.
[Part 14: the engine side](../tutorial/drawing/14-ui-panel.md#the-engine-side) gives the pixel
rules in full.

**Why this split.** The engine adds only what it alone knows: where the UI is drawn, which scene
gets an event, what a mouse position is in UI units, and its own fonts and pictures. It does not
wrap lib_nuklearpp's widgets, so lib_nuklearpp's API and documentation apply as they are, and a
widget lib_nuklearpp adds is usable at once.

## The build option

The UI is built with the CMake option `NEUTRINO_NEUTRINO_ENABLE_UI`, on by default.
- **On**, lib_nuklearpp is fetched and linked publicly: a game that links `neutrino::neutrino`
  includes `<neutrino/ui/ui.hh>` and calls `nkx::` with nothing more to link.
- **Off**, lib_nuklearpp is not fetched, and `<neutrino/ui/...>`, `declare_ui()` and `ui()` are
  absent; `base_scene` keeps the same layout either way. The tutorials' launcher with the drawing
  parts (every part but 2 and 3) and the How-to recipes, the demoscene gallery and the UI's tests
  are not built.

Code that builds both ways tests `NEUTRINO_WITH_UI`, from `<neutrino/neutrino_config.h>`, which
`base_scene.hh` includes: 1 with the UI, 0 without.

```cpp
class title_scene final : public neutrino::base_scene {
  public:
    title_scene() {
#if NEUTRINO_WITH_UI
        m_ui = declare_ui();
#endif
    }
    // ...

  private:
#if NEUTRINO_WITH_UI
    neutrino::ui_id m_ui;
#endif
};
```

## Common pitfalls

- **Checking by hand whether the pointer is over the panel.** The snapshot already leaves out
  what the UI took; check `on_screen` and the game's own rectangles.
- **A font made after the UI, or a temporary one.** Members are made in declaration order: a font
  the UI or a view uses is declared before them.
- **A compositor of the scene's own without the UI's layer.** The UI is built and clicked, but
  not seen: draw `ui(m_ui).layer()`.
- **Drawing with the painter in a build.** Use `draw_in` for a widget, or draw on a layer in
  `render()` and show the layer as an image.
- **A fractional UI scale.** Whole scales keep bitmap fonts and one-unit lines crisp; a
  fractional one does not.
- **Declaring a UI late.** `declare_ui` belongs in the constructor; in a view's build it fails.

## Next

- [Drawing tutorial part 14: A UI panel](../tutorial/drawing/14-ui-panel.md): a map with a side
  panel, custom widgets, a minimap from a layer, a compass and a text field.
- [Layers](./drawing/layers.md#uis-on-layers): moving, scaling and fading a UI by its layer.
- [Input](./input.md): the snapshot the UI takes its share of.
- [lib_nuklearpp](https://github.com/devbrain/lib_nuklearpp): the widgets, the toolkit and its
  tutorial.
