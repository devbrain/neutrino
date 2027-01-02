---
title: Maps
description: Recipes for a tile map bigger than the screen — culled drawing, scrolling and zooming about the cursor, a baked minimap, fog of war, overlays switched on and off, player colours, and coasts picked from a neighbour mask.
---

# Maps

These recipes draw a strategy map like Warlords': a grid of tiles many screens wide, seen through a camera, with a minimap, fog of war, overlays the player switches, and cities in their owners' colours. They share one map, its pictures and the tile drawing of the first recipe. Read [The camera](../concepts/drawing/camera.md) and [Pictures and textures](../concepts/drawing/pictures-and-textures.md) first; the overlay recipe uses [Layers](../concepts/drawing/layers.md).

Each recipe is a program in `tutorials/howto/maps/`, recipes 31 to 37 of the [How-to launcher](./index.md), and its code below is an excerpt of it.

| Recipe | What you get | Tools |
|---|---|---|
| [Draw a tile map bigger than the screen](#draw-a-tile-map-bigger-than-the-screen) | only the tiles in view are drawn | `camera`, `visible_world_bounds`, `draw_picture` at a `world_pos` |
| [Scroll and zoom the map](#scroll-and-zoom-the-map) | drag, arrow keys, wheel zoom about the cursor | `to_world_coords` |
| [Add a minimap](#add-a-minimap) | the whole map in a corner, the view as a rectangle, click to jump | a target `texture`, `compose`, `on_lost`, the clip |
| [Cover the map with fog of war](#cover-the-map-with-fog-of-war) | unexplored black, explored dimmed, updated only on change | a streaming `texture`, `to_render_coords` |
| [Switch map overlays on and off](#switch-map-overlays-on-and-off) | terrain, cities, fog, ranges, units toggled by keys, fading | declared layers, `style_of(id).opacity`, a compositor |
| [Colour pictures by player](#colour-pictures-by-player) | one picture, any number of players | `quad_params::tint`, `indexed_image_builder`, `palette_builder` |
| [Pick coast tiles from the neighbours](#pick-coast-tiles-from-the-neighbours) | beaches where water meets land | a mask per tile, an atlas address per mask |

---

## The map these recipes share

A map is a grid of terrain, one byte per tile. A tile is 16 world pixels square; the camera decides how many render units that becomes on screen. The map is shared code, in `tutorials/howto/common/map.hh` and `map.cc`: the recipes of this page and of [Selection and overlays](./selection-and-overlays.md) draw it.

```cpp
enum class terrain : std::uint8_t { water, grass, forest, hills, mountains };

constexpr int tile = 16;    // world pixels per tile

struct tile_map {
    int cols = 0;
    int rows = 0;
    std::vector <terrain> cells;    // row by row

    [[nodiscard]] terrain at(int c, int r) const {
        return cells[static_cast <std::size_t>(r * cols + c)];
    }
    [[nodiscard]] float width() const {
        return static_cast <float>(cols * tile);
    }
    [[nodiscard]] float height() const {
        return static_cast <float>(rows * tile);
    }
};

// The game's own: a generator, or a loader of its map files.
[[nodiscard]] tile_map make_map(int cols, int rows);

// One 16 x 16 picture per terrain, in the order of the enum.
[[nodiscard]] neutrino::image_atlas terrain_pictures();
```

`make_map()` generates the map, the same on every run. Value noise gives each tile a height: random values on a coarse grid, blended smoothly between its points, at three sizes added together. Below 0.40 the tile is water, above 0.62 hills and above 0.70 mountains; a second noise plants forests on the plains between. The terrain pictures are five tiles of one sheet, cut in a grid:

```cpp
neutrino::image_atlas terrain_pictures() {
    const neutrino::image sheet = neutrino::load_image(neutrino::program_folder() / "assets" / "terrain.png");
    return neutrino::build_atlas(neutrino::slice_grid(sheet, {.cell = {tile, tile}}));
}
```

Every map scene below holds the map and its pictures as members:

```cpp
tile_map m_map = make_map(96, 64);
neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                    neutrino::atlas_texture_format::rgba,
                                                    neutrino::texture_filter::nearest, terrain_pictures);
```

The pictures are in an `assets` folder shipped beside the program, which `program_folder()` finds wherever the program was started from ([The program's folder](../concepts/game-files.md#the-programs-folder)). `texture_filter::nearest` keeps the pixel art crisp when the camera zooms. The last argument makes the atlas again if the GPU loses it ([When the GPU loses textures](../concepts/drawing/pictures-and-textures.md#when-the-gpu-loses-textures)).

---

## Draw a tile map bigger than the screen

![A map of grass, forest, hills, a few mountain peaks and three lakes at 1.5 times zoom, with a label reading "tiles drawn: 405 of 6144"](/img/howto/maps/map-view.png)

**The problem.** A strategy map like Warlords' is many screens wide: here 96 × 64 tiles, 1536 × 1024 world pixels, on a screen of 640 × 360 render units. Drawing every tile every frame spends most of the work on tiles nobody sees.

**The idea.**

- Tile (c, r) lies at the world position (c × 16, r × 16). The [camera](../concepts/drawing/camera.md) decides which part of the world shows and how large: at zoom 1.5 a tile is 24 render units wide.
- `visible_world_bounds(cam)` is the world rectangle the camera shows on the target being drawn. Divided by the tile size, it gives the first and last column and row in view; clamped to the map, that is the loop.
- Each tile is a `draw_picture` at a `world_pos`, so the camera places and scales it. All the tiles come from one atlas, so SDL merges the whole loop into one GPU call ([What drawing costs](../concepts/drawing/painter.md#what-drawing-costs)).
- `visible_tiles` returns the span as a value, and drawing and the HUD's count use the same numbers. The hit tests of [Selection and overlays](./selection-and-overlays.md) find a tile with the same tile size and camera, `floor` of the world position over the tile, so what is drawn and what is clicked never disagree. Warlords keeps one geometry struct for drawing and hit-testing for the same reason.

**The code.** The span and the drawing are in `map.hh`:

```cpp
// The columns and rows a camera shows, inside the map: first and last, both included.
struct tile_span {
    int c0, r0, c1, r1;

    [[nodiscard]] int count() const {
        return std::max(0, c1 - c0 + 1) * std::max(0, r1 - r0 + 1);
    }
};

[[nodiscard]] tile_span visible_tiles(const tile_map& map, const neutrino::camera& cam);

// Sets the camera and draws the tiles it shows.
void draw_map(const tile_map& map, const neutrino::atlas& pictures, const neutrino::camera& cam);
```

and `map.cc`:

```cpp
tile_span visible_tiles(const tile_map& map, const neutrino::camera& cam) {
    const neutrino::world_bounds shown = neutrino::visible_world_bounds(cam);
    // The first tile holds the view's near edge; the last is the one before its far edge, so a
    // view that ends on a tile's edge leaves that tile out.
    const auto first = [](float w) { return static_cast <int>(std::floor(w / tile)); };
    const auto last = [](float w) { return static_cast <int>(std::ceil(w / tile)) - 1; };
    return {std::max(0, first(shown.min.x)), std::max(0, first(shown.min.y)),
            std::min(map.cols - 1, last(shown.max.x)), std::min(map.rows - 1, last(shown.max.y))};
}

void draw_map(const tile_map& map, const neutrino::atlas& pictures, const neutrino::camera& cam) {
    neutrino::set_camera(cam);
    const tile_span span = visible_tiles(map, cam);
    for (int r = span.r0; r <= span.r1; ++r) {
        for (int c = span.c0; c <= span.c1; ++c) {
            const neutrino::world_pos at{static_cast <float>(c * tile), static_cast <float>(r * tile)};
            neutrino::draw_picture(at, pictures.address(static_cast <std::size_t>(map.at(c, r))));
        }
    }
}
```

The scene draws the map and counts the tiles it drew:

```cpp
class map_view_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
            }
        }

        void render() override {
            draw_map(m_map, m_terrain, m_cam);

            const std::string drawn = "tiles drawn: " + std::to_string(visible_tiles(m_map, m_cam).count()) +
                                      " of " + std::to_string(m_map.cols * m_map.rows);
            neutrino::draw_rect_fill(neutrino::rect{8, 8, 204, 20}, neutrino::color{0, 0, 0, 170});
            neutrino::draw_text(neutrino::point{14, 14}, drawn, m_font);
        }

    private:
        tile_map m_map = make_map(96, 64);
        neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                            neutrino::atlas_texture_format::rgba,
                                                            neutrino::texture_filter::nearest, terrain_pictures);
        neutrino::camera m_cam{.target = {280.0f, 440.0f}, .zoom = 1.5f};
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
};
```

The full source is `tutorials/howto/maps/map_view.cc`; `neutrino_howto 31` opens it, and Escape goes back to the cards.

**Notes.**

- `draw_map` sets the camera as painter state. The label after it is drawn at a `point`, which the camera does not touch, so the HUD needs no reset.
- Use `std::floor` and `std::ceil`, not a plain cast, which rounds towards zero. The first column is clamped to 0 anyway, but the last is not: it is the one before the view's far edge, so a view that ends on a tile's edge leaves that tile out, and one that ends left of the map, at x = −0.5, shows no column.
- Things larger than a tile, such as a city two tiles square, start before the span. Widen the span by their size, or they vanish while their right half is still in view.
- The cull saves nothing when the whole map is in view. At zoom 0.5 the view shows more than half of this map, and most tiles are drawn; when the player zooms out that far, draw the [minimap's](#add-a-minimap) baked picture instead of the tiles.
- `visible_world_bounds` reads the size of the target being drawn, so inside a [layer with a size of its own](../concepts/drawing/layers.md) the cull follows that layer.

---

## Scroll and zoom the map

![The map zoomed in to 1.95 about the mouse, which was on the edge of a range of mountains: a lake, forest, hills and the mountains, with a label reading "zoom 1.95"](/img/howto/maps/scrolling.png)

**The problem.** The player drags the map with the mouse, nudges it with the arrow keys, and zooms with the wheel. A zoom about the screen's centre makes the place the player is looking at slide away; Warlords' map viewer zooms about the cursor instead.

**The idea.** All of it is a change to the camera in `fixed_update()`; `render()` is the previous recipe's `draw_map`.

- **Drag.** The world point under the mouse at the last step must stay under the mouse: move the target by `to_world_coords(last) - to_world_coords(now)`. Both conversions use the current zoom, so a drag works the same at every zoom.
- **Arrow keys.** Divide the speed by the zoom, so the map moves as fast on screen whatever the zoom.
- **Zoom about the cursor.** Take the world point under the cursor, change the zoom, take the world point under the cursor again, and move the target by the difference.
- **Keep the view on the map.** Clamp the target so the view's edges stay inside the map.

**The code.**

```cpp
class map_scroll_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            const neutrino::render_pos mouse = in.pointer().render;

            // Arrow keys: the same speed on screen at every zoom.
            const float step = 400.0f * dt.count() / m_cam.zoom;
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

            // Dragging: the world point under the mouse stays under it.
            if (in.held(neutrino::mouse_button::left)) {
                m_cam.target += neutrino::to_world_coords(m_last_mouse, m_cam) -
                                neutrino::to_world_coords(mouse, m_cam);
            }
            m_last_mouse = mouse;

            // The wheel zooms about the cursor: the world point under it before the zoom is
            // under it after.
            if (in.wheel() != 0) {
                const neutrino::world_pos before = neutrino::to_world_coords(mouse, m_cam);
                m_cam.zoom = std::clamp(m_cam.zoom * std::pow(1.25f, static_cast <float>(in.wheel())), 0.5f, 4.0f);
                m_cam.target += before - neutrino::to_world_coords(mouse, m_cam);
            }

            keep_view_on_map();
        }

        void render() override {
            draw_map(m_map, m_terrain, m_cam);

            char zoom[32];
            std::snprintf(zoom, sizeof zoom, "zoom %.2f", static_cast <double>(m_cam.zoom));
            neutrino::draw_rect_fill(neutrino::rect{8, 8, 92, 20}, neutrino::color{0, 0, 0, 170});
            neutrino::draw_text(neutrino::point{14, 14}, zoom, m_font);
        }

    private:
        // The view stays on the map; a view larger than the map is centred on it.
        void keep_view_on_map() {
            const neutrino::dim size = neutrino::render_size();
            const float half_width = static_cast <float>(size.width) / 2.0f / m_cam.zoom;
            const float half_height = static_cast <float>(size.height) / 2.0f / m_cam.zoom;
            const auto keep = [](float target, float half_view, float extent) {
                return extent > 2.0f * half_view ? std::clamp(target, half_view, extent - half_view)
                                                 : extent / 2.0f;
            };
            m_cam.target.x = keep(m_cam.target.x, half_width, m_map.width());
            m_cam.target.y = keep(m_cam.target.y, half_height, m_map.height());
        }

        tile_map m_map = make_map(96, 64);
        neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                            neutrino::atlas_texture_format::rgba,
                                                            neutrino::texture_filter::nearest, terrain_pictures);
        neutrino::camera m_cam{.target = {1100.0f, 300.0f}, .zoom = 1.0f};
        neutrino::render_pos m_last_mouse{};
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
};
```

The picture is three notches of the wheel, from zoom 1 to 1.25³, with the mouse where the hills meet the mountains.

The full source is `tutorials/howto/maps/scrolling.cc`; `neutrino_howto 32` opens it, and Escape goes back to the cards.

**Notes.**

- The input snapshot gives the pointer in render units already, letterbox and HiDPI accounted for ([Input](../concepts/input.md)). `to_world_coords` outside `render()` centres on the middle of the render area, which is right for a map drawn on the scene's picture or on a layer without a size of its own. For a map drawn into a layer with a size of its own, or one its style places on part of the screen, ask the scene with that layer's id instead: `world_under(m_map_layer, mouse, m_cam)` undoes the layer's style, then the camera, and gives nothing while the pointer is off the layer ([The camera](../concepts/drawing/camera.md#between-world-and-screen)).
- `in.wheel()` is non-zero in one fixed step: the first step of the frame it turned in. A frame that runs no step keeps it for the next step that runs, so no turn is lost.
- `m_last_mouse` is updated at every step, pressed or not, so a drag starts without a jump.
- To scroll in whole tiles, as Warlords does, keep the exact target in a member and set `m_cam.target` to it rounded to a multiple of `tile`.
- For a smooth zoom, move the zoom toward a goal a little every step, with the same before-and-after correction at each step.

---

## Add a minimap

![The map with three cities as blocks in their owners' colours, and a minimap in the bottom-right corner: the whole map small, a coloured dot for each of six cities, and a white rectangle where the main view is](/img/howto/maps/minimap.png)

**The problem.** Warlords shows the whole map small in a pane of its own, with a rectangle for what the main view shows; a click or a drag on it moves the view there. The terrain does not change from frame to frame, so drawing 6144 tiles small every frame is wasted work.

**The idea.**

- **Bake the terrain once** into a target texture, two texels per tile, with `compose()`: it binds the texture, clears it, runs the drawing, and binds the previous target again. Each frame the minimap is one `draw_texture`.
- **Give it a restorer.** The GPU can lose the contents of a target texture (a device reset). `on_lost` names the function that draws it again; a target texture without one is lost, and that ends the application.
- **Draw what moves over it** every frame: the cities, pulsing in their owners' colours as Warlords' do, and the view rectangle.
- **One geometry for drawing and clicks.** `minimap_geometry` maps world to minimap and back with one scale. The view rectangle is `visible_world_bounds` mapped one way; a click is the mouse mapped the other way. Because they share the numbers, a click lands the view's centre exactly where the player clicked.
- **Clip the view rectangle** to the minimap: near the map's edge the camera can show past it ([The clip](../concepts/drawing/painter.md#the-clip)).

**The code.**

```cpp
// Where the minimap is on screen and how it maps the world: drawing and clicks both use it.
struct minimap_geometry {
    neutrino::rect place;   // render units
    float scale;            // render units per world unit

    [[nodiscard]] neutrino::render_pos to_screen(neutrino::world_pos p) const {
        return {static_cast <float>(place.x) + p.x * scale, static_cast <float>(place.y) + p.y * scale};
    }
    [[nodiscard]] neutrino::world_pos to_world(neutrino::render_pos p) const {
        return {(p.x - static_cast <float>(place.x)) / scale, (p.y - static_cast <float>(place.y)) / scale};
    }
    [[nodiscard]] bool contains(neutrino::render_pos p) const {
        return p.x >= static_cast <float>(place.x) && p.x < static_cast <float>(place.x + place.w) &&
               p.y >= static_cast <float>(place.y) && p.y < static_cast <float>(place.y + place.h);
    }
};

struct city {
    int col, row;
    neutrino::color owner;
};

// One colour per terrain, for the minimap, picked from its picture: the water, the grass, a
// tree, a hill, a mountain.
constexpr std::array <neutrino::color, 5> terrain_colour{{
    {38, 84, 176, 255}, {72, 148, 58, 255}, {26, 88, 42, 255}, {156, 118, 72, 255}, {132, 132, 142, 255},
}};

class minimap_scene : public neutrino::base_scene {
    public:
        void on_enter() override {
            // Two texels per tile: the whole map, baked once.
            m_minimap = neutrino::texture::create(neutrino::dim{m_map.cols * 2, m_map.rows * 2},
                                                  neutrino::texture_access::target);
            if (m_minimap) {
                bake_minimap(*m_minimap);
                m_minimap->on_lost([this](neutrino::texture& t) { bake_minimap(t); });
            }
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            m_time += dt.count();
            // A click on the minimap, or a drag over it, centres the view there.
            const neutrino::render_pos mouse = in.pointer().render;
            if (in.held(neutrino::mouse_button::left) && m_geometry.contains(mouse)) {
                m_cam.target = m_geometry.to_world(mouse);
            }
        }

        void render() override {
            draw_map(m_map, m_terrain, m_cam);
            for (const city& c : m_cities) {
                draw_city_marker(c);
            }
            draw_minimap();
        }

    private:
        void bake_minimap(neutrino::texture& t) const {
            t.compose([this] {
                for (int r = 0; r < m_map.rows; ++r) {
                    for (int c = 0; c < m_map.cols; ++c) {
                        neutrino::draw_rect_fill(neutrino::rect{c * 2, r * 2, 2, 2},
                                                 terrain_colour[static_cast <std::size_t>(m_map.at(c, r))]);
                    }
                }
            });
        }

        void draw_minimap() const {
            if (!m_minimap) {
                return;
            }
            const neutrino::rect& place = m_geometry.place;
            neutrino::draw_rect_fill(neutrino::rect{place.x - 3, place.y - 3, place.w + 6, place.h + 6},
                                     neutrino::colors::black);
            neutrino::draw_texture(*m_minimap, place);

            // Live things over the baked terrain: the cities, pulsing in their owners' colours.
            for (const city& c : m_cities) {
                const float pulse = 0.75f + 0.25f * std::sin(m_time * 4.0f + static_cast <float>(c.col));
                const neutrino::render_pos at = m_geometry.to_screen(
                    neutrino::world_pos{static_cast <float>(c.col * tile), static_cast <float>(c.row * tile)});
                neutrino::draw_rect_fill(neutrino::render_rect{at.x, at.y, 4.0f, 4.0f},
                                         c.owner * pulse);
            }

            // What the camera shows, as a rectangle, cut to the minimap by the clip.
            const neutrino::world_bounds shown = neutrino::visible_world_bounds(m_cam);
            const neutrino::render_pos a = m_geometry.to_screen(shown.min);
            const neutrino::render_pos b = m_geometry.to_screen(shown.max);
            neutrino::painter_state s = neutrino::get_painter_state();
            s.clip = place;
            WITH_STATE(s) {
                neutrino::draw_rect(neutrino::render_rect{a.x, a.y, b.x - a.x, b.y - a.y}, neutrino::colors::white);
            }
        }

        void draw_city_marker(const city& c) const {
            // A city two tiles square, drawn here as a plain block 4 world pixels inside its
            // tiles. At world bounds, through the camera draw_map set.
            const float x = static_cast <float>(c.col * tile);
            const float y = static_cast <float>(c.row * tile);
            const neutrino::world_bounds block{{x + 4.0f, y + 4.0f},
                                               {x + 2.0f * tile - 4.0f, y + 2.0f * tile - 4.0f}};
            neutrino::draw_rect_fill(block, c.owner);
            neutrino::draw_rect(block, neutrino::colors::black);
        }

        tile_map m_map = make_map(96, 64);
        neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                            neutrino::atlas_texture_format::rgba,
                                                            neutrino::texture_filter::nearest, terrain_pictures);
        std::vector <city> m_cities{{22, 17, {220, 50, 40, 255}}, {6, 52, {220, 50, 40, 255}},
                                    {44, 15, {60, 110, 230, 255}}, {86, 8, {60, 110, 230, 255}},
                                    {30, 31, {240, 200, 40, 255}}, {72, 38, {240, 200, 40, 255}}};
        neutrino::camera m_cam{.target = {500.0f, 400.0f}};
        minimap_geometry m_geometry{{440, 224, 192, 128}, 2.0f / tile};
        std::optional <neutrino::texture> m_minimap;
        float m_time = 0.0f;
};
```

The picture is the view after a click on the minimap, which centred it on the world point (560, 380).

The full source is `tutorials/howto/maps/minimap.cc`; `neutrino_howto 33` opens it, and Escape goes back to the cards.

**Notes.**

- `texture::create` returns nothing on a driver without render targets; the scene then has no minimap and goes on.
- When the terrain changes (a bridge built, a forest burnt), call `bake_minimap(*m_minimap)` again. The restorer always draws the map as it is when the reset comes.
- `visible_world_bounds(m_cam)` here reads the scene's picture, the size the main map is drawn on. Call it outside any `WITH_TARGET`: inside one it would read the bound texture's size.
- The minimap is 192 × 128 because the map is 96 × 64: keep the minimap's aspect the map's, as Warlords sizes its pane, or the rectangle and the clicks stretch.
- A press that starts on the minimap should not also start a map drag ([Scroll and zoom](#scroll-and-zoom-the-map)): remember where the press began and drag the map only when it began outside.

---

## Cover the map with fog of war

![The map darkened: unexplored land black, a trail of explored land dimmed up and to the right, and a bright circle of visible tiles round a gold scout at the centre](/img/howto/maps/fog-of-war.png)

**The problem.** Warlords' planned fog: tiles nobody has seen are solid black; tiles seen before but not in sight now are dimmed. The fog changes only when a unit enters a new tile, while the map scrolls every frame.

**The idea.**

- **Must the fog follow the camera? Yes: it belongs to the map, not to the screen.** A fog drawn into a screen-sized [on-demand layer](../concepts/drawing/layers.md) is in screen positions, so every scroll or zoom would make it wrong and it would be redrawn whenever the camera moves, which is most frames. Keep the fog in map space instead: a texture of one texel per tile, 96 × 64, which changes only when sight changes.
- **The camera places it.** Each frame the fog is one `draw_texture` onto the map's rectangle on screen: its top-left from `to_render_coords(world_pos{0, 0}, cam)`, its size the map's size times the zoom. Scrolling costs one quad and no update.
- **A streaming texture.** Sight is game data on the CPU, so the fog is written as pixels: black at alpha 255 for unexplored, 150 for explored, 0 for visible. `update()` uploads them. Nearest filtering, the default, keeps tile edges sharp.
- **Upload on change.** `fixed_update()` marks the fog changed when the scout enters a new tile; `render()` uploads before drawing. `on_lost` uploads again after a device reset.

**The code.**

```cpp
enum class sight : std::uint8_t { unexplored, explored, visible };

class fog_scene : public neutrino::base_scene {
    public:
        void on_enter() override {
            // One texel per tile, written by the CPU.
            m_fog = neutrino::texture::create(neutrino::dim{m_map.cols, m_map.rows},
                                              neutrino::texture_access::streaming);
            if (m_fog) {
                m_fog->on_lost([this](neutrino::texture& t) { upload_fog(t); });
            }
        }

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            m_time += dt.count();
            // The scout walks a loop across the map; the camera follows it.
            m_scout = neutrino::world_pos{760.0f + 330.0f * std::cos(m_time * 0.35f),
                                          520.0f + 220.0f * std::sin(m_time * 0.35f)};
            m_cam.target = m_scout;
            const int col = static_cast <int>(m_scout.x) / tile;
            const int row = static_cast <int>(m_scout.y) / tile;
            if (col != m_scout_col || row != m_scout_row) {
                m_scout_col = col;
                m_scout_row = row;
                reveal_around(col, row, 6);
            }
        }

        void render() override {
            if (m_fog && m_fog_changed) {
                upload_fog(*m_fog);
                m_fog_changed = false;
            }
            draw_map(m_map, m_terrain, m_cam);
            // The scout: in world pixels, through the camera.
            neutrino::draw_circle_fill(m_scout, 6.0f, neutrino::colors::black);
            neutrino::draw_circle_fill(m_scout, 4.0f, neutrino::colors::gold);

            // The fog is in map space; the camera places it, so it moves with the map and is
            // never redrawn for a scroll.
            if (m_fog) {
                const neutrino::render_pos origin =
                    neutrino::to_render_coords(neutrino::world_pos{0.0f, 0.0f}, m_cam);
                neutrino::draw_texture(*m_fog, neutrino::render_rect{origin.x, origin.y, m_map.width() * m_cam.zoom,
                                                                     m_map.height() * m_cam.zoom});
            }
        }

    private:
        // What was visible is now only explored; the tiles near (col, row) are visible.
        void reveal_around(int col, int row, int radius) {
            for (sight& s : m_sight) {
                if (s == sight::visible) {
                    s = sight::explored;
                }
            }
            for (int r = std::max(0, row - radius); r <= std::min(m_map.rows - 1, row + radius); ++r) {
                for (int c = std::max(0, col - radius); c <= std::min(m_map.cols - 1, col + radius); ++c) {
                    if ((c - col) * (c - col) + (r - row) * (r - row) <= radius * radius) {
                        m_sight[static_cast <std::size_t>(r * m_map.cols + c)] = sight::visible;
                    }
                }
            }
            m_fog_changed = true;
        }

        void upload_fog(neutrino::texture& t) const {
            std::vector <std::uint32_t> pixels(m_sight.size());
            for (std::size_t i = 0; i < m_sight.size(); ++i) {
                std::uint8_t alpha = 0;     // visible
                if (m_sight[i] == sight::unexplored) {
                    alpha = 255;
                } else if (m_sight[i] == sight::explored) {
                    alpha = 150;
                }
                pixels[i] = neutrino::to_rgba32(neutrino::color{0, 0, 0, alpha});
            }
            t.update(pixels);
        }

        tile_map m_map = make_map(96, 64);
        neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                            neutrino::atlas_texture_format::rgba,
                                                            neutrino::texture_filter::nearest, terrain_pictures);
        std::vector <sight> m_sight = std::vector <sight>(m_map.cells.size(), sight::unexplored);
        std::optional <neutrino::texture> m_fog;
        bool m_fog_changed = true;
        neutrino::world_pos m_scout{};
        int m_scout_col = -1;
        int m_scout_row = -1;
        neutrino::camera m_cam{.zoom = 1.0f};
        float m_time = 0.0f;
};
```

The picture is four seconds into the scout's walk: it set out from the right of its loop and walks down and to the left, so the land it has seen lies up and to the right.

The full source is `tutorials/howto/maps/fog_of_war.cc`; `neutrino_howto 34` opens it, and Escape goes back to the cards.

**Notes.**

- `m_fog->set_filter(neutrino::texture_filter::linear)` softens the fog's edge into a gradient half a tile wide on each side. It looks like mist, and shows a sliver of the unexplored tiles next to the visible ones.
- Hide enemy units outside sight by not drawing them. The fog only dims explored tiles, so a unit drawn there would still show.
- The fog can also be a [layer with a size of its own](../concepts/drawing/layers.md), 96 × 64 and redrawn on demand, placed each frame by setting `style_of(m_fog).destination` to the map's rectangle on screen, the `render_rect` the texture is drawn onto here. A destination is in floats, so the layer stays on the tiles at fractional camera positions, as the texture does.
- One texel per tile stays small: a 1000 × 1000 tile map is a 4 MB texture, well under the usual limit of 8192 or 16384 texels a side.

---

## Switch map overlays on and off

![The map under fog, with orange range circles round three white unit markers; a legend lists five overlays with "2 cities" greyed out](/img/howto/maps/overlays.png)

**The problem.** Warlords' map is a stack of passes — terrain, cities, ports, fog, armies, ranges, path — each switched by a bit. The player turns overlays on and off; the order of the stack must hold whatever order the code draws them in.

**The idea.**

- **One [declared layer](../concepts/drawing/layers.md) per overlay.** Declaration order is the stacking order, whatever order `render()` draws them in.
- **The bitset holds what the player asked for**; each layer's opacity moves toward 1 or 0, so an overlay fades in or out over a sixth of a second. `style_of(id)` is read by the compositor after `render()`, so changing it redraws nothing.
- **Skip the layers at opacity 0.** `render()` does not push them, and an every-frame layer that is not pushed in a frame has no content, so the default compositor leaves it out: a hidden overlay costs nothing.
- **The legend** is a layer of its own, declared last, so it is always on top.

**The code.** `draw_map` is the first recipe's. Left out: `on_enter`, which makes the fog texture and writes it once, as the units stand still; `draw_fog`, which draws the fog texture as the previous recipe does; `draw_cities`, `draw_ranges` and `draw_units`, which draw each thing at its world position through the camera, so it moves and scales with the tiles: a city is a `draw_rect_fill` of its `world_bounds`, a range a faint `draw_circle_fill` and a `draw_circle` about its unit's `world_pos` with a radius in world pixels; `draw_legend`, which writes the five names, white when shown and grey when not; and the members they read.

```cpp
class overlays_scene : public neutrino::base_scene {
    public:
        enum overlay : std::size_t {
            terrain_layer, cities_layer, fog_layer, ranges_layer, units_layer, overlay_count
        };

        // ... on_enter() makes the fog texture ...

        void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
                return;
            }
            // Keys 1 to 5 switch the overlays; each fades in or out in a sixth of a second.
            for (std::size_t i = 0; i < overlay_count; ++i) {
                if (in.pressed(toggle_keys[i])) {
                    m_shown.flip(i);
                }
                float& opacity = style_of(m_layer[i]).opacity;
                const float goal = m_shown[i] ? 1.0f : 0.0f;
                opacity += std::clamp(goal - opacity, -6.0f * dt.count(), 6.0f * dt.count());
            }
        }

        void render() override {
            // The camera first: the cities, ranges and units are drawn at world positions
            // whether the terrain is shown or not.
            neutrino::set_camera(m_cam);
            // A layer at opacity 0 is not drawn into at all; an every-frame layer not pushed
            // shows nothing.
            const auto on = [this](overlay o) { return style_of(m_layer[o]).opacity > 0.0f; };
            if (on(terrain_layer)) {
                WITH_LAYER(m_layer[terrain_layer]) {
                    draw_map(m_map, m_terrain, m_cam);
                }
            }
            if (on(cities_layer)) {
                WITH_LAYER(m_layer[cities_layer]) {
                    draw_cities();
                }
            }
            if (on(fog_layer)) {
                WITH_LAYER(m_layer[fog_layer]) {
                    draw_fog();
                }
            }
            if (on(ranges_layer)) {
                WITH_LAYER(m_layer[ranges_layer]) {
                    draw_ranges();
                }
            }
            if (on(units_layer)) {
                WITH_LAYER(m_layer[units_layer]) {
                    draw_units();
                }
            }
            WITH_LAYER(m_legend) {
                draw_legend();
            }
        }

    private:
        static constexpr std::array <neutrino::key, overlay_count> toggle_keys{
            neutrino::key::num_1, neutrino::key::num_2, neutrino::key::num_3, neutrino::key::num_4,
            neutrino::key::num_5};

        // ... names, draw_cities(), draw_fog(), draw_ranges(), draw_units(), draw_legend(), upload_fog() ...

        std::array <neutrino::layer_id, overlay_count> m_layer{declare_layer(), declare_layer(), declare_layer(),
                                                               declare_layer(), declare_layer()};
        neutrino::layer_id m_legend = declare_layer();
        std::bitset <overlay_count> m_shown{0b11111};

        // ... the map, the cities, the units, the fog texture, the camera and the font ...
};
```

The picture is the scene after 2 was pressed: the cities have faded out.

The full source is `tutorials/howto/maps/overlays.cc`; `neutrino_howto 35` opens it, and Escape goes back to the cards.

**Notes.**

- An [on-demand layer](../concepts/drawing/layers.md) keeps its picture when it is not pushed, so skipping it in `render()` does not hide it. Set its opacity to 0 (it is then still copied once a frame), or leave it out with a [compositor](../concepts/drawing/compositor.md) of your own. A layer the compositor does not draw is not shown, whatever it holds:

  {/* not an excerpt */}
  ```cpp
  set_compositor([this](neutrino::composition& c) {
      for (std::size_t i = 0; i < overlay_count; ++i) {
          if (m_shown[i]) {
              c.draw_layer(m_layer[i]);
          }
      }
      c.draw_layer(m_legend);
  });
  ```

  Call it in the scene's constructor. The compositor can also draw the layers in another order than they were declared in, for a mode where ranges go over units.
- Every pushed layer costs a clear and a copy of the whole screen each frame. Six layers are cheap; when overlays are always shown together, draw them on one layer.
- Ranges are declared above the fog so a unit's own range stays readable in the dark; the units come last, above their ranges.

---

## Colour pictures by player

![Four players' cities and shields in three rows: whole pictures tinted, stone with tinted roofs and flags, and palette variants with their own shades](/img/howto/maps/player-colours.png)

**The problem.** Warlords draws cities, shields and name plates in each player's colour. Drawing every picture once per player multiplies the art; colouring one picture at draw time can lose its shading.

**The idea.** Three ways, each right somewhere (the rows of the picture):

1. **Tint the whole picture.** `quad_params::tint` multiplies every pixel: a white-to-grey picture takes the player's colour, black stays black. Right for pictures that are all team colour: Warlords' shields, banners, plates. Wrong for a city: its stone turns red too.
2. **The base, then the tinted mask.** Draw the parts that keep their colours, then a second picture holding only the team parts, in greys, tinted. Two draws from one atlas, any colour chosen at run time.
3. **A variant per player.** A tint only multiplies, so it can only darken: a black player's roof loses its shading (row 2, right), and a grey highlight cannot turn into a lighter hue. When the art needs exact shades per player, build one picture per player once, at load. For indexed art, as Warlords' is, the variant is the same palette indices with the player's palette; all the variants go into one atlas and each city is one draw.

**The code.** The program draws its pictures in code, a character a pixel (`city_art` and `shield_art`, after the scene in its file): `city_indices()` reads the city's characters as palette indices, and `unit_pictures()` makes the grey city, its base, its mask and the shield from them, with the team colour in greys.

```cpp
struct player {
    neutrino::color tint;                     // for the tinted pictures
    std::array <neutrino::color, 3> ramp;     // for the palette variants: dark, middle, light
};

constexpr std::array <player, 4> players{{
    {{230, 60, 50, 255}, {{{110, 20, 24, 255}, {186, 40, 40, 255}, {240, 104, 84, 255}}}},
    {{70, 120, 240, 255}, {{{20, 40, 120, 255}, {44, 86, 204, 255}, {110, 160, 244, 255}}}},
    {{250, 210, 60, 255}, {{{140, 90, 10, 255}, {214, 164, 30, 255}, {252, 226, 100, 255}}}},
    {{48, 48, 56, 255}, {{{26, 26, 32, 255}, {60, 60, 72, 255}, {112, 112, 128, 255}}}},
}};

// The game's pictures: the city in grey, its base, its mask, then the shield; and the
// city's 32 x 32 palette indices. A game decodes them from its indexed sheet; here they
// are drawn in code, at the end of this file.
[[nodiscard]] neutrino::image_atlas unit_pictures();
[[nodiscard]] std::vector <std::uint8_t> city_indices();

// The colours every player's city shares: the transparent index 0, then the stone.
constexpr std::array <neutrino::color, 5> stone{{
    {0, 0, 0}, {24, 20, 22}, {96, 96, 104}, {146, 146, 154}, {188, 188, 196},
}};

// Each player's city, from the same palette indices with that player's palette: one atlas,
// picture p for player p.
[[nodiscard]] neutrino::image_atlas city_variants(std::span <const std::uint8_t> indices) {
    neutrino::image_bank bank;
    for (std::size_t p = 0; p < players.size(); ++p) {
        // The shared colours, then the player's ramp at indices 5, 6 and 7, then the wood.
        neutrino::palette_builder colours(9);
        colours.set(0, stone);
        colours.set(5, players[p].ramp);
        colours.set(8, neutrino::color{80, 52, 30});
        const neutrino::palette pal = std::move(colours).build();

        neutrino::indexed_image_builder b(neutrino::dim{32, 32}, pal, 0);   // index 0 is transparent
        for (int y = 0; y < 32; ++y) {
            for (int x = 0; x < 32; ++x) {
                b.set(x, y, indices[static_cast <std::size_t>(y * 32 + x)]);
            }
        }
        bank.entries.push_back({std::move(b).build(), static_cast <std::uint32_t>(p)});
    }
    return neutrino::build_atlas(bank, neutrino::pixel_format::RGBA8888);   // RGBA pages: one palette each
}

class player_colours_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
            }
        }

        void render() override {
            neutrino::draw_rect_fill(neutrino::rect{0, 0, 640, 360}, neutrino::color{60, 110, 56, 255});
            for (int p = 0; p < 4; ++p) {
                const neutrino::color tint = players[static_cast <std::size_t>(p)].tint;
                const int x = 200 + p * 110;

                // 1. The whole picture tinted: right for a shield, wrong for a city's stone.
                neutrino::draw_picture(neutrino::point{x, 40}, m_pictures.address(shield),
                                       {.scale = 2.0f, .tint = tint});
                neutrino::draw_picture(neutrino::point{x + 36, 24}, m_pictures.address(city_grey),
                                       {.scale = 2.0f, .tint = tint});

                // 2. The stone as it is, then the team parts tinted over it.
                neutrino::draw_picture(neutrino::point{x + 36, 124}, m_pictures.address(city_base),
                                       {.scale = 2.0f});
                neutrino::draw_picture(neutrino::point{x + 36, 124}, m_pictures.address(city_mask),
                                       {.scale = 2.0f, .tint = tint});

                // 3. The player's own variant: one picture, any colours.
                neutrino::draw_picture(neutrino::point{x + 36, 224}, m_cities.address(static_cast <std::size_t>(p)),
                                       {.scale = 2.0f});
            }
            draw_labels();
        }

    private:
        enum picture : std::size_t { city_grey, city_base, city_mask, shield };

        void draw_labels() const {
            neutrino::draw_text(neutrino::point{16, 52}, "tint the\nwhole picture", m_font);
            neutrino::draw_text(neutrino::point{16, 152}, "base, then\ntinted mask", m_font);
            neutrino::draw_text(neutrino::point{16, 252}, "palette\nvariant", m_font);
        }

        neutrino::atlas m_pictures = neutrino::atlas::create(unit_pictures(), neutrino::atlas_texture_format::rgba,
                                                             neutrino::texture_filter::nearest, unit_pictures);
        neutrino::atlas m_cities = neutrino::atlas::create(city_variants(city_indices()),
                                                           neutrino::atlas_texture_format::rgba,
                                                           neutrino::texture_filter::nearest,
                                                           [] { return city_variants(city_indices()); });
        neutrino::font m_font = neutrino::font::create(neutrino::bios_font::vga_8x16);
};
```

The full source is `tutorials/howto/maps/player_colours.cc`; `neutrino_howto 36` opens it, and Escape goes back to the cards.

**Notes.**

- The tint's alpha fades the picture too: `{.tint = {230, 60, 50, 128}}` is a half-transparent red shield.
- Base and mask must line up: cut both from the same cells of the sheet, with the same pivot.
- Variants cost memory: pictures × players × their pixels. Eight players' variants of 200 pictures of 32 × 32 are about 6.5 MB. When players pick their colours at run time, build a player's variants the first time that colour is needed, as Warlords builds its plates.
- `build_atlas` makes RGBA pages here: the variants hold different palettes, and an indexed page holds one. Left unset, it would choose RGBA for the same reason; saying it makes the intent plain.

---

## Pick coast tiles from the neighbours

![A coastline at 2 times zoom: sand and a white surf line run along every water tile that touches land, round a wooded point and the bays on either side of it](/img/howto/maps/coasts.png)

**The problem.** A water tile next to land should show a beach on the side that touches it. Placing the coast pieces by hand on every map is slow and breaks whenever the map changes; Warlords picks them from the neighbours, an autotile.

**The idea.**

- For each water tile, a mask of four bits, one per side that has land: north 1, east 2, south 4, west 8. Sixteen masks, sixteen coast pictures in mask order on one sheet, so the picture's address *is* the mask. Mask 0 is open water: the plain water picture.
- Work out the masks once, when the map loads, and again for the tiles round a change. Drawing only reads them: the loop is the first recipe's with one branch.

**The code.**

```cpp
// The coast picture of each water tile: a bit for each side with land, N 1, E 2, S 4, W 8.
[[nodiscard]] std::vector <std::uint8_t> coast_masks(const tile_map& map) {
    const auto land = [&](int c, int r) {
        return c >= 0 && r >= 0 && c < map.cols && r < map.rows && map.at(c, r) != terrain::water;
    };
    std::vector <std::uint8_t> masks(map.cells.size(), 0);
    for (int r = 0; r < map.rows; ++r) {
        for (int c = 0; c < map.cols; ++c) {
            if (!land(c, r)) {
                masks[static_cast <std::size_t>(r * map.cols + c)] = static_cast <std::uint8_t>(
                    (land(c, r - 1) ? 1 : 0) | (land(c + 1, r) ? 2 : 0) | (land(c, r + 1) ? 4 : 0) |
                    (land(c - 1, r) ? 8 : 0));
            }
        }
    }
    return masks;
}

[[nodiscard]] neutrino::image_atlas coast_pictures() {
    const neutrino::image sheet = neutrino::load_image(neutrino::program_folder() / "assets" / "coasts.png");
    return neutrino::build_atlas(neutrino::slice_grid(sheet, {.cell = {tile, tile}}));
}

class coasts_scene : public neutrino::base_scene {
    public:
        void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot& in) override {
            if (in.pressed(neutrino::key::escape)) {
                neutrino::pop_scene();
            }
        }

        void render() override {
            neutrino::set_camera(m_cam);
            const tile_span span = visible_tiles(m_map, m_cam);
            for (int r = span.r0; r <= span.r1; ++r) {
                for (int c = span.c0; c <= span.c1; ++c) {
                    const neutrino::world_pos at{static_cast <float>(c * tile), static_cast <float>(r * tile)};
                    const std::uint8_t mask = m_coast[static_cast <std::size_t>(r * m_map.cols + c)];
                    if (mask != 0) {
                        neutrino::draw_picture(at, m_coasts.address(mask));
                    } else {
                        neutrino::draw_picture(at, m_terrain.address(static_cast <std::size_t>(m_map.at(c, r))));
                    }
                }
            }
        }

    private:
        tile_map m_map = make_map(96, 64);
        std::vector <std::uint8_t> m_coast = coast_masks(m_map);
        neutrino::atlas m_terrain = neutrino::atlas::create(terrain_pictures(),
                                                            neutrino::atlas_texture_format::rgba,
                                                            neutrino::texture_filter::nearest, terrain_pictures);
        neutrino::atlas m_coasts = neutrino::atlas::create(coast_pictures(), neutrino::atlas_texture_format::rgba,
                                                           neutrino::texture_filter::nearest, coast_pictures);
        neutrino::camera m_cam{.target = {1000.0f, 640.0f}, .zoom = 2.0f};
};
```

The full source is `tutorials/howto/maps/coasts.cc`; `neutrino_howto 37` opens it, and Escape goes back to the cards.

**Notes.**

- Four sides miss land that touches only at a corner: look where a corner of land points into the water, and the beaches along its two sides stop short of the point. An eight-neighbour mask, as Warlords' autotiler uses, fixes that; counting a corner bit only when both sides next to it are water leaves 47 distinct pictures, the usual "blob" set.
- The coast and terrain atlases are two atlases, so the loop switches texture at every coast tile and SDL makes more GPU calls. Put the coast pictures on the terrain sheet and the loop is one batch again.
- `m_coast` is declared after `m_map` because it is made from it: members are initialised in the order they are declared.
- Off the map counts as water here (`land()` is false outside). Count it as land, and coasts run along the map's border.

---

## See also

- [Selection and overlays](./selection-and-overlays.md): the tile under the mouse, selections, paths and ranges on this map.
- [The camera](../concepts/drawing/camera.md): culling, and converting between world and screen.
- [Pictures and textures](../concepts/drawing/pictures-and-textures.md): atlases, target and streaming textures, restorers.
- [Layers](../concepts/drawing/layers.md) and [The compositor](../concepts/drawing/compositor.md): the overlay stack.
- [Drawing tutorial, part 4](../tutorial/drawing/04-render-textures.md): a baked minimap in a running scene.
