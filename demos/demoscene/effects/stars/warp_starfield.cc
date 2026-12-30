#include "stars.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/view3d.hh"

#include <neutrino/random.hh>
#include <neutrino/video/painter/primitives.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/vector/vector.hh>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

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
        euler::vec3 <float> pos;
        float speed_scale = 1.0f;
    };

    void respawn_star(star& s, bool random_z = false);
    [[nodiscard]] float effective_speed() const noexcept { return m_warp_speed * (m_hyperdrive ? 3.5f : 1.0f); }

    // A streak covers the way a star goes in a 60th of a second
    static constexpr float streak_seconds = 1.0f / 60.0f;

    static constexpr std::size_t star_count = 250;
    std::vector <star> m_stars;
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
    const float rx = static_cast <float>(m_rng.between(-400, 399));
    const float ry = static_cast <float>(m_rng.between(-300, 299));
    const float rz = random_z ? static_cast <float>(m_rng.between(100, 999)) : 1000.0f;

    s.pos = euler::vec3 <float>{rx, ry, rz};
    s.speed_scale = 0.8f + static_cast <float>(m_rng.between(0, 39)) * 0.01f;
}

void warp_starfield::reset() {
    m_warp_speed = 350.0f;
    for (auto& s : m_stars) {
        respawn_star(s, true);
    }
}

void warp_starfield::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float dt_sec = static_cast <float>(dt.count());

    // Interactive controls
    m_warp_speed = euler::clamp(
        m_warp_speed + 400.0f * dt_sec * held_axis(in, neutrino::key::down, neutrino::key::up), 50.0f, 1200.0f);

    m_hyperdrive = in.held(neutrino::key::h);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // Advance stars toward camera (decreasing z)
    const float speed = effective_speed();
    for (auto& s : m_stars) {
        s.pos.z() -= speed * s.speed_scale * dt_sec;

        // If star passes behind the camera, respawn at far boundary
        if (s.pos.z() <= 10.0f) {
            respawn_star(s, false);
        }
    }
}

void warp_starfield::render(const neutrino::rect& viewport) {
    // Fill deep interstellar black
    neutrino::draw_rect_fill(viewport, neutrino::color{2, 4, 8, 255});

    const euler::point2 <float> centre =
        euler::point2 <float>{static_cast <float>(viewport.x), static_cast <float>(viewport.y)}
        + euler::vec2 <float>{static_cast <float>(viewport.w), static_cast <float>(viewport.h)} * 0.5f;
    // The camera at the stars' origin; update() respawns every star by depth 10, so none is skipped
    const perspective_params view{.centre = centre, .focal = 260.0f, .min_depth = 10.0f};
    const float speed = effective_speed();

    for (const auto& s : m_stars) {
        // Perspective divide: screen = center + (world * focal) / z
        const std::optional <projected_point> head = perspective(s.pos, view);
        if (!head) continue;
        const euler::point2 <float> curr = head->position;

        // Depth cueing: nearby stars are brighter and slightly larger
        const float z_factor = euler::saturate(1.0f - s.pos.z() / 1000.0f);
        const std::uint8_t brightness = static_cast <std::uint8_t>(50 + z_factor * 205);
        const std::uint8_t alpha = static_cast <std::uint8_t>(80 + z_factor * 175);

        // Check if inside screen boundaries
        if (curr.x >= viewport.x && curr.x < viewport.x + viewport.w &&
            curr.y >= viewport.y && curr.y < viewport.y + viewport.h) {

            // Draw anti-aliased velocity streak from where the star was a streak's time ago: the
            // star seen from a camera that much further back
            perspective_params tail_view = view;
            tail_view.camera = speed * s.speed_scale * streak_seconds;
            const euler::point2 <float> prev = perspective(s.pos, tail_view).value().position;
            const neutrino::render_pos p_prev{prev.x, prev.y};
            const neutrino::render_pos p_curr{curr.x, curr.y};

            // Electric blue/white streak
            neutrino::color streak_color{
                brightness,
                static_cast <std::uint8_t>(brightness * 0.95f),
                255,
                alpha
            };
            neutrino::draw_line_aa(p_prev, p_curr, streak_color);

            // Draw bright star head
            const float dot_radius = (z_factor > 0.7f) ? 2.0f : 1.0f;
            neutrino::draw_circle_fill(p_curr, dot_radius, neutrino::color{255, 255, 255, alpha});
        }
    }
}

std::unique_ptr <effect_base> make_warp_starfield() {
    return std::make_unique <warp_starfield>();
}

} // namespace demoscene
