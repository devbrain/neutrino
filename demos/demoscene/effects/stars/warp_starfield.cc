#include "stars.hh"

#include <vector>
#include <euler/vector/vector.hh>
#include <neutrino/random.hh>
#include <cmath>
#include <algorithm>
#include <neutrino/video/painter/primitives.hh>

#include <string_view>

#include <memory>

namespace demoscene {

namespace {

/**
 * @brief Reconstruction of Bas van Gaalen's Warp Starfield (STARS.PAS).
 *
 * Demonstrates:
 * - 3D depth perspective projection using euler::vec3<float>.
 * - Anti-aliased velocity motion streaks with neutrino::draw_line_aa().
 * - Dynamic warp acceleration (hyperdrive mode).
 */
class warp_starfield final : public effect_base {
public:
    warp_starfield();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = xc + x·D / z; y' = yc + y·D / z; z ← z - v·dt";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "STARS: perspective-correct starfield with anti-aliased velocity streaks and warp acceleration.";
    }

private:
    void reset();

    struct star {
        euler::vec3<float> pos;
        float prev_proj_x = 0.0f;
        float prev_proj_y = 0.0f;
        float speed_scale = 1.0f;
    };

    void respawn_star(star& s, bool random_z = false);

    static constexpr size_t star_count = 250;
    std::vector<star> m_stars;
    float m_warp_speed = 350.0f;
    bool m_hyperdrive = false;
    neutrino::random_generator m_rng{1994}; // the same sky every run
};

} // namespace

warp_starfield::warp_starfield()
    : m_stars(star_count)
{
    reset();
}

void warp_starfield::respawn_star(star& s, bool random_z) {
    const float rx = static_cast<float>(m_rng.between(-400, 399));
    const float ry = static_cast<float>(m_rng.between(-300, 299));
    const float rz = random_z ? static_cast<float>(m_rng.between(100, 999)) : 1000.0f;

    s.pos = euler::vec3<float>{rx, ry, rz};
    s.speed_scale = 0.8f + static_cast<float>(m_rng.between(0, 39)) * 0.01f;

    constexpr float focal_length = 250.0f;
    s.prev_proj_x = 320.0f + (rx * focal_length) / rz;
    s.prev_proj_y = 200.0f + (ry * focal_length) / rz;
}

void warp_starfield::reset() {
    for (auto& s : m_stars) {
        respawn_star(s, true);
    }
}

void warp_starfield::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast<float>(dt.count());

    // Interactive controls
    if (in.held(neutrino::key::up))   m_warp_speed = std::min(1200.0f, m_warp_speed + 400.0f * dt_sec);
    if (in.held(neutrino::key::down)) m_warp_speed = std::max(50.0f, m_warp_speed - 400.0f * dt_sec);

    m_hyperdrive = in.held(neutrino::key::h);

    if (in.pressed(neutrino::key::r)) {
        m_warp_speed = 350.0f;
        reset();
    }

    const float effective_speed = m_warp_speed * (m_hyperdrive ? 3.5f : 1.0f);

    // Advance stars toward camera (decreasing z)
    for (auto& s : m_stars) {
        s.pos.z() -= effective_speed * s.speed_scale * dt_sec;

        // If star passes behind the camera, respawn at far boundary
        if (s.pos.z() <= 10.0f) {
            respawn_star(s, false);
        }
    }
}

void warp_starfield::render(const neutrino::rect& viewport) {
    // Fill deep interstellar black
    neutrino::draw_rect_fill(viewport, neutrino::color{2, 4, 8, 255});

    const float center_x = static_cast<float>(viewport.x) + static_cast<float>(viewport.w) * 0.5f;
    const float center_y = static_cast<float>(viewport.y) + static_cast<float>(viewport.h) * 0.5f;
    constexpr float focal_length = 260.0f;

    for (auto& s : m_stars) {
        if (s.pos.z() <= 10.0f) continue;

        // Perspective divide: screen = center + (world * focal) / z
        const float inv_z = focal_length / s.pos.z();
        const float curr_x = center_x + s.pos.x() * inv_z;
        const float curr_y = center_y + s.pos.y() * inv_z;

        // Depth cueing: nearby stars are brighter and slightly larger
        const float z_factor = std::clamp(1.0f - s.pos.z() / 1000.0f, 0.0f, 1.0f);
        const uint8_t brightness = static_cast<uint8_t>(50 + z_factor * 205);
        const uint8_t alpha = static_cast<uint8_t>(80 + z_factor * 175);

        // Check if inside screen boundaries
        if (curr_x >= viewport.x && curr_x < viewport.x + viewport.w &&
            curr_y >= viewport.y && curr_y < viewport.y + viewport.h) {

            // Draw anti-aliased velocity streak from previous frame's projected point
            const neutrino::render_pos p_prev{s.prev_proj_x, s.prev_proj_y};
            const neutrino::render_pos p_curr{curr_x, curr_y};

            // Electric blue/white streak
            neutrino::color streak_color{
                brightness,
                static_cast<uint8_t>(brightness * 0.95f),
                255,
                alpha
            };
            neutrino::draw_line_aa(p_prev, p_curr, streak_color);

            // Draw bright star head
            const float dot_radius = (z_factor > 0.7f) ? 2.0f : 1.0f;
            neutrino::draw_circle_fill(p_curr, dot_radius, neutrino::color{255, 255, 255, alpha});
        }

        s.prev_proj_x = curr_x;
        s.prev_proj_y = curr_y;
    }
}

std::unique_ptr <effect_base> make_warp_starfield() {
    return std::make_unique <warp_starfield>();
}

} // namespace demoscene
