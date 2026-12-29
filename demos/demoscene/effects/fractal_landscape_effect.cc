#include "../gallery/effect_base.hh"
#include "../screen/display.hh"
#include "../gallery/effects.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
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
class fractal_landscape_effect final : public effect_base {
public:
    fractal_landscape_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    static constexpr int map_size = 256;
    static constexpr int map_mask = map_size - 1;

    void init_palette();
    void generate_terrain();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::array<uint8_t, map_size * map_size> m_heightmap{};

    // The far terrain's fog: for each of fog_levels amounts, the palette entry nearest each
    // entry's colour taken toward the horizon's haze
    static constexpr int fog_levels = 32;
    std::array<std::array<uint8_t, 256>, fog_levels> m_fog{};

    // Flight camera
    float m_cam_x = 0.0f;
    float m_cam_y = 0.0f;
    float m_cam_z = 95.0f;
    float m_cam_yaw = 0.0f;
    float m_cam_pitch = 0.0f;
    float m_speed = 35.0f;

    uint32_t m_rng_state = 123456789;
    uint32_t rand_u32();
    float rand_f();
};

} // namespace

fractal_landscape_effect::fractal_landscape_effect() {
    init_palette();
    generate_terrain();
    reset();
}

uint32_t fractal_landscape_effect::rand_u32() {
    m_rng_state ^= m_rng_state << 13;
    m_rng_state ^= m_rng_state >> 17;
    m_rng_state ^= m_rng_state << 5;
    return m_rng_state;
}

float fractal_landscape_effect::rand_f() {
    return static_cast<float>(rand_u32() & 0xFFFF) / 65535.0f;
}

void fractal_landscape_effect::init_palette() {
    std::array<neutrino::color, 256> colors{};

    // 0..31: Sky Horizon Gradient (Navy to pale atmospheric haze)
    for (int i = 0; i < 32; ++i) {
        const float t = static_cast<float>(i) / 31.0f;
        const uint8_t r = static_cast<uint8_t>(20.0f + t * 90.0f);
        const uint8_t g = static_cast<uint8_t>(35.0f + t * 110.0f);
        const uint8_t b = static_cast<uint8_t>(80.0f + t * 140.0f);
        colors[static_cast<size_t>(i)] = neutrino::color(r, g, b);
    }

    // 32..63: Ocean / Water (Deep Azure to Turquoise)
    for (int i = 0; i < 32; ++i) {
        const float t = static_cast<float>(i) / 31.0f;
        const uint8_t r = static_cast<uint8_t>(t * 30.0f);
        const uint8_t g = static_cast<uint8_t>(40.0f + t * 120.0f);
        const uint8_t b = static_cast<uint8_t>(100.0f + t * 140.0f);
        colors[static_cast<size_t>(32 + i)] = neutrino::color(r, g, b);
    }

    // 64..79: Sandy Shoreline Beach
    for (int i = 0; i < 16; ++i) {
        const float t = static_cast<float>(i) / 15.0f;
        const uint8_t r = static_cast<uint8_t>(190.0f + t * 50.0f);
        const uint8_t g = static_cast<uint8_t>(170.0f + t * 40.0f);
        const uint8_t b = static_cast<uint8_t>(90.0f + t * 30.0f);
        colors[static_cast<size_t>(64 + i)] = neutrino::color(r, g, b);
    }

    // 80..143: Green Valleys & Forests (64 colors)
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        const uint8_t r = static_cast<uint8_t>(20.0f + t * 60.0f);
        const uint8_t g = static_cast<uint8_t>(80.0f + t * 140.0f);
        const uint8_t b = static_cast<uint8_t>(25.0f + t * 40.0f);
        colors[static_cast<size_t>(80 + i)] = neutrino::color(r, g, b);
    }

    // 144..191: Rocky Mountain Crags (48 colors)
    for (int i = 0; i < 48; ++i) {
        const float t = static_cast<float>(i) / 47.0f;
        const uint8_t r = static_cast<uint8_t>(80.0f + t * 85.0f);
        const uint8_t g = static_cast<uint8_t>(75.0f + t * 75.0f);
        const uint8_t b = static_cast<uint8_t>(70.0f + t * 70.0f);
        colors[static_cast<size_t>(144 + i)] = neutrino::color(r, g, b);
    }

    // 192..255: Snow-Capped Glaciers (64 colors)
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        const uint8_t val = static_cast<uint8_t>(190.0f + t * 65.0f);
        colors[static_cast<size_t>(192 + i)] = neutrino::color(val, val, val);
    }
    for (std::size_t i = 0; i < colors.size(); ++i) {
        m_canvas.set_palette_color(static_cast<int>(i), colors[i]);
    }

    // Fog takes a colour 60% of the way to the haze at the horizon, the sky's entry 31, at most
    const neutrino::color haze = colors[31];
    const auto toward = [](std::uint8_t from, std::uint8_t to, float k) {
        return static_cast<float>(from) + (static_cast<float>(to) - static_cast<float>(from)) * k;
    };
    for (int level = 0; level < fog_levels; ++level) {
        const float k = 0.6f * static_cast<float>(level) / static_cast<float>(fog_levels - 1);
        for (std::size_t c = 0; c < colors.size(); ++c) {
            const float r = toward(colors[c].r, haze.r, k);
            const float g = toward(colors[c].g, haze.g, k);
            const float b = toward(colors[c].b, haze.b, k);
            std::size_t nearest = 0;
            float best = std::numeric_limits<float>::max();
            for (std::size_t e = 0; e < colors.size(); ++e) {
                const float dr = static_cast<float>(colors[e].r) - r;
                const float dg = static_cast<float>(colors[e].g) - g;
                const float db = static_cast<float>(colors[e].b) - b;
                const float distance = dr * dr + dg * dg + db * db;
                if (distance < best) {
                    best = distance;
                    nearest = e;
                }
            }
            m_fog[static_cast<std::size_t>(level)][c] = static_cast<uint8_t>(nearest);
        }
    }
}

