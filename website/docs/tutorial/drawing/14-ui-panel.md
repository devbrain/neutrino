---
sidebar_position: 14
title: "Part 14: A UI Panel"
description: A scrolling world map with a Windows 3.1-style side panel — a UI the scene declares like a layer, a view class built once per frame, bevelled buttons with atlas icons, a minimap shown from a layer, a compass the painter draws inside a widget, and a text field whose keys never reach the game.
---

# Part 14: A UI Panel

A strategy game needs a map you scroll and a panel beside it: a minimap, buttons, a name field. In this part you build both. The map is a world of 64 × 48 tiles. The panel is a Windows 3.1-style window on the scene's UI, laid out in units of two render pixels. Clicks on the panel never reach the map, and typing in the field never fires the game's keys.

| Piece | What it shows | Engine API |
|---|---|---|
| The UI | A scene declares it in its constructor, as it declares a layer | `declare_ui`, `ui_config`, `ui(id)` |
| The panel | A class that describes its window from the game's state, once per frame | `ui_view`, `ui_frame`, `nkx_ui_window` |
| Bevelled buttons | A new widget: a layout cell drawn on its canvas, an atlas picture as its icon | `nkx::custom_widget`, `nkx::canvas`, `atlas_address` |
| The minimap | A layer of the scene, drawn when the map changes, shown as an image | `layer_id` as an image, `redraw_mode::on_demand` |
| A compass | The painter drawing inside a widget, at once | `ui_frame::draw_in` |
| The name field | Its keys are the field's, Escape and M included | `nkx::edit`, global actions |
| Info | A window `render()` adds inline | `WITH_UI` |

