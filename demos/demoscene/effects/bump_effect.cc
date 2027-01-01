#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/orbit.hh"
#include "../gallery/pixels.hh"
#include "../gallery/surfaces.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief 2D bump mapping: each pixel reads a lit hemisphere at its offset from the light, the
 *        offset shifted by the slope of a height map, so the heights' edges catch the light.
 *
 * The light map is 256 by 256: a hemisphere filling it, seen and lit from straight above, each
 * texel 1 + 254·(0.15·diffuse + 0.85·highlight), the highlight Blinn-Phong's to the power 16, and
 * 0 outside the disc. The height map holds a byte for each pixel. Each frame every pixel but the
 * border takes the gradient of the heights, (H[x+1] - H[x-1], H[y+1] - H[y-1]), and its index is
 * the light map at (Lx - x + 128, Ly - y + 128) less that gradient, clamped to the map. On flat
 * ground a pixel shows the spot of light round (Lx, Ly); on a slope the lookup moves towards or
 * away from the spot's middle, so one side of a ridge shows brighter and the other darker, which
 * reads as relief. The colours run from dark to bright. The light follows a Lissajous path, x =
 * 160 + 85·cos 1.8t, y = 100 + 55·sin 2.6t, until an arrow moves it.
 *
 * After: the gallery's own, after the idea of bump.cpp and bump2d (Johan Gardhage); not a
 * translation. The arrows move the light, which then stays where they leave it; Space changes
 * the height map, C the colours, R starts again.
 */
class bump_effect final : public canvas_effect {
public:
    bump_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void generate_lightmap();
    void generate_heightmap(int map_idx);

    std::vector <std::uint8_t> m_heightmap;
    std::vector <std::uint8_t> m_lightmap;

    euler::point2 <float> m_light{160.0f, 100.0f};
    bool m_manual_control = false;

    int m_heightmap_kind = 0; // 0 = an emblem of rings and spokes, 1 = a circuit board, 2 = a maze
    int m_color_theme = 0;    // 0 = copper, 1 = magenta and cyan, 2 = grey
};

// The three themes, each a gradient from dark at entry 0 to bright at 255; entry 0 then takes
// the background's colour. Dark brown through copper to white; red jumps to 255 at entry 153:
constexpr neutrino::palette_stop orange[] = {
    {0, {60, 20, 10}}, {152, {234, 129, 50}}, {153, {255, 130, 50}}, {255, {255, 255, 255}}};
// Dark purple through magenta to cyan; blue jumps to 255 at entry 153
constexpr neutrino::palette_stop magenta_cyan[] = {
    {0, {40, 0, 70}}, {152, {229, 30, 219}}, {153, {230, 30, 255}}, {255, {50, 255, 255}}};
// Dark grey to white
constexpr neutrino::palette_stop grey[] = {{0, {30, 30, 30}}, {255, {255, 255, 255}}};

constexpr std::array <palette_theme, 3> themes{orange, magenta_cyan, grey};

// The spotlight's own path while no arrow has moved it
constexpr orbit_params light_path{
    .x = {.centre = 160.0f, .amplitude = 85.0f, .rate = 1.8f, .shape = wave::cosine},
    .y = {.centre = 100.0f, .amplitude = 55.0f, .rate = 2.6f}};

} // namespace

bump_effect::bump_effect()
    : m_heightmap(screen_pixel_count, 0)
    , m_lightmap(256 * 256, 0)
{
    generate_lightmap();
    generate_heightmap(0);
    reset();
}

void bump_effect::generate_lightmap() {
    constexpr int size = 256;

    // A hemisphere filling the map's disc, lit and seen from straight above; the corners
    // outside the disc are 0
    std::fill(m_lightmap.begin(), m_lightmap.end(), std::uint8_t{0});
    const pixel_rows rows(m_lightmap, size);
    shade_sphere(rows, neutrino::rect{0, 0, size, size}, {128.0f, 128.0f}, {128.0f, 128.0f},
                 [](const euler::vec3 <float>& n) {
        // A little diffuse light, mostly the highlight
        const float total = blinn_phong(n, {.diffuse = 0.15f, .specular = 0.85f, .exponent = 16.0f});
        return static_cast <std::uint8_t>(total * 254.0f + 1.0f);
    });
}

