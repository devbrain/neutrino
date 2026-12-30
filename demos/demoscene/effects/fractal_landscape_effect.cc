#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/surfaces.hh"
#include "../gallery/themes.hh"
#include "../screen/display.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/angles/radian.hh>
#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point3.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief 3D Fractal Landscape Flight Simulator.
 *
 * Origin: the gallery's own, not a port, after SCAPE.PAS & SCAPE2.PAS by Bas van Gaalen (Holland, 1994).
 *
 * Demonstrates:
 * - Iterative diamond-square midpoint displacement 2D fractal heightmap generation.
 * - Real-time perspective voxel raymarch / column projection with horizon buffer occlusion.
 * - Interactive 3D flight camera controls (pitch, yaw, speed, altitude).
 * - Altitude color zoning: deep water, sand shoreline, green valleys, rocky ridges, snow peaks.
 * - Distance fog atmospheric attenuation.
 */
class fractal_landscape_effect final : public canvas_effect {
public:
    fractal_landscape_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    static constexpr int map_size = height_map::size;

    void init_palette();
    void generate_terrain();

    height_map m_heightmap;

    // The far terrain's fog: for each of fog_levels amounts, the palette entry nearest each
    // entry's colour taken toward the horizon's haze
    static constexpr int fog_levels = 32;
    std::array <std::array <std::uint8_t, 256>, fog_levels> m_fog{};

    // Flight camera: its place over the map and its altitude; the pitch moves the horizon, in pixels
    euler::point2 <float> m_cam{0.0f, 0.0f};
    float m_cam_z = 95.0f;
    euler::radian <float> m_cam_yaw{0.0f};
    float m_cam_pitch = 0.0f;
    float m_speed = 35.0f;

    std::uint32_t m_rng_state = 123456789;
    std::uint32_t rand_u32();
    float rand_f();
};

} // namespace

fractal_landscape_effect::fractal_landscape_effect() {
    init_palette();
    generate_terrain();
    reset();
}

std::uint32_t fractal_landscape_effect::rand_u32() {
    m_rng_state ^= m_rng_state << 13;
    m_rng_state ^= m_rng_state >> 17;
    m_rng_state ^= m_rng_state << 5;
    return m_rng_state;
}

float fractal_landscape_effect::rand_f() {
    return static_cast <float>(rand_u32() & 0xFFFF) / 65535.0f;
}

void fractal_landscape_effect::init_palette() {
    set_palette_gradient(canvas(), {
        // 0..31: Sky Horizon Gradient (Navy to pale atmospheric haze)
        {0, {20, 35, 80}}, {31, {110, 145, 220}},
        // 32..63: Ocean / Water (Deep Azure to Turquoise)
        {32, {0, 40, 100}}, {63, {30, 160, 240}},
        // 64..79: Sandy Shoreline Beach
        {64, {190, 170, 90}}, {79, {240, 210, 120}},
        // 80..143: Green Valleys & Forests (64 colors)
        {80, {20, 80, 25}}, {143, {80, 220, 65}},
        // 144..191: Rocky Mountain Crags (48 colors)
        {144, {80, 75, 70}}, {191, {165, 150, 140}},
        // 192..255: Snow-Capped Glaciers (64 colors)
        {192, {190, 190, 190}}, {255, {255, 255, 255}}
    });
    // The fog tables below match colours against the palette as set
    std::array <neutrino::color, 256> colors{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        colors[i] = canvas().get_palette_color(static_cast <int>(i));
    }

    // The colours as points of the RGB cube
    std::array <euler::point3 <float>, 256> entries{};
    for (std::size_t i = 0; i < colors.size(); ++i) {
        entries[i] = euler::point3 <float>{static_cast <float>(colors[i].r), static_cast <float>(colors[i].g),
                                          static_cast <float>(colors[i].b)};
    }

    // Fog takes a colour 60% of the way to the haze at the horizon, the sky's entry 31, at most
    const euler::point3 <float> haze = entries[31];
    for (int level = 0; level < fog_levels; ++level) {
        const float k = 0.6f * static_cast <float>(level) / static_cast <float>(fog_levels - 1);
        for (std::size_t c = 0; c < entries.size(); ++c) {
            const euler::point3 <float> fogged = euler::lerp(entries[c], haze, k);
            std::size_t nearest = 0;
            float best = std::numeric_limits <float>::max();
            for (std::size_t candidate = 0; candidate < entries.size(); ++candidate) {
                const float distance = euler::distance_squared(fogged, entries[candidate]);
                if (distance < best) {
                    best = distance;
                    nearest = candidate;
                }
            }
            m_fog[static_cast <std::size_t>(level)][c] = static_cast <std::uint8_t>(nearest);
        }
    }
}