The full source is `tutorials/drawing/14_ui_panel.cc`. The UI is built into neutrino with the CMake option `NEUTRINO_NEUTRINO_ENABLE_UI`, which is on by default. The toolkit is [lib_nuklearpp](https://github.com/devbrain/lib_nuklearpp), a C++ wrapper of [Nuklear](https://github.com/Immediate-Mode-UI/Nuklear).

---

## The theory

### An immediate-mode UI

Nuklear keeps no widget objects. Each frame your code describes the windows again, from your state: a button is a call that draws the button and returns whether it was clicked. A text field is a call that edits your `std::string`. Nothing is kept in sync, because there is nothing to sync.

```cpp
if (nkx::button(ctx, "Mark here")) {   // drawn this frame; true on the frame it is clicked
    add_mark();
}
```

Nuklear does keep what must outlive a frame: where each window is, which one is on top, which field has the keyboard. It records the frame's drawing as a list of commands (rectangles, lines, text, images, clip rectangles) for the host to draw.

### Declared like a layer

In neutrino a UI belongs to a scene, as its layers do. `declare_ui(config)` in the scene's constructor gives the UI a layer of its own, at its place among the scene's layers, and returns a `ui_id`. `ui(id)` reaches the UI: it shows views, and its `layer()` is the layer the UI is drawn on. A scene may have no UI, one, or several.

`ui_config::scale` sets the size of a UI unit in render pixels. At scale 2, the UI of a 640 × 360 scene is 320 × 180 units. Positions, line widths and text are multiplied by 2, and mouse positions divided by 2. Whole scales keep bitmap fonts and one-unit lines crisp.

### One frame, built in two places

Each frame, the engine builds the UI after the scene's `fixed_update` and before its `render()`:

```mermaid
flowchart LR
    E["Events<br/><small>UIs first, the topmost first</small>"] --> F["fixed_update<br/><small>the snapshot without what the UIs took</small>"]
    F --> B["Build<br/><small>each view's build()</small>"]
    B --> R["render()<br/><small>WITH_UI adds windows</small>"]
    R --> D["Draw<br/><small>Nuklear's commands, by the painter</small>"]
```

Because the views are built before `render()`, a click changes the game's state outside drawing. `render()` may add windows of its own to the same frame with `WITH_UI`. Then the engine ends the frame and draws Nuklear's commands with the painter onto the UI's layer: rectangles as fills, lines as `draw_line`, text with neutrino's fonts, images from atlases and layers.

### Who gets the input

Every event is first offered to the scene's UIs, the topmost first. A UI takes it in three cases:
- the mouse is over one of its windows, and no press the UI did not take is held;
- a press began over one of its windows and is still held;
- a text field, a menu or a dialog has the keyboard.

The scene's `handle_event` gets only what no UI took. A release goes where its press went, so a drag that starts on the map stays the map's even when it crosses the panel.

The scene's `fixed_update` gets the input snapshot with what its UIs took removed:
- the buttons and keys they took;
- the wheel over them;
- the pointer, marked as not on the screen while it is over a UI window and no press the UI did not take is held.

So a press on the panel is not in the map's snapshot. The map still tests that the pointer is over its own rectangle. The pointer is on the screen over the letterbox bars too, and it stays the map's while a drag that began on the map crosses the panel.

Global actions fire before any scene. While a text field has the keyboard, they skip the keys the field uses:
- its text keys;
- its editing keys: Backspace, Delete, Insert, Enter, Tab, Escape, the arrows, Home, End, Page Up and Page Down, and the keypad;
- its shortcuts: Ctrl+A, Z, Y, R, B and E, and Ctrl+C, X and V when the field has the clipboard.

Everything else fires as before: the F keys, Alt combinations, and Ctrl combinations the field does not use. Typing "m" in the name field does not hide the minimap bound to M.

---

## The mechanics

### Step 1: Declare the UI

The scene declares its layers and its UI, and shows the panel, a view it keeps as a member:

```cpp
map_scene()
    : m_world(declare_layer({.size = neutrino::dim{world_width, world_height},
                             .redraw = neutrino::redraw_mode::on_demand})),
      m_keys(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_minimap(declare_layer({.size = neutrino::dim{columns, rows},
                               .redraw = neutrino::redraw_mode::on_demand})),
      m_ui(declare_ui({.scale = ui_scale,
                       .font = neutrino::ui_font{m_small},
                       .colors = win31_colors(),
                       .theme = win31_theme()})),
      m_panel(m_state, m_art, m_title, m_minimap) {
    ui(m_ui).show(m_panel);
    // The minimap layer is only an image in the panel: the scene's picture is the
    // world, the key bar and the UI.
    set_compositor([this](neutrino::composition& c) {
        c.draw_layer(m_world);
        c.draw_layer(m_keys);
        c.draw_layer(ui(m_ui).layer());
    });
}
```

- **`.font`** is the UI's default font, a neutrino font with its text parameters: here the 8 × 8 CGA BIOS font.
- **`.colors`** is Nuklear's colour table: grey faces, black text and borders, white fields, a navy title bar.
- **`.theme`** colours the toolkit's window frames: a navy caption with white text.

The members the constructor uses come first in the class, because members are made in the order they are declared. The fonts and the atlas of pictures must exist before the UI and the panel that use them:

```cpp
neutrino::font m_small = neutrino::font::create(neutrino::bios_font::cga_8x8);
neutrino::font m_title = neutrino::font::create(neutrino::bios_font::vga_8x16);
art m_art;
explorer m_state;
neutrino::layer_id m_world;
neutrino::layer_id m_keys;
neutrino::layer_id m_minimap;
neutrino::ui_id m_ui;
explorer_panel m_panel;
```

`art` builds the terrain and flag pictures and registers them as one atlas, with a function that builds them again: its producer, which rebuilds the atlas after a device reset.

The world layer has the world's size, 1024 × 768. It is drawn when the scene starts and again when a mark is added. A layer with a size of its own is stretched over the screen unless its style says otherwise. Here its style's `source`, a `rect`, picks the part in view, in the layer's pixels, and its `destination`, a `render_rect` of floats in render units, the map's place on the screen:

```cpp
neutrino::layer_style& world = style_of(m_world);
const point origin = m_state.view_origin();
world.source = rect{origin.x, origin.y, map_view_width, map_view_height};
world.destination = neutrino::render_rect{0, 0, map_view_width, map_view_height};
```

`view_origin()` is the camera rounded once. The map, the minimap's rectangle, the marks and the clicks all read it, so they agree on which world pixel is at the view's corner.

### Step 2: The panel is a view

A `ui_view`'s `build(ui_frame&)` describes its windows once per frame. The panel is one toolkit window at the right of the screen, in UI units:

```cpp
void build(neutrino::ui_frame& ui) override {
    nkx_ui_window(ui, "Explorer", m_window,
                  {.title = "Explorer", .buttons = nkx::ui::caption_buttons::none, .movable = false}) {
        const nkx::context_ref ctx = ui;
        // ...
    }
}
```

`m_window` is an `nkx::ui::window_state` holding the window's rectangle, `{208, 0, 112, 180}`: the right 112 of the UI's 320 units. A `ui_frame` converts to the toolkit's context, which `nkx_ui_window` takes, and to Nuklear's, `nkx::context_ref`, which the core widgets take.

Inside the window, Nuklear lays widgets out in rows. `nkx_row(ctx, height, ...)` begins a row, and each widget takes its next cell. The title is a label in another neutrino font, the 8 × 16 VGA font, through `nkx_font_scope`:

```cpp
nkx_row(ctx, 16, 1) {
    nkx_font_scope(ctx, m_title_font) {
        nkx::label(ctx, "Marks");
    }
}
```

A `neutrino::font`, or the `font_id` it converts to, is a font wherever lib_nuklearpp takes one. The engine keeps one Nuklear font per font and text parameters, which measures text with neutrino's `measure`.

### Step 3: A bevelled button, a widget of your own

Windows 3.1's buttons have a black border, a white highlight on the top and left, and a grey shadow on the bottom and right, which sink while the button is held. Nuklear has no such button, so the tutorial makes one. `nkx::custom_widget` takes the row's next cell and reports the mouse on it. Its canvas draws inside the cell, with the origin at the cell's corner:

```cpp
bool bevel_button(nkx::context_ref ctx, const neutrino::atlas_address& icon, std::string_view text) {
    const nkx::custom_widget_result w = nkx::custom_widget(ctx);
    if (w.visible) {
        const nkx::canvas c = w.canvas();
        const float width = w.bounds.w;
        const float height = w.bounds.h;
        const bool down = w.active && w.hovered;
        c.fill_rect(nkx::rect{0, 0, width, height}, win_face);
        c.stroke_rect(nkx::rect{0, 0, width, height}, win_black);
        // A line names the units it covers, as draw_line names pixels: these run along row 1
        // and column 1, and along the last row and column inside the border.
        const color light = down ? win_shadow : win_white;
        c.line(nkx::point{1, 1}, nkx::point{width - 2, 1}, light);
        c.line(nkx::point{1, 1}, nkx::point{1, height - 2}, light);
        if (!down) {
            c.line(nkx::point{1, height - 2}, nkx::point{width - 2, height - 2}, win_shadow);
            c.line(nkx::point{width - 2, 1}, nkx::point{width - 2, height - 2}, win_shadow);
        }
        const float sink = down ? 1.0f : 0.0f;
        c.image(nkx::rect{3 + sink, std::floor((height - 8) / 2) + sink, 8, 8}, icon);
        c.text({.align = nkx::align::left | nkx::align::middle},
               nkx::rect{14 + sink, sink, width - 16, height}, win_black, text);
    }
    return w.clicked;
}
```

- **Units, as pixels are for the painter.** A stroked rectangle's border lies inside the rectangle, one unit wide: on units 0 and `width − 1`. A line names the units it covers, as `draw_line` names pixels. So the highlight runs along row 1 and column 1, just inside the border. At scale 2, every unit is two pixels, and the bevel stays crisp.
- **The icon is an atlas picture, passed as it is.** `c.image` takes an `nkx::image_ref`, which converts from an `atlas_address` through neutrino's `to_nk_image`. The engine gives each picture a small id the first time it is used. When the frame is drawn, it draws the picture as a textured quad, `draw_geometry` on the picture, which also shows a part of one (`picture_part`, `nine_slice`).
- **`w.clicked`** is true on the frame a click completes on the cell, as for Nuklear's own buttons.

The panel uses the button for "Mark here" and for each mark in the list. Nuklear's own widgets take their colours from `.colors`: the name field of step 6 is white with a black border.

The list of marks is a group, which scrolls. Its style is Windows 3.1's while `marks_list` runs: a scroll bar thumb outlined in black, tighter rows, and no room kept for a horizontal scroll bar, which a list whose rows fill its width never shows. Each `nkx::style_override` puts its field back when it goes out of scope, so the rest of the panel keeps the theme's:

```cpp
void marks_list(nkx::context_ref ctx) {
    auto& style = nkx::style(ctx);
    const nkx::style_override thumb_outline(style.scrollv.border_cursor, 1.0f);
    const nkx::style_override thumb_colour(style.scrollv.cursor_border_color, win_black);
    const nkx::style_override bars(style.window.scrollbar_size, nkx::point{8, 0});
    const nkx::style_override padding(style.window.group_padding, nkx::point{2, 2});
    const nkx::style_override spacing(style.window.spacing, nkx::point{4, 2});
    nkx_row(ctx, nkx::remaining_height(ctx), 1) {
        nkx_group(ctx, "marks", nkx::group_flags::border) {
            // ...
        }
    }
}
```

### Step 4: The minimap is a layer

The minimap is drawn by the painter, one pixel per tile, onto a 64 × 48 layer of the scene. The layer is `on_demand`, so it keeps its pixels between frames, and the scene redraws it only when a mark is added. The compositor leaves it out; the panel shows it by its `layer_id`:

```cpp
void minimap(nkx::context_ref ctx) {
    const nkx::custom_widget_result w = nkx::custom_widget(ctx);
    if (w.visible) {
        const nkx::canvas c = w.canvas();
        c.image(nkx::rect{0, 0, columns, rows}, m_minimap);
        const point origin = m_state.view_origin();
        c.stroke_rect(nkx::rect{static_cast <float>(origin.x / tile), static_cast <float>(origin.y / tile),
                                static_cast <float>(map_view_width / tile),
                                static_cast <float>(map_view_height / tile)},
                      win_white);
    }
    if (w.active) {
        const nkx::point at = nkx::input(ctx).mouse_position();
        m_state.go_to({(at.x - w.bounds.x) * tile, (at.y - w.bounds.y) * tile});
    }
}
```

A layer's image is resolved when the frame is drawn, after the scene's `render()`. So a minimap the scene redraws in `render()` shows its new pixels in the same frame. The row gives the minimap cell exactly 64 units, `nkx::px(64)`. The layer's 64 × 48 pixels fill 64 × 48 units, two render pixels each, and stay sharp.

While the mouse button is held on the minimap (`w.active`), the map scrolls to the point under the mouse. `nkx::input(ctx)` reads the UI's input, in UI units.

### Step 5: A compass, drawn by the painter in a widget

Some pictures are easier with the painter than with Nuklear's shapes: a filled disc, a wide line, a needle of two triangles. `ui_frame::draw_in(widget, fn)` calls `fn` at once, during the build. The painter draws into a render target the size of the widget's cell in render pixels, the UI scale applied. The frame then shows the target at the widget's place:

```cpp
const nkx::custom_widget_result compass = nkx::custom_widget(ctx);
ui.draw_in(compass, [this](const rect& cell) { draw_compass(cell, bearing()); });
```

`draw_compass` fills a disc with `fill_polygon(ellipse(...))`, draws four ticks with `draw_line` two pixels wide, and fills the needle's two halves as triangles. The needle points from the middle of the view to the mark you chose. The compass shares the minimap's row, so M hides both.

Inside `fn` only painter calls are allowed: `push_layer`, `pop_layer`, `needs_redraw` and `clear` fail, in a view's build and in `render()` alike. `fn` draws with the scene's painter state without its clip. Its `cell` starts at (0, 0), and its pixels are render pixels, not UI units. The UI keeps the target and reuses it while the cell's size stays the same.

### Step 6: The name field

```cpp
bool commit = false;
nkx_row(ctx, 14, 1) {
    nkx_style_override(nkx::style(ctx).edit.padding, nkx::point{2, 2}) {
        const nkx::edit_result field = nkx::edit(
            ctx, {.flags = nkx::edit_field | nkx::edit_flags::commit_on_enter, .max_length = 8},
            m_name);
        commit = field.committed;
    }
}
```

`nkx::edit` edits `m_name` in place. With `commit_on_enter`, Enter sets `committed` instead of inserting a line, and the button row below marks the spot as a click on "Mark here" does. `max_length` keeps a name as long as a mark's button shows: eight characters.

- **The row height.** A field is its text's height, plus its padding and its border, top and bottom. Nuklear's default padding of 4 units would need a row of 18 units for an 8-unit font; a shorter row would clip the text. The tutorial overrides the padding to 2 for this field only, as Windows 3.1's tight fields have it, and the row is 8 + 2 × 2 + 2 × 1 = 14 units. `nkx_style_override` puts the old value back when its block ends.
- **The keyboard.** A click on the field gives it the keyboard. From then on the engine runs SDL's text input, and the keys are the field's. M types an "m", Escape is the field's, and the arrows move the caret instead of scrolling the map: the scene's snapshot no longer has them. A click anywhere else, the map or a button, takes the keyboard away from the field, and text input stops (but see the note on clicks and frames below).

:::tip[Core fields and toolkit fields]
`nkx::edit` is Nuklear's own field, which suits a game: it lets go of the keyboard at any click elsewhere. The toolkit's `nkx::ui::edit` behaves as a field in a Windows dialog. It keeps the keyboard until Tab, a click or `set_focus()` moves the focus to another control. It also tells the engine where its caret is, so an input method's candidate window opens beside the text. For a core field the platform chooses where that window goes.
:::

The minimap's toggle is a global action of the scene:

```cpp
neutrino::global_action m_toggle_minimap{
    "Minimap", {neutrino::key::m}, [this] { m_state.minimap = !m_state.minimap; }};
```

It fires on M everywhere except while a field has the keyboard. Escape goes back to the launcher's cards: `fixed_update()` pops the scene when its snapshot has Escape pressed. While the field has the keyboard, Escape is the field's and never reaches the snapshot.

### Step 7: An inline window

`render()` may add windows to the frame the views were built into. `WITH_UI(id, ui)` opens a block where `ui` is the frame:

```cpp
WITH_UI(m_ui, ui) {
    info_window(ui);
}
```

The Info window shows the tile under the mouse: its terrain's picture through `nkx::image(ctx, picture)`, an `atlas_address` passed as it is, and its name and coordinates. Inline windows suit debug overlays and quick tools. Views suit the game's own UI, because their clicks change the game's state before drawing.

---

## The engine side

- **Commands, not vertices.** Nuklear can convert its commands into a vertex list for a GPU, with one texture for its font. neutrino instead walks the command list with the painter. Text uses neutrino's own fonts and glyph atlases; images come from any atlas page or layer; one-unit lines match `draw_line`'s pixels. Clip rectangles become the painter's clip.
- **Pixel rules.** A UI unit's fills cover `scale` × `scale` pixels. A stroke of thickness *t* is *t* × `scale` pixels wide. A line's, a curve's, a triangle's or a polygon's runs through the units it names; a rectangle's, a circle's or an arc's lies inside its shape. Text is drawn at the font's scale times the UI scale.
- **The mouse.** An event's window position is mapped to render space, then through the inverse of the UI layer's style (its offset, scale, rotation and flips), and divided by the UI scale. Moving or scaling the UI's layer moves the UI and its mouse together.
- **Claims come from the last frame.** Whether the mouse is over a window, or a field has the keyboard, is what Nuklear knew when it last ended a frame. A UI not drawn in the last frame, such as one under a scene that hides the scenes below, takes nothing. A UI whose scene stops getting input lets go of whatever it held, so no button or key stays stuck.
- **Text input** is started and stopped through SDL after the frame is drawn, never while drawing. For a toolkit field its input-method area is the caret's rectangle, mapped to window pixels. While a field types, an input method's composition events are the UI's too.
- **A device reset.** Atlases are rebuilt under their ids by their producers, so the ids the UI gave pictures stay valid; fonts are atlases too. Layers and `draw_in` targets are drawn again in the next frame.

:::note[Clicks and frames]
Nuklear reads a mouse button once per frame. A text field takes the keyboard, or lets go of it, only if the button is still down when the frame is built. A press and a release that arrive within one frame, such as a very fast touchpad tap at a low frame rate, read as a click that a button sees and a text field does not: the tap neither focuses a field nor takes the keyboard from one.
:::

---

## Build and run

```bash
cmake --build build --target neutrino_tutorials
./build/bin/neutrino_tutorials 14
```

The drawing tutorials run in one program, the launcher ([Running the parts](./index.md#running-the-parts)): `neutrino_tutorials 14` opens this part at once, and Escape goes back to the launcher's cards.

| Input | Action |
|---|---|
| Click the map | Scroll there |
| Click or drag on the minimap | Scroll there |
| Arrows | Scroll (not while the name field has the keyboard) |
| Type a name, then Enter or **Mark here** | Mark the middle of the view |
| Click a mark | Choose it: the compass points to it |
| M | Show or hide the minimap and the compass (types "m" in the field) |
| Escape | Back to the cards (the field's while it has the keyboard) |

---

## Summary

- A scene declares a UI as it declares a layer: `declare_ui(config)` returns an id, `ui(id)` reaches the UI, and the UI is drawn on a layer of its own.
- `ui_config::scale` makes UI units of several render pixels; whole scales keep bitmap fonts and lines crisp.
- A `ui_view`'s `build` describes its windows from the game's state, once per frame, before `render()`; `WITH_UI` adds windows inline in `render()`.
- A new widget is an `nkx::custom_widget` drawn on its canvas; `draw_in` lets the painter draw inside one.
- Atlas pictures, layers and fonts pass straight to lib_nuklearpp's calls.
- What a UI takes never reaches the scene: not its events, not its snapshot. A text field's keys never fire global actions.

Back to the **[Drawing Tutorial overview](./index.md)**, or on to **[Part 15: Meshes and Effects](./15-meshes-and-effects.md)**.