void bump_effect::generate_heightmap(int map_idx) {
    std::fill(m_heightmap.begin(), m_heightmap.end(), 0);

    const pixel_rows heights(m_heightmap, screen_width);

    switch (map_idx) {
    case 0: { // The emblem: rings on a sine of the radius, eight spokes, a boss in the middle
        shade_pixels(heights, [](int x, int y) {
            const euler::vec2 <float> d{static_cast <float>(x - 160), static_cast <float>(y - 100)};
            const float r = euler::length(d);
            const float angle = euler::atan2(d.y(), d.x()).value();

            float height = 0.0f;
            // Rings
            if (r > 20.0f && r < 85.0f) {
                height += 40.0f * euler::sin(r * 0.25f);
            }
            // Spokes
            const float spoke = euler::cos(angle * 8.0f);
            if (r < 75.0f && spoke > 0.0f) {
                height += spoke * 35.0f;
            }
            // The boss
            if (r < 18.0f) {
                height += (18.0f - r) * 3.0f;
            }

            return static_cast <std::uint8_t>(euler::clamp(height, 0.0f, 255.0f));
        });
        break;
    }
    case 1: { // The circuit board: traces on a grid and on diagonals, three raised chips
        shade_pixels(heights, [](int x, int y) {
            float height = 0.0f;
            // Traces
            if ((x % 24 == 0) || (y % 24 == 0) || ((x + y) % 36 == 0)) {
                height += 50.0f;
            }
            // Chips
            if (x >= 60 && x <= 110 && y >= 50 && y <= 90) height = 90.0f;
            if (x >= 210 && x <= 260 && y >= 110 && y <= 150) height = 90.0f;
            if (x >= 130 && x <= 190 && y >= 80 && y <= 120) height = 110.0f;

            return static_cast <std::uint8_t>(euler::clamp(height, 0.0f, 255.0f));
        });
        break;
    }
    case 2: { // The maze: 16-pixel tiles, some raised, each sloping up from its border
        shade_pixels(heights, [](int x, int y) {
            const int ty = y / 16;
            const int tx = x / 16;
            const bool wall = ((tx * 7 + ty * 13) % 5 == 0) || (tx % 3 == 0 && ty % 2 == 0);
            const int bx = x % 16;
            const int by = y % 16;
            float height = 0.0f;
            if (wall) {
                const int border_dist = std::min({bx, 15 - bx, by, 15 - by});
                height = static_cast <float>(border_dist * 14);
            }
            return static_cast <std::uint8_t>(euler::clamp(height, 0.0f, 255.0f));
        });
        break;
    }
    default:
        break;
    }
}

void bump_effect::init_palette() {
    set_palette_gradient(canvas(), themes[m_color_theme]);
    canvas().set_palette_color(0, neutrino::color(10, 8, 14));
}

void bump_effect::reset() {
    m_color_theme = 0;
    init_palette();
    canvas().clear(0);
    m_light = euler::point2 <float>{160.0f, 100.0f};
    reset_time();
    m_manual_control = false;
    m_heightmap_kind = 0;
    generate_heightmap(0);
}

void bump_effect::step(float delta, const neutrino::input_snapshot& in) {
    // The arrows move the light, which then stays where they leave it
    if (const euler::vec2 <float> arrows = held_arrows(in); arrows != euler::vec2 <float>{0.0f, 0.0f}) {
        m_light += 140.0f * delta * arrows;
        m_manual_control = true;
        m_light.x = euler::clamp(m_light.x, 20.0f, 300.0f);
        m_light.y = euler::clamp(m_light.y, 20.0f, 180.0f);
    } else if (!m_manual_control) {
        // Until then it follows its Lissajous path
        m_light = orbit(time(), light_path);
    }

    if (in.pressed(neutrino::key::space)) {
        m_heightmap_kind = cycle(m_heightmap_kind, 3);
        generate_heightmap(m_heightmap_kind);
    }

    if (in.pressed(neutrino::key::c)) {
        m_color_theme = cycle(m_color_theme, static_cast <int>(themes.size()));
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }
}

void bump_effect::draw() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    const std::uint8_t* heights = m_heightmap.data();
    const std::uint8_t* light_map = m_lightmap.data();

    const int ilx = static_cast <int>(m_light.x);
    const int ily = static_cast <int>(m_light.y);

    constexpr int bump_depth = 1;

    // The border is left as it is: the gradient needs the neighbours
    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, neutrino::rect{1, 1, w - 2, h - 2}, [&](int x, int y) {
            const int idx = y * w + x;
            const int dy = ily - y + 128;

            // Surface gradient: (H[x+1] - H[x-1], H[y+1] - H[y-1])
            const int nx = static_cast <int>(heights[idx + 1]) - static_cast <int>(heights[idx - 1]);
            const int ny = static_cast <int>(heights[idx + w]) - static_cast <int>(heights[idx - w]);

            // The light map at the pixel's offset from the light, shifted by the gradient
            int lx = (ilx - x + 128) - nx * bump_depth;
            int ly = dy - ny * bump_depth;

            lx = euler::clamp(lx, 0, 255);
            ly = euler::clamp(ly, 0, 255);

            return light_map[ly * 256 + lx];
        });
    }
}

namespace {
const registration card{{
    .number = 24,
    .name = "2D Phong Bump Mapping",
    .summary = "A bumpy surface under a moving light",
    .original_file = "the gallery's own, after bump.cpp & bump2d (retro-demoeffects)",
    .author = "the gallery, after Johan Gardhage",
    .math_formula = "I(x, y) = LightMap(L_x - x + 128 - (H[x+1] - H[x-1]), L_y - y + 128 - (H[y+1] - H[y-1]))",
    .description = "A height map under a moving light: each pixel reads a lit hemisphere at its offset from the "
                   "light, shifted by the slope of the heights.",
    .controls_hint = "Arrows: Move Light | Space: Heightmap (Emblem, Circuit, Maze) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <bump_effect>();
    }}};
} // namespace

} // namespace demoscene
