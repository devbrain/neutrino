---
title: "Case study: a strategy map"
description: Planning the picture of a turn-based strategy game — a scrolling tile map drawn only when the view changes, overlays you can switch off in the compositor, soft fog of war from one small texture, movement ranges, path beads and a pulsing selection, a baked minimap, player colours, and dialogs and a busy spinner over the map.
---

# Case study: a strategy map

A turn-based strategy game: a map of 200 × 150 tiles, 32 pixels each, with terrain, roads, cities in the players' colours, ruins and ports. Armies stand on it. The player selects an army and sees where it can move — a blue tint over the reachable tiles — and the path to the tile under the pointer, as beads with the turns it costs. Unexplored land is black, explored land out of sight is dimmed. A minimap in the corner shows the whole map and the part on screen. Dialogs open over the map; while the computer players think, a spinner turns over it.

The game is modelled on Warlords, which the neutrino author is rebuilding on neutrino. This page plans its picture with the six questions of [Planning a game's picture](./planning-a-games-picture.md).

---

## 1. Resolution

A larger window should show more of the map, not larger tiles. So the game **reflows**: no `logical_size`, and the side panel and minimap are laid out in `on_resize()` from the render size.

```cpp
cfg.width = 1280;
cfg.height = 800;
cfg.high_pixel_density = true;          // sharp text on high-density screens
```

---

## 2. Scenes

| Scene | Flags | Why |
|---|---|---|
| main menu | default | its own picture |
| the map | default | the game |
| a city dialog, the army list | `pauses_below` | the map stops taking input and stays visible, dimmed |
| the busy spinner | `none` | the map keeps animating while the computer players move; the spinner, on top, takes the input, so the player cannot act meanwhile |

The busy spinner shows how flags express intent. The spinner must not stop the map — the armies the computer moves are animated on it — so it has no `pauses_below`; and it must let the map show, so it has no `hides_below`.

---

## 3. What changes how often

A turn-based map is still most of the time. Only the view moves it, and only the game's moves change it.

| Part | Changes | So |
|---|---|---|
| terrain, roads, cities, ruins, ports | when the view scrolls or zooms, or a city changes hands | an on-demand layer: the **terrain** |
| fog of war | when the view moves, or an army explores | one small texture, one pixel a tile, drawn on the **fog** layer |
| armies, the movement range, the path, the selection | every frame: they animate and pulse | an every-frame layer: the **units** |
| the side panel, the minimap frame | on resize | drawn on the **panel** layer every frame; they are few draws |
| the minimap's land | never: the cities are drawn over it live | a texture made once from an image computed on the CPU |

The terrain is the big win. A 1280 × 800 view of 32-pixel tiles is 1000 tiles, with roads and cities more. On an on-demand layer they are drawn when the player scrolls and then copied for as long as the view stays:

```cpp
WITH_LAYER(m_terrain) {
    if (neutrino::needs_redraw(m_terrain) || m_cam != m_terrain_cam || m_map_changed) {
        neutrino::clear();
        neutrino::set_camera(m_cam);
        draw_terrain();                   // the visible tiles only: see the camera below
        m_terrain_cam = m_cam;
        m_map_changed = false;
    }
}
```

`camera` compares with `==`, so the layer knows when the view moved.

---

## 4. What moves together

Each overlay of the map can be switched off — the fog, to look at the land; the range and path, to see the armies — and the map viewer toggles them all. Overlays that are their own layers are switched off **in the compositor**, without redrawing anything:

```cpp
map_scene()
    : m_terrain(declare_layer({.redraw = neutrino::redraw_mode::on_demand})),
      m_fog(declare_layer()),
      m_units(declare_layer()),
      m_panel(declare_layer()) {
    set_compositor([this](neutrino::composition& c) {
        c.draw_layer(m_terrain);
        if (m_show.fog) {
            c.draw_layer(m_fog);
        }
        c.draw_layer(m_units);
        c.draw_layer(m_panel);
    });
}
```

Within the units layer, the order of the code is the order on screen: armies, then the range tint, then the path, then the selection.

---

## 5. The camera

The map is larger than the screen, so it is drawn through a [camera](../concepts/drawing/camera.md), and only the tiles the camera shows are drawn:

```cpp
void map_scene::draw_terrain() {
    const neutrino::world_bounds shown = neutrino::visible_world_bounds(m_cam);
    const int c0 = std::max(0, static_cast <int>(std::floor(shown.min.x / 32.0f)));
    const int r0 = std::max(0, static_cast <int>(std::floor(shown.min.y / 32.0f)));
    const int c1 = std::min(m_map.width() - 1, static_cast <int>(std::floor(shown.max.x / 32.0f)));
    const int r1 = std::min(m_map.height() - 1, static_cast <int>(std::floor(shown.max.y / 32.0f)));
    for (int r = r0; r <= r1; ++r) {
        for (int c = c0; c <= c1; ++c) {
            const neutrino::world_pos at{32.0f * static_cast <float>(c), 32.0f * static_cast <float>(r)};
            neutrino::draw_picture(at, m_tiles.address(m_map.terrain(c, r)));
            if (const auto road = m_map.road(c, r)) {
                neutrino::draw_picture(at, m_tiles.address(*road));          // a second picture in the same cell
            }
        }
    }
    draw_cities(shown);                                                       // 2 × 2 tiles each, in their owners' colours
}
```

- **Dragging pans the map** by the pointer's movement divided by the zoom; the arrow keys step a tile. Both move `m_cam.target` in `fixed_update()`.
- **A click picks a tile** with `to_world_coords(in.pointer().render, m_cam)`.
- **The same camera serves picking and drawing**, so they agree on where a tile is. (The map's layers have no size of their own and are drawn in place. A world on a layer with a size of its own, or one its style places elsewhere, is picked with the scene's `world_under(layer, in.pointer().render, m_cam)`, which undoes the layer's placement first and gives nothing (`std::nullopt`) where the pointer is off the layer: see [The camera](../concepts/drawing/camera.md#between-world-and-screen).)

Shapes take world positions too: at a `world_pos` or `world_bounds`, a fill, a line or a circle goes through the camera the scene set, as a picture does, its widths and radii in world pixels, times the zoom. So an overlay on the map is drawn at a tile's world area:

```cpp
neutrino::world_bounds map_scene::tile_area(int c, int r) {
    const neutrino::world_pos tl{32.0f * static_cast <float>(c), 32.0f * static_cast <float>(r)};
    return {tl, {tl.x + 32.0f, tl.y + 32.0f}};
}
```

What keeps its size on the screen at any zoom — a bead with a number in it, a popup kept inside the window — is placed in render units, at the rectangle the camera shows the tile on:

```cpp
neutrino::render_rect map_scene::tile_on_screen(int c, int r) const {
    const neutrino::render_pos tl = neutrino::to_render_coords(
        neutrino::world_pos{32.0f * static_cast <float>(c), 32.0f * static_cast <float>(r)}, m_cam);
    return {tl.x, tl.y, 32.0f * m_cam.zoom, 32.0f * m_cam.zoom};
}
```

---

## 6. The effects

### Fog of war, soft, in one draw

The fog is a **texture of one pixel per tile**: 200 × 150. A visible tile is transparent, an explored one half-black, an unexplored one black. Drawn stretched over the whole map with linear filtering, the fog's edges blend smoothly across a tile — soft fog, from 30 000 pixels:

```cpp
// when an army moves: write the fog pixels, alpha per tile
m_fog_texture->update(m_fog_pixels);

// render(): stretch it over the map
WITH_LAYER(m_fog) {
    const neutrino::render_pos tl = neutrino::to_render_coords(neutrino::world_pos{0, 0}, m_cam);
    const float scale = 32.0f * m_cam.zoom;
    neutrino::draw_texture(*m_fog_texture,
                           neutrino::render_rect{tl.x, tl.y, scale * 200.0f, scale * 150.0f});
}
```

The texture is made `texture_access::streaming` and `set_filter(texture_filter::linear)`. For hard-edged fog keep it nearest-filtered. A streaming texture comes back empty after a GPU reset — the fog would lift from the whole map — so give it a restorer that writes the pixels again: `m_fog_texture->on_lost([this](neutrino::texture& t) { t.update(m_fog_pixels); });`.

### Movement range and the path

The reachable tiles are tinted blue, at their world areas; the path is beads at the tile centres on screen, each with the turn it is reached on:

```cpp
WITH_LAYER(m_units) {
    neutrino::set_camera(m_cam);
    draw_armies();
    for (const auto& [c, r] : m_reachable) {
        neutrino::draw_rect_fill(tile_area(c, r), neutrino::color{60, 120, 255, 70});
    }
    for (const path_step& s : m_path) {
        const neutrino::render_rect t = tile_on_screen(s.col, s.row);
        const neutrino::point centre{static_cast <int>(t.x + t.w / 2.0f), static_cast <int>(t.y + t.h / 2.0f)};
        neutrino::draw_circle_fill(centre.x, centre.y, 6, s.turn == 1 ? neutrino::colors::white : neutrino::colors::gray);
        neutrino::draw_text(neutrino::point{centre.x, centre.y - 4}, std::to_string(s.turn), m_small,
                            {.color = neutrino::colors::black, .align = neutrino::text_align::center});
    }
    draw_selection();
}
```

### A pulsing selection

A border two world pixels wide, along the tile's edge, whose alpha breathes:

```cpp
void map_scene::draw_selection() {
    const float pulse = 0.6f + 0.4f * std::sin(m_time * 5.0f);
    neutrino::line_params border;
    border.width = 2.0f;
    border.length_gradient = {neutrino::color{255, 230, 0, static_cast <std::uint8_t>(255.0f * pulse)}};
    neutrino::draw_rect(tile_area(m_selected.x, m_selected.y), border);
}
```

### Player colours

Cities and shields are drawn in their owners' colours. Two ways:

- **Tint a mask.** A tint multiplies the whole picture, so split the art: draw the city as it is, then a second picture holding only its coloured parts, in white and grey, tinted: `draw_picture(at, city_flags, {.tint = owner_colour})`. One pair of pictures serves every player.
- **Compose variants once.** When the art is full colour, make a texture per player on first use with `compose()`, painting the player's colour into the marked areas, and keep it. Restore it in `on_lost()` with the same function.

The turn order's shields show the current player full and the others dimmed: `{.tint = neutrino::colors::gray}`.

### The minimap

The minimap is the whole map, one or two pixels a tile, shaded by height. It is computed once on the CPU into an `image` and made a texture with `texture::from_image(bake_minimap(), [this] { return bake_minimap(); })`: the producer computes it again if the GPU loses it. It is drawn every frame with what moves over it:

```cpp
void map_scene::draw_minimap() {
    neutrino::draw_texture(*m_minimap, m_minimap_rect);                         // the baked land
    const float k = static_cast <float>(m_minimap_rect.w) / (200.0f * 32.0f);   // minimap pixels per world pixel
    for (const city& c : m_map.cities()) {
        const float pulse = 0.75f + 0.25f * std::sin(m_time * 3.0f + c.phase);
        neutrino::draw_rect_fill(neutrino::rect{m_minimap_rect.x + static_cast <int>(c.at.x * k) - 2,
                                                m_minimap_rect.y + static_cast <int>(c.at.y * k) - 2, 4, 4},
                                 c.owner_colour * pulse);
    }
    const neutrino::world_bounds shown = neutrino::visible_world_bounds(m_cam);  // the view's rectangle
    neutrino::draw_rect(neutrino::rect{m_minimap_rect.x + static_cast <int>(shown.min.x * k),
                                       m_minimap_rect.y + static_cast <int>(shown.min.y * k),
                                       static_cast <int>(shown.size().x * k),
                                       static_cast <int>(shown.size().y * k)},
                        neutrino::colors::white);
}
```

A click on the minimap is the same scale the other way: `world = (pointer − minimap's corner) / k`, and the camera's target moves there.

`visible_world_bounds` reads the size of the target being drawn. Called on the panel layer, which covers the screen as the map does, it gives the map's view.

### Dialogs over the map

A city dialog is a scene with `pauses_below`. It dims the map with translucent black over the whole screen, then draws itself; see [Panels and menus](../howto/panels-and-menus.md) for the bevelled panel. A signpost popup over a tile is placed above it, below it when it would leave the top of the screen, and clamped to the sides:

```cpp
const neutrino::render_rect t = tile_on_screen(c, r);
const neutrino::dim screen = neutrino::render_size();
int x = static_cast <int>(t.x + t.w / 2.0f) - popup.width / 2;
int y = static_cast <int>(t.y) - popup.height - 4;
if (y < 0) {
    y = static_cast <int>(t.y + t.h) + 4;                    // no room above: below the tile
}
x = std::clamp(x, 0, screen.width - popup.width);
```

### The busy spinner

Twelve spokes round a centre; the leading one bright, each one behind it fainter:

```cpp
void busy_scene::render() {
    const neutrino::dim screen = neutrino::render_size();
    const neutrino::render_pos c{static_cast <float>(screen.width) / 2.0f, static_cast <float>(screen.height) / 2.0f};
    const int lead = static_cast <int>(m_time * 12.0f) % 12;
    neutrino::line_params spoke;
    spoke.width = 4.0f;
    spoke.ends = neutrino::line_end::round;
    for (int i = 0; i < 12; ++i) {
        const float a = static_cast <float>(i) * std::numbers::pi_v <float> / 6.0f;
        const int behind = (lead - i + 12) % 12;
        spoke.length_gradient = {neutrino::color{255, 255, 255, static_cast <std::uint8_t>(255 - behind * 20)}};
        neutrino::draw_line(neutrino::render_pos{c.x + 10.0f * std::cos(a), c.y + 10.0f * std::sin(a)},
                            neutrino::render_pos{c.x + 22.0f * std::cos(a), c.y + 22.0f * std::sin(a)}, spoke);
    }
}
```

---

## What this plan bought

- The terrain is drawn when the view changes; a still map is one copy a frame.
- Overlays switch off in the compositor, with nothing redrawn.
- Fog of war is one small texture, softened by the GPU's filtering.
- Drawing and picking go through one camera, so they never disagree.
- Dialogs and the spinner are scenes; their flags say whether the map stops.

[Planning a game's picture](./planning-a-games-picture.md) · [A brick breaker](./an-arcade-games-picture.md) · [A falling-gem puzzle](./a-puzzle-games-picture.md)