void fractal_landscape_effect::generate_terrain() {
    m_heightmap = height_map{};

    // Seed 4 corners for toroidal continuity
    const float initial_corner = rand_f() * 80.0f + 20.0f;
    m_heightmap.at(0, 0) = static_cast <std::uint8_t>(initial_corner);
    m_heightmap.at(map_size - 1, 0) = static_cast <std::uint8_t>(initial_corner);
    m_heightmap.at(0, map_size - 1) = static_cast <std::uint8_t>(initial_corner);
    m_heightmap.at(map_size - 1, map_size - 1) = static_cast <std::uint8_t>(initial_corner);

    // Diamond-Square toroidal fractal generation
    float roughness = 70.0f;
    for (int step = map_size; step > 1; step /= 2) {
        const int half = step / 2;

        // Diamond step
        for (int y = half; y < map_size; y += step) {
            for (int x = half; x < map_size; x += step) {
                const int a = m_heightmap.at(x - half, y - half);
                const int b = m_heightmap.at(x + half, y - half);
                const int c = m_heightmap.at(x - half, y + half);
                const int d = m_heightmap.at(x + half, y + half);
                const float avg = static_cast <float>(a + b + c + d) * 0.25f;
                const float val = avg + (rand_f() - 0.5f) * roughness;
                m_heightmap.at(x, y) = static_cast <std::uint8_t>(euler::clamp(val, 0.0f, 255.0f));
            }
        }

        // Square step
        for (int y = 0; y < map_size; y += half) {
            for (int x = (y + half) % step; x < map_size; x += step) {
                const int a = m_heightmap.at(x, y - half);
                const int b = m_heightmap.at(x, y + half);
                const int c = m_heightmap.at(x - half, y);
                const int d = m_heightmap.at(x + half, y);
                const float avg = static_cast <float>(a + b + c + d) * 0.25f;
                const float val = avg + (rand_f() - 0.5f) * roughness;
                m_heightmap.at(x, y) = static_cast <std::uint8_t>(euler::clamp(val, 0.0f, 255.0f));
            }
        }

        roughness *= 0.53f; // Fractal decay
    }
}

void fractal_landscape_effect::reset() {
    m_cam = euler::point2 <float>{0.0f, 0.0f};
    m_cam_z = 95.0f;
    m_cam_yaw = euler::radian <float>(0.0f);
    m_cam_pitch = 0.0f;
    m_speed = 35.0f;
}

void fractal_landscape_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_rng_state += 99991;
        generate_terrain();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_cam_yaw += euler::radian <float>(1.4f * delta * held_axis(in, neutrino::key::left, neutrino::key::right));
    m_cam_pitch = euler::clamp(
        m_cam_pitch + 40.0f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), -35.0f, 45.0f);

    if (in.held(neutrino::key::w)) m_cam_z = euler::min(220.0f, m_cam_z + 45.0f * delta);
    if (in.held(neutrino::key::s)) m_cam_z = euler::max(20.0f, m_cam_z - 45.0f * delta);

    m_speed = euler::clamp(m_speed + 25.0f * delta * held_plus_minus(in), 5.0f, 90.0f);

    // Advance flight position along yaw direction, over the toroidal terrain's one period
    const auto [sin_yaw, cos_yaw] = euler::sincos(m_cam_yaw);
    const euler::point2 <float> ahead = m_cam + euler::vec2 <float>{sin_yaw, cos_yaw} * m_speed * delta;
    m_cam = euler::point2 <float>{euler::mod(ahead.x, static_cast <float>(map_size)),
                                 euler::mod(ahead.y, static_cast <float>(map_size))};

    // Minimum camera altitude above terrain
    const float ground = static_cast <float>(m_heightmap.nearest(m_cam));
    m_cam_z = euler::max(m_cam_z, ground + 14.0f);
}

