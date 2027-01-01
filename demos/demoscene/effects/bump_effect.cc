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
 * @brief Real-Time 2D Phong Bump Mapping and Embossed Surface Lighting.
 *
 * Origin: Classic 1990s demoscene effect (retro-demoeffects / oldskewlish).
 *
 * Demonstrates:
 * - Surface gradient normal vectors: ∇H = (∂H/∂x, ∂H/∂y).
 * - Precomputed 256x256 Phong specular/diffuse spherical lightmap lookup.
 * - Dynamic moving light source with specular sheen.
 * - Multiple procedural bump heightmaps (Demoscene Emblem, Cyber Circuit, Greek Maze).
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

    int m_map_idx = 0;      // 0 = Demoscene Emblem, 1 = Cyber Circuit, 2 = Greek Maze
    int m_color_theme = 0;  // 0 = Polished Copper & Gold, 1 = Synthwave Violet, 2 = Silver Steel
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Polished Copper & Gold: Deep mahogany -> Radiant copper -> Blinding gold highlight; red jumps to 255 at entry 153
constexpr neutrino::palette_stop copper_gold[] = {
    {0, {60, 20, 10}}, {152, {234, 129, 50}}, {153, {255, 130, 50}}, {255, {255, 255, 255}}};
// Synthwave Violet & Cyan: Deep midnight -> Hot magenta -> Electric cyan specular; blue jumps to 255 at entry 153
constexpr neutrino::palette_stop synthwave_violet[] = {
    {0, {40, 0, 70}}, {152, {229, 30, 219}}, {153, {230, 30, 255}}, {255, {50, 255, 255}}};
// Polished Silver & Steel: Deep gunmetal -> Pure silver -> Blinding specular white
constexpr neutrino::palette_stop silver_steel[] = {{0, {30, 30, 30}}, {255, {255, 255, 255}}};

constexpr std::array <palette_theme, 3> themes{copper_gold, synthwave_violet, silver_steel};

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
        // Diffuse + sharp specular highlight
        const float total = blinn_phong(n, {.diffuse = 0.15f, .specular = 0.85f, .exponent = 16.0f});
        return static_cast <std::uint8_t>(total * 254.0f + 1.0f);
    });
}

void bump_effect::generate_heightmap(int map_idx) {
    std::fill(m_heightmap.begin(), m_heightmap.end(), 0);

    const pixel_rows heights(m_heightmap, screen_width);

    switch (map_idx) {
    case 0: { // Demoscene Emblem: Concentric beveled rings & radial spokes
        shade_pixels(heights, [](int x, int y) {
            const euler::vec2 <float> d{static_cast <float>(x - 160), static_cast <float>(y - 100)};
            const float r = euler::length(d);
            const float angle = euler::atan2(d.y(), d.x()).value();

            float height = 0.0f;
            // Beveled rings
            if (r > 20.0f && r < 85.0f) {
                height += 40.0f * euler::sin(r * 0.25f);
            }
            // Star spokes
            const float spoke = euler::cos(angle * 8.0f);
            if (r < 75.0f && spoke > 0.0f) {
                height += spoke * 35.0f;
            }
            // Center boss
            if (r < 18.0f) {
                height += (18.0f - r) * 3.0f;
            }

            return static_cast <std::uint8_t>(euler::clamp(height, 0.0f, 255.0f));
        });
        break;
    }
    case 1: { // Cyber Circuit: Grid traces and rectangular IC chips
        shade_pixels(heights, [](int x, int y) {
            float height = 0.0f;
            // Circuit traces
            if ((x % 24 == 0) || (y % 24 == 0) || ((x + y) % 36 == 0)) {
                height += 50.0f;
            }
            // IC Chip blocks
            if (x >= 60 && x <= 110 && y >= 50 && y <= 90) height = 90.0f;
            if (x >= 210 && x <= 260 && y >= 110 && y <= 150) height = 90.0f;
            if (x >= 130 && x <= 190 && y >= 80 && y <= 120) height = 110.0f;

            return static_cast <std::uint8_t>(euler::clamp(height, 0.0f, 255.0f));
        });
        break;
    }
    case 2: { // Greek Maze: Raised beveled stone labyrinth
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
    m_map_idx = 0;
    generate_heightmap(0);
}

void bump_effect::step(float delta, const neutrino::input_snapshot& in) {
    // Manual light position control
    if (const euler::vec2 <float> arrows = held_arrows(in); arrows != euler::vec2 <float>{0.0f, 0.0f}) {
        m_light += 140.0f * delta * arrows;
        m_manual_control = true;
        m_light.x = euler::clamp(m_light.x, 20.0f, 300.0f);
        m_light.y = euler::clamp(m_light.y, 20.0f, 180.0f);
    } else if (!m_manual_control) {
        // Automatic Lissajous orbit of spotlight
        m_light = orbit(time(), light_path);
    }

    // Cycle heightmap pattern
    if (in.pressed(neutrino::key::space)) {
        m_map_idx = cycle(m_map_idx, 3);
        generate_heightmap(m_map_idx);
    }

    // Cycle theme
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

    const std::uint8_t* hmap = m_heightmap.data();
    const std::uint8_t* lmap = m_lightmap.data();

    const int ilx = static_cast <int>(m_light.x);
    const int ily = static_cast <int>(m_light.y);

    constexpr int bump_depth = 1;

    // The border is left as it is: the gradient needs the neighbours
    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, neutrino::rect{1, 1, w - 2, h - 2}, [&](int x, int y) {
            const int idx = y * w + x;
            const int dy = ily - y + 128;

            // Surface gradient: (H[x+1] - H[x-1], H[y+1] - H[y-1])
            const int nx = static_cast <int>(hmap[idx + 1]) - static_cast <int>(hmap[idx - 1]);
            const int ny = static_cast <int>(hmap[idx + w]) - static_cast <int>(hmap[idx - w]);

            // Lightmap coordinate lookup
            int lx = (ilx - x + 128) - nx * bump_depth;
            int ly = dy - ny * bump_depth;

            lx = euler::clamp(lx, 0, 255);
            ly = euler::clamp(ly, 0, 255);

            return lmap[ly * 256 + lx];
        });
    }
}

namespace {
const registration card{{
    .number = 24,
    .name = "2D Phong Bump Mapping",
    .summary = "A bumpy surface under a moving light",
    .original_file = "bump.cpp & bump2d (retro-demoeffects)",
    .author = "Johan Gardhage",
    .math_formula = "I(x,y) = LightMap(L_x - x + k·∇H_x, L_y - y + k·∇H_y)",
    .description = "Real-time 2D Phong bump mapping with normal gradient displacement and dynamic specular spotlight.",
    .controls_hint = "Arrows: Move Light | Space: Heightmap (Emblem, Circuit, Maze) | C: Theme | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <bump_effect>();
    }}};
} // namespace

} // namespace demoscene