void fractal_landscape_effect::generate_terrain() {
    m_heightmap.fill(0);

    // Seed 4 corners for toroidal continuity
    const float initial_corner = rand_f() * 80.0f + 20.0f;
    m_heightmap[0] = static_cast<uint8_t>(initial_corner);
    m_heightmap[map_size - 1] = static_cast<uint8_t>(initial_corner);
    m_heightmap[(map_size - 1) * map_size] = static_cast<uint8_t>(initial_corner);
    m_heightmap[(map_size - 1) * map_size + (map_size - 1)] = static_cast<uint8_t>(initial_corner);

    // Diamond-Square toroidal fractal generation
    float roughness = 70.0f;
    for (int step = map_size; step > 1; step /= 2) {
        const int half = step / 2;

        // Diamond step
        for (int y = half; y < map_size; y += step) {
            for (int x = half; x < map_size; x += step) {
                const int a = m_heightmap[((y - half) & map_mask) * map_size + ((x - half) & map_mask)];
                const int b = m_heightmap[((y - half) & map_mask) * map_size + ((x + half) & map_mask)];
                const int c = m_heightmap[((y + half) & map_mask) * map_size + ((x - half) & map_mask)];
                const int d = m_heightmap[((y + half) & map_mask) * map_size + ((x + half) & map_mask)];
                const float avg = static_cast<float>(a + b + c + d) * 0.25f;
                const float val = avg + (rand_f() - 0.5f) * roughness;
                m_heightmap[y * map_size + x] = static_cast<uint8_t>(std::clamp(val, 0.0f, 255.0f));
            }
        }

        // Square step
        for (int y = 0; y < map_size; y += half) {
            for (int x = (y + half) % step; x < map_size; x += step) {
                const int a = m_heightmap[((y - half) & map_mask) * map_size + x];
                const int b = m_heightmap[((y + half) & map_mask) * map_size + x];
                const int c = m_heightmap[y * map_size + ((x - half) & map_mask)];
                const int d = m_heightmap[y * map_size + ((x + half) & map_mask)];
                const float avg = static_cast<float>(a + b + c + d) * 0.25f;
                const float val = avg + (rand_f() - 0.5f) * roughness;
                m_heightmap[y * map_size + x] = static_cast<uint8_t>(std::clamp(val, 0.0f, 255.0f));
            }
        }

        roughness *= 0.53f; // Fractal decay
    }
}

void fractal_landscape_effect::reset() {
    m_cam_x = 0.0f;
    m_cam_y = 0.0f;
    m_cam_z = 95.0f;
    m_cam_yaw = 0.0f;
    m_cam_pitch = 0.0f;
    m_speed = 35.0f;
}