void fractal_landscape_effect::draw() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;
    constexpr euler::radian <float> fov{1.15f}; // Field of view (~66 degrees)
    const euler::radian <float> fov_step = fov / static_cast <float>(w);

    const int horizon_y = 100 + static_cast <int>(euler::floor(m_cam_pitch));

    WITH_PIXELS(canvas(), pixels) {
        // The sky, which each column's terrain then covers up to its highest peak
        fill_rows(pixels, 0, h, [horizon_y](int y) {
            return static_cast <std::uint8_t>(euler::clamp((y * 31) / euler::max(1, horizon_y), 0, 31));
        });

        // Raymarch column projection
        for (int x = 0; x < w; ++x) {
            const euler::radian <float> ray_angle = m_cam_yaw + (static_cast <float>(x) - 160.0f) * fov_step;
            const auto [sin_a, cos_a] = euler::sincos(ray_angle);
            const euler::vec2 <float> ray{sin_a, cos_a};

            int old_y = h;
            float d = 8.0f;

            while (d < 260.0f) {
                const std::uint8_t height = m_heightmap.nearest(m_cam + ray * d);

                // Perspective height projection, a height on the row its projection falls in
                const int screen_y =
                    horizon_y + static_cast <int>(euler::floor((m_cam_z - static_cast <float>(height)) * 115.0f / d));

                if (screen_y < old_y) {
                    const int draw_top = euler::max(0, screen_y);
                    const int draw_bot = euler::min(h, old_y);

                    // Determine altitude color with distance fog
                    std::uint8_t col = 80;
                    // Each band's colours from its lowest height up, its last for the heights
                    // past them
                    if (height < 35) {
                        col = static_cast <std::uint8_t>(32 + euler::min(static_cast <int>(height), 31)); // Water
                    } else if (height < 50) {
                        col = static_cast <std::uint8_t>(64 + euler::min(height - 35, 15)); // Sand
                    } else if (height < 115) {
                        col = static_cast <std::uint8_t>(80 + euler::min(height - 50, 63)); // Grass
                    } else if (height < 165) {
                        col = static_cast <std::uint8_t>(144 + euler::min(height - 115, 47)); // Rock
                    } else {
                        col = static_cast <std::uint8_t>(192 + euler::min(height - 165, 63)); // Snow
                    }

                    // Fog fade for distant terrain
                    if (d > 140.0f) {
                        const float fog = (d - 140.0f) / 120.0f;    // below 1: d stays under 260
                        const auto level = static_cast <std::size_t>(fog * (fog_levels - 1) + 0.5f);
                        col = m_fog[level][col];
                    }

                    for (int y = draw_top; y < draw_bot; ++y) {
                        pixels.row(y)[static_cast <std::size_t>(x)] = col;
                    }

                    old_y = screen_y;
                    if (old_y <= 0) break; // Column fully occluded
                }

                d += 1.0f + d * 0.016f; // Progressive distance step
            }
        }
    }
}

namespace {
const registration card{{
    .number = 43,
    .name = "Fractal Landscape Flight",
    .original_file = "SCAPE.PAS & SCAPE2.PAS (Bas van Gaalen, 1994)",
    .author = "Bas van Gaalen",
    .math_formula = "y_s = y_h - (H(u,v) - z_cam)·S_z / d; draw_col(y_s, old_y, col)",
    .description = "Diamond-square fractal terrain flyover with column projection, altitude zoning, and flight camera.",
    .controls_hint = "Space: New Terrain | Arrows: Pitch/Turn | W/S: Altitude | +/-: Speed | R: Reset",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <fractal_landscape_effect>();
    }}};
} // namespace

} // namespace demoscene
