---
title: Selection and overlays
description: Recipes for drawing over a map — the tile under the mouse, a pulsing selection, marching ants, a drag-select rectangle, a movement path with costs, a movement range tinted on a layer, and a debug overlay toggled by a key.
---

# Selection and overlays

These recipes draw what the player points at and plans over a tile map: the tile under the mouse, the selected thing, a box dragged round units, where a unit will walk and how far it can go, and a debug overlay for the developer. They use the map of [Maps](./maps.md) — `tile_map`, `draw_map`, `visible_tiles` and the terrain atlas — and its camera. Read [The camera](../concepts/drawing/camera.md) and [Shapes and lines](../concepts/drawing/shapes-and-lines.md) first; the last two recipes use [Layers](../concepts/drawing/layers.md).

Each recipe is a whole program, and the code shown is taken from it; each recipe says, before its notes, where the program is and how to open it.

| Recipe | What you get | Tools |
|---|---|---|
| [Highlight the tile under the mouse](#highlight-the-tile-under-the-mouse) | the tile lit, its column, row and terrain shown | `to_world_coords`, `world_bounds`, `to_render_coords` |
| [Pulse a selection](#pulse-a-selection) | a brix-style cursor and a Warlords-style city outline that breathe | `draw_rect`, alpha, `lerp` |
| [March ants round a selection](#march-ants-round-a-selection) | dashes that crawl round a rectangle | `line_style::dashed` with an offset, `draw_rect` with `line_params` |
| [Drag a selection rectangle](#drag-a-selection-rectangle) | a translucent box from press to release, units inside selected | `world_bounds`, `pressed` and `released` |
| [Show a movement path](#show-a-movement-path) | numbered beads with the moves spent, or arrows | `draw_polyline`, `draw_text`, `draw_arrow` |
| [Tint a movement range](#tint-a-movement-range) | the reachable tiles in one even, breathing tint | a layer, `style_of(id).opacity` |
| [Toggle a debug overlay](#toggle-a-debug-overlay) | hitboxes, velocity arrows and a grid on F3 | a layer declared last, `draw_arrow`, dashed lines |

---

## From the screen to a tile and back

Every recipe on a map starts here. A render position becomes a world position through the camera, and a world position becomes a tile by dividing by the tile size; a tile goes back the same way. Keep the two directions in one place, so what is drawn and what is clicked always agree. The recipes keep them in one header, `tutorials/howto/selection_and_overlays/tiles.hh`, with the terrain's move costs of [Show a movement path](#show-a-movement-path):

```cpp
struct tile_pos {
    int col, row;

    friend bool operator==(tile_pos, tile_pos) = default;
};

// The tile under a render position, or nothing off the map.
[[nodiscard]] inline std::optional <tile_pos> tile_at(neutrino::render_pos p, const tile_map& map,
                                                      const neutrino::camera& cam) {
    const neutrino::world_pos w = neutrino::to_world_coords(p, cam);
    const int col = static_cast <int>(std::floor(w.x / tile));
    const int row = static_cast <int>(std::floor(w.y / tile));
    if (col < 0 || row < 0 || col >= map.cols || row >= map.rows) {
        return std::nullopt;
    }
    return tile_pos{col, row};
}

// A block of tiles in the world: the shape calls draw it through the camera.
[[nodiscard]] inline neutrino::world_bounds tile_bounds(tile_pos t, int across = 1) {
    const neutrino::world_pos at{static_cast <float>(t.col * tile), static_cast <float>(t.row * tile)};
    const float side = static_cast <float>(across * tile);
    return {at, {at.x + side, at.y + side}};
}

// Where a block of tiles is on screen: its world square through the camera.
[[nodiscard]] inline neutrino::render_rect tiles_on_screen(tile_pos t, const neutrino::camera& cam, int across = 1) {
    const neutrino::render_pos at = neutrino::to_render_coords(
        neutrino::world_pos{static_cast <float>(t.col * tile), static_cast <float>(t.row * tile)}, cam);
    const float side = static_cast <float>(across * tile) * cam.zoom;
    return {at.x, at.y, side, side};
}

// The centre of a tile on screen.
[[nodiscard]] inline neutrino::render_pos tile_centre(tile_pos t, const neutrino::camera& cam) {
    const neutrino::render_rect r = tiles_on_screen(t, cam);
    return {r.x + r.w / 2.0f, r.y + r.h / 2.0f};
}
```

The shape calls take world positions as pictures do: at a `world_pos` or a `world_bounds`, a fill, a line or a circle goes through the scene's camera (`draw_map` sets it), and its lengths are world pixels, times the zoom, so an outline one world pixel wide is two render pixels wide at zoom 2. An area on the map, such as a highlight or a range, is drawn at its `tile_bounds` and follows the camera exactly as the tiles do. What must keep its size on the screen at any zoom, such as an outline one render pixel wide or a numbered bead, is drawn at render coordinates: `tiles_on_screen` and `tile_centre` put a tile there through the same camera.

---

## Highlight the tile under the mouse

![The map at twice the size, a lake at the top, grass, forest, hills and a few mountains; one forest tile on the lake's shore is lit white, and a label reads "51, 19: forest"](/img/howto/selection-and-overlays/hover.png)

**The problem.** Warlords picks its cursor and its tooltip by the tile under the mouse, and many strategy games light that tile. The mouse is in render units; the map is in tiles, seen through a camera that scrolls and zooms.

**The idea.**

- In `fixed_update()`, `tile_at` turns the pointer into a tile, or nothing when the pointer is off the window or off the map.
- In `render()`, the tile's world area gets a translucent white fill through the camera, and `tiles_on_screen` gives the rectangle for a white outline one render pixel wide.

**The code.**

```cpp
// The terrains' names, in the order of the enum.
constexpr std::array <const char*, 5> terrain_names{"water", "grass", "forest", "hills", "mountains"};

class hover_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            m_hover = in.pointer().on_screen ? tile_at(in.pointer().render, m_map, m_cam) : std::nullopt;
        }

        void render() override {
            draw_map(m_map, m_terrain, m_cam);
            if (m_hover) {
                neutrino::draw_rect_fill(tile_bounds(*m_hover), neutrino::color{255, 255, 255, 70});
                neutrino::draw_rect(tiles_on_screen(*m_hover, m_cam), neutrino::colors::white);

                const terrain under = m_map.at(m_hover->col, m_hover->row);
                const std::string label = std::to_string(m_hover->col) + ", " + std::to_string(m_hover->row) +
                                          ": " + terrain_names[static_cast <std::size_t>(under)];
                neutrino::draw_rect_fill(neutrino::rect{8, 8, 160, 20}, neutrino::color{0, 0, 0, 170});
                neutrino::draw_text(neutrino::point{14, 14}, label, m_font);
            }
        }

    private:
        tile_map m_map = make_map(96, 64);
        neutrino::atlas m_terrain =
            neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                    neutrino::texture_filter::nearest, terrain_pictures);
        neutrino::camera m_cam{.target = {800.0f, 330.0f}, .zoom = 2.0f};
        std::optional <tile_pos> m_hover;
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
};
```

The full source is `tutorials/howto/selection_and_overlays/hover.cc`; `neutrino_howto 41` opens it, and Escape goes back to the cards.

**Notes.**

- Check `on_screen`: it is false when the window does not have the mouse and when another scene covers this one, and the position is then no place on the map ([Input](../concepts/input.md)).
- `to_world_coords` in `fixed_update()` centres on the middle of the render area. That is right for a map drawn on the scene's picture or on a layer without a size of its own. For a map on a layer with its own size, or one its style places on part of the screen, find the world point with the scene's `world_under(layer, p, cam)` instead, and divide it by the tile size as `tile_at` does: it undoes the layer's placement first, and gives nothing where `p` is off the layer ([The camera](../concepts/drawing/camera.md#between-world-and-screen)).
- In a scene that scrolls, find the tile after moving the camera in the same step, or the highlight trails the scroll by a step.
- Clicks on units and cities hit-test with `tile_at` too. Do not repeat the division in each, or one of them will round differently.

---

## Pulse a selection

![A puzzle board of coloured gems with a yellow cursor round one cell, beside three cities on grass, the middle one in a two-pixel pale gold outline](/img/howto/selection-and-overlays/pulsing-selection.png)

**The problem.** A selection that sits still is easy to miss. Brix's cursor breathes: three nested rectangles round the cell, the outer one fading in while the inner one fades out. Warlords outlines the selected city, two tiles square, with a 2-pixel frame.

**The idea.**

- One wave, 0 to 1 and back every 0.8 seconds, from the scene's clock: `0.5 + 0.5 sin(2πt / 0.8)`.
- **Brix's cursor:** the outer rectangle's alpha is the wave, the inner's is one minus the wave, the middle stays solid. The glow seems to move in and out while the cursor's size never changes.
- **Warlords' outline:** two rectangles, one pixel apart, in one colour that the wave moves between gold and white with `neutrino::lerp`.

**The code.** `draw_board()` and `draw_cities()` draw the board's gems and the three cities with rectangles, lines and triangles; they are left out here.

```cpp
// Brix's cursor: three rectangles round the cell; the outer and the inner fade in opposite phase.
void draw_pulsing_cursor(neutrino::rect cell, float seconds, neutrino::color c) {
    // 0..1 and back, every 0.8 s.
    const float wave = 0.5f + 0.5f * std::sin(seconds * 2.0f * std::numbers::pi_v <float> / 0.8f);
    const auto faded = [c](float a) {
        return neutrino::color{c.r, c.g, c.b, static_cast <std::uint8_t>(255.0f * a)};
    };
    neutrino::draw_rect(neutrino::rect{cell.x - 2, cell.y - 2, cell.w + 4, cell.h + 4}, faded(wave));
    neutrino::draw_rect(neutrino::rect{cell.x - 1, cell.y - 1, cell.w + 2, cell.h + 2}, c);
    neutrino::draw_rect(cell, faded(1.0f - wave));
}

// Warlords' city selection: a 2-pixel outline, two nested rectangles.
void draw_selection_outline(neutrino::rect r, neutrino::color c) {
    neutrino::draw_rect(r, c);
    neutrino::draw_rect(neutrino::rect{r.x + 1, r.y + 1, r.w - 2, r.h - 2}, c);
}

class pulsing_selection_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            m_time += dt.count();
        }

        void render() override {
            draw_board();
            draw_pulsing_cursor(neutrino::rect{board.x + 3 * cell, board.y + 4 * cell, cell, cell}, m_time,
                                neutrino::colors::yellow);

            draw_cities();
            // The selected city, two tiles by two: its outline brightens and dims with the same wave.
            const float wave = 0.5f + 0.5f * std::sin(m_time * 2.0f * std::numbers::pi_v <float> / 0.8f);
            draw_selection_outline(neutrino::rect{city_x[1], city_y, city_size, city_size},
                                   neutrino::lerp(neutrino::colors::gold, neutrino::colors::white, wave));
        }

    private:
        static constexpr int cell = 24;
        static constexpr neutrino::rect board{40, 60, 8 * cell, 10 * cell};
        static constexpr int city_size = 64;
        static constexpr std::array <int, 3> city_x{360, 440, 520};
        static constexpr int city_y = 150;

        // ... the gems, draw_board(), draw_cities() and the cities' pictures ...

        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/selection_and_overlays/pulsing_selection.cc`; `neutrino_howto 42` opens it, and Escape goes back to the cards.

**Notes.**

- The clock is the scene's, advanced in `fixed_update()`: a paused scene stops pulsing with everything else.
- The outline is drawn after the cities, so nothing covers it. On a map, take the rectangle from `tiles_on_screen(city, m_cam, 2)` and it follows the camera.
- `draw_rect` with a `rect` draws whole pixels, crisp at any alpha. A `render_rect` from the camera can have fractions; at a zoom that is not a whole number, round it to a `rect` first if the 1-pixel lines must stay sharp.
- Brix's wave is a triangle, not a sine, and its cursor turns white while a gem is held: pass another `c` for that state.
- A thicker outline is one call: `draw_rect(r, {.width = 4.0f, .width_gradient = {colour}})` draws its border with a wide line, grown to both sides of the edge, the corners joined.

---

## March ants round a selection

![A dashed black-and-white rectangle drawn over the map, across the end of a lake and the forest below it](/img/howto/selection-and-overlays/marching-ants.png)

**The problem.** A paint program's selection: black dashes on white that crawl round the rectangle.

**The idea.** The painter draws dashed lines ([The line style](../concepts/drawing/painter.md#the-line-style)), and a line style's `offset` says how far into its pattern a line starts. Change it every frame and the dashes move along the line.

- `draw_rect(r, line_params{})` draws the border as one closed line, clockwise from the top-left corner, dashed once round in the painter's line style.
- `line_style::dashed(dash, gap, offset)` starts the line `offset` pixels into its pattern, taken modulo the period. Raising the offset moves the dashes back toward the line's start, so an offset of `-along` moves them `along` pixels clockwise.
- Where the line closes, the pattern must meet itself: a dash cut short there would flicker as the ants move. Choose a period that fits the perimeter a whole number of times, close to 8 pixels.
- Draw a white rectangle first, then the black dashes over it.

**The code.**

```cpp
// Black dashes marching clockwise round r over a white line; `along` moves them.
void draw_marching_ants(neutrino::rect r, int along) {
    const int perimeter = 2 * (r.w - 1) + 2 * (r.h - 1);
    // A period that fits the perimeter a whole number of times, so the dashes meet where the
    // line closes.
    const float length = static_cast <float>(perimeter);
    const float period = length / std::max(1.0f, std::round(length / 8.0f));
    neutrino::draw_rect(r, neutrino::colors::white);
    WITH_STATE() {
        neutrino::set_draw_color(neutrino::colors::black);
        // A larger offset moves the dashes back toward the start: -along moves them on.
        const float offset = -static_cast <float>(along);
        neutrino::set_line_style(neutrino::line_style::dashed(period / 2.0f, period / 2.0f, offset));
        neutrino::draw_rect(r, neutrino::line_params{});
    }
}
```

In the scene, `render()` draws the map and calls it with the scene's clock, which `fixed_update()` advances — 20 pixels a second:

```cpp
        void render() override {
            draw_map(m_map, m_terrain, m_cam);
            draw_marching_ants(neutrino::rect{150, 90, 260, 150}, static_cast <int>(m_time * 20.0f));
        }
```

The full source is `tutorials/howto/selection_and_overlays/marching_ants.cc`; `neutrino_howto 43` opens it, and Escape goes back to the cards.

**Notes.**

- `WITH_STATE()` puts the colour and the line style back after the block, so the next draw is solid again.
- The rectangle has a perimeter of 816 pixels here, so the period is 816 / 102 = 8 exactly. For a perimeter that is not a multiple of 8, the period stretches or shrinks a little: by at most half a pixel for any rectangle 16 × 16 or larger.
- `along` counts whole pixels, so the dashes step one pixel at a time, as a paint program's do.
- The offset is taken modulo the period, so `along` can grow with the clock for as long as the selection lasts, and a negative offset is as good as a positive one.
- To march the other way, pass a decreasing `along`, or use `along` itself as the offset.
- A dashed line at world positions, drawn through the camera, has its dash, gap and offset in world pixels, times the zoom.

---

## Drag a selection rectangle

![The map with twelve blue unit markers; a translucent blue box covers nine of them, each ringed in yellow](/img/howto/selection-and-overlays/drag-select.png)

**The problem.** A real-time strategy game selects units by dragging a box round them: press, drag, release. The arrow keys can scroll the map in the middle of the drag.

**The idea.**

- On `pressed`, store the anchor **in world coordinates**. The corner where the drag began belongs to the map: if the map scrolls under the mouse, that corner scrolls with it, and the box keeps covering what the player started it on. An anchor in screen coordinates would stay put on screen while the units slid out from under it.
- The far corner is the mouse, converted to the world every frame.
- On `released`, select the units inside the box; until then, ring the units that the box would select.
- Draw the box at its world bounds, through the camera: a translucent fill and an outline. The units are drawn at their world positions the same way.

**The code.**

```cpp
class drag_select_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            const neutrino::pointer_state& pointer = in.pointer();

            // The arrow keys scroll, also in the middle of a drag.
            const float step = 300.0f * dt.count() / m_cam.zoom;
            if (in.held(neutrino::key::left)) {
                m_cam.target.x -= step;
            }
            if (in.held(neutrino::key::right)) {
                m_cam.target.x += step;
            }
            if (in.held(neutrino::key::up)) {
                m_cam.target.y -= step;
            }
            if (in.held(neutrino::key::down)) {
                m_cam.target.y += step;
            }

            // The pointer counts only while it is on the screen: a scene covered by an overlay
            // gets none, and no release either, so a drag whose button is up is over.
            if (pointer.on_screen) {
                m_mouse = pointer.render;
            }
            if (in.pressed(neutrino::mouse_button::left) && pointer.on_screen) {
                m_anchor = neutrino::to_world_coords(m_mouse, m_cam);   // in the world: it scrolls with the map
            }
            if (m_anchor && !in.held(neutrino::mouse_button::left) && !in.released(neutrino::mouse_button::left)) {
                m_anchor.reset();
            }
            if (in.released(neutrino::mouse_button::left) && m_anchor) {
                const neutrino::world_bounds box = drag_box();
                for (unit& u : m_units) {
                    u.selected = box.contains(u.at);
                }
                m_anchor.reset();
            }
        }

        void render() override {
            draw_map(m_map, m_terrain, m_cam);
            const std::optional <neutrino::world_bounds> box =
                m_anchor ? std::optional <neutrino::world_bounds>(drag_box()) : std::nullopt;
            for (const unit& u : m_units) {
                const bool marked = box ? box->contains(u.at) : u.selected;
                if (marked) {
                    neutrino::draw_circle(u.at, 10.0f, neutrino::colors::yellow);
                }
                neutrino::draw_circle_fill(u.at, 6.0f, neutrino::colors::black);
                neutrino::draw_circle_fill(u.at, 5.0f, neutrino::color{70, 120, 240, 255});
            }
            if (box) {
                neutrino::draw_rect_fill(*box, neutrino::color{90, 170, 255, 50});
                neutrino::draw_rect(*box, neutrino::color{150, 200, 255, 255});
            }
        }

    private:
        struct unit {
            neutrino::world_pos at;
            bool selected = false;
        };

        // The box from the anchor to the mouse, in the world, whichever way it was dragged.
        [[nodiscard]] neutrino::world_bounds drag_box() const {
            const neutrino::world_pos a = *m_anchor;
            const neutrino::world_pos b = neutrino::to_world_coords(m_mouse, m_cam);
            return {{std::min(a.x, b.x), std::min(a.y, b.y)}, {std::max(a.x, b.x), std::max(a.y, b.y)}};
        }

        tile_map m_map = make_map(96, 64);
        neutrino::atlas m_terrain =
            neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                    neutrino::texture_filter::nearest, terrain_pictures);
        neutrino::camera m_cam{.target = {800.0f, 330.0f}, .zoom = 1.0f};
        std::vector <unit> m_units{{{580, 340}}, {{650, 370}}, {{720, 330}}, {{790, 380}}, {{860, 350}},
                                   {{600, 430}}, {{680, 450}}, {{770, 440}}, {{850, 460}}, {{680, 250}},
                                   {{1000, 380}}, {{1070, 470}}};
        std::optional <neutrino::world_pos> m_anchor;
        neutrino::render_pos m_mouse{};
};
```

The full source is `tutorials/howto/selection_and_overlays/drag_select.cc`; `neutrino_howto 44` opens it, and Escape goes back to the cards.

**Notes.**

- `drag_box()` takes the minimum and maximum of each axis, so a drag up and to the left works like one down and to the right.
- A press and a release in the same place make a box of no size. Treat a box under a few pixels on screen as a click: select the unit under the mouse instead.
- At world positions, the radii and the outlines are world pixels: zoomed in, the markers and the box's outline grow with the map. For markers of one size at any zoom, draw them at `to_render_coords(u.at, m_cam)`, as the beads of the next recipe are.
- In screen space is right when nothing under the box can move during the drag: icons in an inventory, files in a list. Store the anchor as a `render_pos` then and skip the conversions.
- With layers, draw the box on a layer above the units; here the box is drawn last, which is enough.

---

## Show a movement path

![A line of eight numbered beads from a blue unit, the moves spent from 3 to 15 over a mountain, hills, forest and grass, white up to 8 and red past it; a second unit has a path of four yellow arrows](/img/howto/selection-and-overlays/movement-path.png)

**The problem.** Warlords' design shows where a unit will walk before it goes: a numbered bead on each step with the moves spent so far. Here the beads also turn red past what the unit can spend this turn. Other games draw arrows from tile to tile.

**The idea.**

- The path is a list of tiles from the game's path finder; the first is where the unit stands. The drawing only reads it.
- **Beads:** a dark line through the tile centres, then on each step a disc with the cumulative cost written in it. The cost of a step is the terrain's cost of the tile entered.
- **Arrows:** `draw_arrow` from each centre to the next, shortened by a fifth at each end so the arrows do not touch.
- Both turn tiles into screen positions with `tile_centre`, so the path follows the camera.

**The code.** What a step costs is in `tiles.hh`, beside the functions of [From the screen to a tile and back](#from-the-screen-to-a-tile-and-back), as [the next recipe](#tint-a-movement-range) spends the same costs:

```cpp
// What a step onto a tile costs; 0: it cannot be entered.
[[nodiscard]] inline int move_cost(terrain t) {
    static constexpr std::array <int, 5> cost{0, 1, 2, 2, 3};
    return cost[static_cast <std::size_t>(t)];
}
```

The beads, the arrows, a stand-in for the path finder and the scene:

```cpp
// Beads on the path's tiles, each with the moves spent so far; white while the unit can pay,
// red past that. path[0] is where the unit stands.
void draw_path_beads(std::span <const tile_pos> path, const tile_map& map, const neutrino::camera& cam,
                     int moves, neutrino::font_id font) {
    std::vector <neutrino::render_pos> centres;
    for (tile_pos t : path) {
        centres.push_back(tile_centre(t, cam));
    }
    neutrino::draw_polyline(centres, {.width = 3.0f,
                                      .width_gradient = {neutrino::color{0, 0, 0, 140}},
                                      .corners = neutrino::line_corner::round});

    int spent = 0;
    for (std::size_t i = 1; i < path.size(); ++i) {
        spent += move_cost(map.at(path[i].col, path[i].row));
        const neutrino::color bead = spent <= moves ? neutrino::colors::white : neutrino::color{235, 70, 60, 255};
        neutrino::draw_circle_fill(centres[i], 10.0f, neutrino::colors::black);
        neutrino::draw_circle_fill(centres[i], 9.0f, bead);
        const neutrino::point text{static_cast <int>(centres[i].x), static_cast <int>(centres[i].y) - 3};
        neutrino::draw_text(text, std::to_string(spent), font,
                            {.color = neutrino::colors::black, .align = neutrino::text_align::center});
    }
}

// The same path as arrows from tile to tile.
void draw_path_arrows(std::span <const tile_pos> path, const neutrino::camera& cam) {
    for (std::size_t i = 1; i < path.size(); ++i) {
        const neutrino::render_pos from = tile_centre(path[i - 1], cam);
        const neutrino::render_pos to = tile_centre(path[i], cam);
        // Start and stop short of the centres, so arrows in a row do not touch.
        const float dx = (to.x - from.x) * 0.2f;
        const float dy = (to.y - from.y) * 0.2f;
        const neutrino::render_pos start{from.x + dx, from.y + dy};
        const neutrino::render_pos end{to.x - dx, to.y - dy};
        neutrino::draw_arrow(start, end, 7.0f, 30.0f, 2.0f, neutrino::colors::yellow);
    }
}

// A stand-in for the game's path finder: diagonal steps, then straight ones.
[[nodiscard]] std::vector <tile_pos> straight_path(tile_pos from, tile_pos to) {
    std::vector <tile_pos> path{from};
    tile_pos at = from;
    while (at != to) {
        at.col += (to.col > at.col) - (to.col < at.col);
        at.row += (to.row > at.row) - (to.row < at.row);
        path.push_back(at);
    }
    return path;
}

class path_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            if (!in.pointer().on_screen) {
                return;                                      // no mouse, or a scene covers this one
            }
            const std::optional <tile_pos> target = tile_at(in.pointer().render, m_map, m_cam);
            if (target && target != m_target) {              // only when the mouse enters another tile
                m_target = target;
                m_path = straight_path(m_unit, *target);
            }
        }

        void render() override {
            draw_map(m_map, m_terrain, m_cam);
            draw_path_beads(m_path, m_map, m_cam, 8, m_font);
            draw_path_arrows(m_other_path, m_cam);
            draw_unit(m_unit);
            draw_unit(m_other_path.front());
        }

    private:
        void draw_unit(tile_pos t) const {
            const neutrino::render_rect r = tiles_on_screen(t, m_cam);
            const neutrino::render_rect body{r.x + 6, r.y + 6, r.w - 12, r.h - 12};
            neutrino::draw_rect_fill(body, neutrino::color{70, 120, 240, 255});
            neutrino::draw_rect(body, neutrino::colors::black);
        }

        tile_map m_map = make_map(96, 64);
        neutrino::atlas m_terrain =
            neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                    neutrino::texture_filter::nearest, terrain_pictures);
        neutrino::camera m_cam{.target = {800.0f, 330.0f}, .zoom = 2.0f};
        tile_pos m_unit{41, 24};
        std::optional <tile_pos> m_target;
        std::vector <tile_pos> m_path{m_unit};
        std::vector <tile_pos> m_other_path = straight_path({58, 24}, {54, 20});
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
};
```

The full source is `tutorials/howto/selection_and_overlays/movement_path.cc`; `neutrino_howto 45` opens it, and Escape goes back to the cards.

**Notes.**

- The line's colour is its `width_gradient`: one colour is the whole line. A translucent line under opaque beads reads as a trail without hiding the terrain.
- A text's `y` is its top, and `text_align::center` centres it across only: the `- 3` centres the 8 × 8 font's digits down the bead.
- Path finding is the game's business; [the next recipe](#tint-a-movement-range) has a Dijkstra over the same `move_cost`, which, with a parent kept per tile, also gives the cheapest path to every tile in range. The stand-in here does not: it walks into water too, where a step costs nothing.
- The path is recomputed only when the mouse enters another tile, `m_target`: a real path finder costs more than a step should spend on an unchanged answer.

---

## Tint a movement range

![A blue-tinted region of grass, forest, hills and one mountain round a gold unit, with a pale blue border round its edge; a lake stops it on the right](/img/howto/selection-and-overlays/movement-range.png)

**The problem.** Warlords' design tints blue the tiles a unit can reach this turn. Drawing each tile translucent works, but where two draws overlap the tint doubles, and fading the range means changing the alpha of every draw.

**The idea.**

- **A layer for the range.** Draw the reachable tiles into it **opaque**, at their world areas, and let the layer's `opacity` make the whole range one even tint. Fading or pulsing it is one number in `style_of(m_range)`, changed in `fixed_update()`; nothing is redrawn for it.
- **The border on a layer above,** at full strength: a 2-pixel edge on each side of a tile in range whose neighbour is not.
- **The tiles in range** come from a Dijkstra over the terrain's move costs, run once when the unit is selected. Drawing only reads the result, for the tiles in view.

**The code.**

```cpp
// The tiles a unit at `from` reaches with `moves` to spend: Dijkstra over move_cost().
[[nodiscard]] std::vector <bool> reachable(const tile_map& map, tile_pos from, int moves) {
    std::vector <int> best(map.cells.size(), moves + 1);
    using entry = std::pair <int, tile_pos>;   // moves spent, tile
    const auto later = [](const entry& a, const entry& b) { return a.first > b.first; };
    std::priority_queue <entry, std::vector <entry>, decltype(later)> open(later);
    best[static_cast <std::size_t>(from.row * map.cols + from.col)] = 0;
    open.push({0, from});
    while (!open.empty()) {
        const auto [spent, at] = open.top();
        open.pop();
        if (spent > best[static_cast <std::size_t>(at.row * map.cols + at.col)]) {
            continue;
        }
        for (const tile_pos step : {tile_pos{at.col + 1, at.row}, tile_pos{at.col - 1, at.row},
                                    tile_pos{at.col, at.row + 1}, tile_pos{at.col, at.row - 1}}) {
            if (step.col < 0 || step.row < 0 || step.col >= map.cols || step.row >= map.rows) {
                continue;
            }
            const int cost = move_cost(map.at(step.col, step.row));
            const std::size_t i = static_cast <std::size_t>(step.row * map.cols + step.col);
            if (cost > 0 && spent + cost < best[i]) {
                best[i] = spent + cost;
                open.push({spent + cost, step});
            }
        }
    }
    std::vector <bool> out(best.size());
    for (std::size_t i = 0; i < best.size(); ++i) {
        out[i] = best[i] <= moves;
    }
    return out;
}

class range_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            m_time += dt.count();
            // The tint breathes between 35 % and 55 %.
            style_of(m_range).opacity = 0.45f + 0.1f * std::sin(m_time * 3.0f);
        }

        void render() override {
            WITH_LAYER(m_world) {
                draw_map(m_map, m_terrain, m_cam);
            }
            WITH_LAYER(m_range) {
                // Opaque tiles: the layer's opacity makes the whole range one even tint.
                for_each_reachable([](tile_pos t) {
                    neutrino::draw_rect_fill(tile_bounds(t), neutrino::color{40, 110, 255, 255});
                });
            }
            WITH_LAYER(m_marks) {
                // The range's border, at full strength: a line on each side that leads out of it.
                for_each_reachable([this](tile_pos t) {
                    const neutrino::render_rect r = tiles_on_screen(t, m_cam);
                    const neutrino::color edge{160, 210, 255, 255};
                    if (!in_range({t.col, t.row - 1})) {
                        neutrino::draw_rect_fill(neutrino::render_rect{r.x, r.y, r.w, 2.0f}, edge);
                    }
                    if (!in_range({t.col, t.row + 1})) {
                        neutrino::draw_rect_fill(neutrino::render_rect{r.x, r.y + r.h - 2.0f, r.w, 2.0f}, edge);
                    }
                    if (!in_range({t.col - 1, t.row})) {
                        neutrino::draw_rect_fill(neutrino::render_rect{r.x, r.y, 2.0f, r.h}, edge);
                    }
                    if (!in_range({t.col + 1, t.row})) {
                        neutrino::draw_rect_fill(neutrino::render_rect{r.x + r.w - 2.0f, r.y, 2.0f, r.h}, edge);
                    }
                });
                const neutrino::render_rect r = tiles_on_screen(m_unit, m_cam);
                const neutrino::render_rect body{r.x + 6, r.y + 6, r.w - 12, r.h - 12};
                neutrino::draw_rect_fill(body, neutrino::color{240, 200, 60, 255});
                neutrino::draw_rect(body, neutrino::colors::black);
            }
        }

    private:
        [[nodiscard]] bool in_range(tile_pos t) const {
            return t.col >= 0 && t.row >= 0 && t.col < m_map.cols && t.row < m_map.rows &&
                   m_reach[static_cast <std::size_t>(t.row * m_map.cols + t.col)];
        }

        // Calls f for each tile in range that the camera shows.
        template<typename F>
        void for_each_reachable(F f) const {
            const tile_span span = visible_tiles(m_map, m_cam);
            for (int r = span.r0; r <= span.r1; ++r) {
                for (int c = span.c0; c <= span.c1; ++c) {
                    if (in_range({c, r})) {
                        f(tile_pos{c, r});
                    }
                }
            }
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_range = declare_layer({.style = {.opacity = 0.45f}});
        neutrino::layer_id m_marks = declare_layer();

        tile_map m_map = make_map(96, 64);
        neutrino::atlas m_terrain =
            neutrino::atlas::create(terrain_pictures(), neutrino::atlas_texture_format::rgba,
                                    neutrino::texture_filter::nearest, terrain_pictures);
        neutrino::camera m_cam{.target = {712.0f, 328.0f}, .zoom = 2.0f};
        tile_pos m_unit{44, 21};
        std::vector <bool> m_reach = reachable(m_map, m_unit, 7);
        float m_time = 0.0f;
};
```

The full source is `tutorials/howto/selection_and_overlays/movement_range.cc`; `neutrino_howto 46` opens it, and Escape goes back to the cards.

**Notes.**

- The starting opacity is declared with the layer, `declare_layer({.style = {.opacity = 0.45f}})`; `fixed_update()` changes it through `style_of` from then on.
- The units go above the range, as the gold unit is here on `m_marks`: a unit drawn in the range layer would be tinted with it.
- Here the unit's 7 moves reach 58 tiles: forest and hills cost 2 and the mountain 3, so the range reaches further over grass, and the lake, which cannot be entered, cuts it off.
- `style_of(m_range).blend = neutrino::blend_mode::mul` with a light blue such as `{150, 190, 255}` multiplies instead: the range reads as a shade, every detail of the terrain kept, but dark tiles in it barely change. See [Blend modes of layers](../concepts/drawing/colour-and-blending.md#blend-modes-of-layers).
- Several ranges — yours in blue, an enemy's in red — are one layer each, each with its own opacity.
- `reachable` keeps the cost of the cheapest route to every tile in `best`. Keep a parent per tile as well, and the path to any tile in range is there for [the beads](#show-a-movement-path).

---

## Toggle a debug overlay

![Five coloured balls on a dark background, each in a green hitbox with an orange arrow for its velocity, over a faint dashed grid; text reads "F3 debug: 5 bodies"](/img/howto/selection-and-overlays/debug-overlay.png)

**The problem.** While building a game you want to see what the code sees: the hitboxes, where each body is heading, a grid to judge distances. It must sit over everything, cost nothing when it is off, and come and go with a key.

**The idea.**

- **A layer of its own, declared last.** Declaration order is the z-order, so the overlay is on top of every layer the scene has, whatever order `render()` draws them in.
- **F3 flips a flag.** When the flag is off, the layer is not pushed; an every-frame layer that is not pushed has no content, and the compositor leaves it out.
- **Draw it all in one push.** The overlay is drawn in one block after the world, not body by body inside the world's drawing: every push of another layer ends the renderer's batch of draws.
- **The shapes:** `draw_rect` for a hitbox, `draw_arrow` for a velocity a quarter of a second ahead, `draw_cross` for the centre, dashed `draw_line`s for the grid.

**The code.**

```cpp
class debug_overlay_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            if (in.pressed(neutrino::key::f3)) {
                m_debug = !m_debug;
            }
            for (ball& b : m_balls) {
                b.at += b.velocity * dt.count();
                // Bounce off the edges: turn back only when moving out.
                if ((b.at.x < b.radius && b.velocity.x < 0) || (b.at.x > 640.0f - b.radius && b.velocity.x > 0)) {
                    b.velocity.x = -b.velocity.x;
                }
                if ((b.at.y < b.radius && b.velocity.y < 0) || (b.at.y > 360.0f - b.radius && b.velocity.y > 0)) {
                    b.velocity.y = -b.velocity.y;
                }
            }
        }

        void render() override {
            WITH_LAYER(m_world) {
                neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::color{24, 28, 40, 255});
                for (const ball& b : m_balls) {
                    neutrino::draw_circle_fill(b.at, b.radius, b.colour);
                }
            }
            if (m_debug) {
                WITH_LAYER(m_overlay) {
                    draw_debug();
                }
            }
        }

    private:
        struct ball {
            neutrino::render_pos at;
            neutrino::render_delta velocity;   // render units a second
            float radius;
            neutrino::color colour;
        };

        void draw_debug() const {
            WITH_STATE() {
                // A grid of dashed lines every 40 units.
                neutrino::set_line_style(neutrino::line_style::dashed(2.0f, 4.0f));
                const neutrino::color faint{255, 255, 255, 40};
                for (int x = 0; x < 640; x += 40) {
                    neutrino::draw_line(neutrino::point{x, 0}, neutrino::point{x, 359}, faint);
                }
                for (int y = 0; y < 360; y += 40) {
                    neutrino::draw_line(neutrino::point{0, y}, neutrino::point{639, y}, faint);
                }
                neutrino::set_line_style(neutrino::line_style::solid());

                for (const ball& b : m_balls) {
                    // The hitbox, the velocity (a quarter of a second ahead) and the centre.
                    const float r = b.radius;
                    const neutrino::render_rect hitbox{b.at.x - r, b.at.y - r, 2 * r, 2 * r};
                    neutrino::draw_rect(hitbox, neutrino::colors::lime_green);
                    const neutrino::render_pos ahead = b.at + b.velocity * 0.25f;
                    neutrino::draw_arrow(b.at, ahead, 6.0f, 30.0f, 1.0f, neutrino::colors::orange);
                    neutrino::draw_cross(b.at, 3.0f, 1.0f, neutrino::colors::white);
                }
            }
            const std::string count = "F3 debug: " + std::to_string(m_balls.size()) + " bodies";
            neutrino::draw_text(neutrino::point{8, 8}, count, m_font, {.color = neutrino::colors::lime_green});
        }

        neutrino::layer_id m_world = declare_layer();
        neutrino::layer_id m_overlay = declare_layer();   // declared last: over everything
        bool m_debug = false;
        std::vector <ball> m_balls{
            {{100, 80}, {90, 60}, 14, {230, 90, 70, 255}},   {{300, 200}, {-120, 40}, 20, {90, 170, 230, 255}},
            {{500, 120}, {60, -110}, 10, {240, 210, 80, 255}}, {{420, 280}, {-70, -80}, 16, {120, 210, 120, 255}},
            {{180, 260}, {140, -30}, 12, {200, 120, 220, 255}},
        };
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
};
```

The full source is `tutorials/howto/selection_and_overlays/debug_overlay.cc`; `neutrino_howto 47` opens it, and Escape goes back to the cards.

**Notes.**

- `draw_line`, `draw_arrow` and `draw_cross` follow the line style, so the grid's dashes would dash the arrows too. The style goes back to solid before the bodies, and `WITH_STATE()` restores whatever the scene had after the block.
- A velocity is a `render_delta`, an offset per second: `b.velocity * dt.count()` is the step's move, and `b.at + b.velocity * 0.25f` is where the ball will be a quarter of a second on.
- In a game with a camera, draw each hitbox, arrow and cross at the body's world position: `draw_rect` at a `world_bounds`, and `draw_arrow` and `draw_cross` at `world_pos`es, go through the camera, their sizes and widths times the zoom. Lay the grid in world units over `visible_world_bounds` with `draw_line` at `world_pos`es, so it scrolls with the world; its dashes are world pixels too.
- Turn the whole overlay off in release builds with a compile-time flag, so the key does nothing for players.
- The overlay layer, the flag and the drawing can live in a helper class the scenes share; the layer must still be declared by each scene, last.

---

## See also

- [Maps](./maps.md): the map these recipes draw over, scrolling, the minimap, fog and overlays.
- [The camera](../concepts/drawing/camera.md): world positions, render positions and the conversions between them.
- [Shapes and lines](../concepts/drawing/shapes-and-lines.md): rectangles, circles, arrows, crosses, wide lines and polylines.
- [The painter](../concepts/drawing/painter.md): the painter state, the clip and the line style.
- [Layers](../concepts/drawing/layers.md): declaring layers, the style, opacity and blend modes.
- [Input](../concepts/input.md): the pointer, `pressed`, `released` and `held`.