void fractal_landscape_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());

    if (in.pressed(neutrino::key::space)) {
        m_rng_state += 99991;
        generate_terrain();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (in.held(neutrino::key::left))  m_cam_yaw -= 1.4f * dt_sec;
    if (in.held(neutrino::key::right)) m_cam_yaw += 1.4f * dt_sec;
    if (in.held(neutrino::key::up))    m_cam_pitch = std::min(45.0f, m_cam_pitch + 40.0f * dt_sec);
    if (in.held(neutrino::key::down))  m_cam_pitch = std::max(-35.0f, m_cam_pitch - 40.0f * dt_sec);

    if (in.held(neutrino::key::w)) m_cam_z = std::min(220.0f, m_cam_z + 45.0f * dt_sec);
    if (in.held(neutrino::key::s)) m_cam_z = std::max(20.0f, m_cam_z - 45.0f * dt_sec);

    if (in.held(neutrino::key::equals) || in.held(neutrino::key::kp_plus)) {
        m_speed = std::min(90.0f, m_speed + 25.0f * dt_sec);
    }
    if (in.held(neutrino::key::minus) || in.held(neutrino::key::kp_minus)) {
        m_speed = std::max(5.0f, m_speed - 25.0f * dt_sec);
    }

    // Advance flight position along yaw direction
    m_cam_x += std::sin(m_cam_yaw) * m_speed * dt_sec;
    m_cam_y += std::cos(m_cam_yaw) * m_speed * dt_sec;

    // Minimum camera altitude above terrain
    const int u = static_cast<int>(m_cam_x) & map_mask;
    const int v = static_cast<int>(m_cam_y) & map_mask;
    const float ground = static_cast<float>(m_heightmap[v * map_size + u]);
    if (m_cam_z < ground + 14.0f) {
        m_cam_z = ground + 14.0f;
    }
}

void fractal_landscape_effect::render(const neutrino::rect& viewport) {
    constexpr int w = screen_width;
    constexpr int h = screen_height;
    constexpr float fov = 1.15f; // Field of view in radians (~66 degrees)
    const float fov_step = fov / static_cast<float>(w);

    const int horizon_y = 100 + static_cast<int>(m_cam_pitch);

    WITH_PIXELS(m_canvas, pixels) {
        // Raymarch column projection
        for (int x = 0; x < w; ++x) {
            const float ray_angle = m_cam_yaw + (static_cast<float>(x) - 160.0f) * fov_step;
            const float sin_a = std::sin(ray_angle);
            const float cos_a = std::cos(ray_angle);

            int old_y = h;
            float d = 8.0f;

            while (d < 260.0f) {
                const float px = m_cam_x + sin_a * d;
                const float py = m_cam_y + cos_a * d;

                const int u = static_cast<int>(px) & map_mask;
                const int v = static_cast<int>(py) & map_mask;
                const uint8_t height = m_heightmap[v * map_size + u];

                // Perspective height projection
                const int screen_y = horizon_y - static_cast<int>((static_cast<float>(height) - m_cam_z) * 115.0f / d);

                if (screen_y < old_y) {
                    const int draw_top = std::max(0, screen_y);
                    const int draw_bot = std::min(h, old_y);

                    // Determine altitude color with distance fog
                    uint8_t col = 80;
                    if (height < 35) {
                        col = static_cast<uint8_t>(32 + (height % 32)); // Water
                    } else if (height < 50) {
                        col = static_cast<uint8_t>(64 + ((height - 35) % 16)); // Sand
                    } else if (height < 115) {
                        col = static_cast<uint8_t>(80 + ((height - 50) % 64)); // Grass
                    } else if (height < 165) {
                        col = static_cast<uint8_t>(144 + ((height - 115) % 48)); // Rock
                    } else {
                        col = static_cast<uint8_t>(192 + ((height - 165) % 64)); // Snow
                    }

                    // Fog fade for distant terrain
                    if (d > 140.0f) {
                        const float fog = (d - 140.0f) / 120.0f;    // below 1: d stays under 260
                        const auto level = static_cast<std::size_t>(fog * (fog_levels - 1) + 0.5f);
                        col = m_fog[level][col];
                    }

                    for (int y = draw_top; y < draw_bot; ++y) {
                        pixels.row(y)[static_cast<size_t>(x)] = col;
                    }

                    old_y = screen_y;
                    if (old_y <= 0) break; // Column fully occluded
                }

                d += 1.0f + d * 0.016f; // Progressive distance step
            }

            // Draw sky above the highest terrain peak
            for (int y = 0; y < old_y && y < h; ++y) {
                const int sky_idx = std::clamp((y * 31) / std::max(1, horizon_y), 0, 31);
                pixels.row(y)[static_cast<size_t>(x)] = static_cast<uint8_t>(sky_idx);
            }
        }
    }

    m_canvas.present(viewport);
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
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<fractal_landscape_effect>();
    }}};
} // namespace

} // namespace demoscene
