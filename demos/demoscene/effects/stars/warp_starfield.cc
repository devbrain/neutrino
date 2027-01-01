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
 * @brief A warp starfield: stars flying at the viewer in perspective, each drawn as a streak from
 *        where it was a 60th of a second before.
 *
 * 250 stars lie in a box in front of the viewer, each with a speed of its own, 0.8 to 1.19 times
 * the warp speed. A star's z falls at its speed, and one that comes within 10 of the viewer
 * starts again at the far end, z = 1000, at a random x and y. A star is drawn at centre +
 * 260·(x, y) / z: a blue-white streak from where it shows to a camera as far back as the star goes
 * in a 60th of a second, and a white dot, larger when near. Brightness and opacity grow with
 * 1 - z / 1000, so stars fade in from the distance.
 *
 * After: the gallery's own, after the idea of STARS.PAS (Bas van Gaalen); not a translation. Up
 * and Down change the warp speed, H held goes 3.5 times as fast, and R starts over.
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
        return "The gallery's own STARS: a starfield in perspective, each star an anti-aliased streak, its warp "
               "speed steered.";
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

    m_warp_speed = euler::clamp(
        m_warp_speed + 400.0f * dt_sec * held_axis(in, neutrino::key::down, neutrino::key::up), 50.0f, 1200.0f);

    m_hyperdrive = in.held(neutrino::key::h);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    // The stars come toward the camera
    const float speed = effective_speed();
    for (auto& s : m_stars) {
        s.pos.z() -= speed * s.speed_scale * dt_sec;

        // One within 10 of the camera starts again at the far end
        if (s.pos.z() <= 10.0f) {
            respawn_star(s, false);
        }
    }
}

void warp_starfield::render(const neutrino::rect& viewport) {
    // A blue-black background
    neutrino::draw_rect_fill(viewport, neutrino::color{2, 4, 8, 255});

    const euler::point2 <float> centre =
        euler::point2 <float>{static_cast <float>(viewport.x), static_cast <float>(viewport.y)}
        + euler::vec2 <float>{static_cast <float>(viewport.w), static_cast <float>(viewport.h)} * 0.5f;
    // The camera at the stars' origin; update() respawns every star by depth 10, so none is skipped
    const perspective_params view{.centre = centre, .focal = 260.0f, .min_depth = 10.0f};
    const float speed = effective_speed();

    for (const auto& s : m_stars) {
        // screen = centre + focal·(x, y) / z
        const std::optional <projected_point> head = perspective(s.pos, view);
        if (!head) continue;
        const euler::point2 <float> curr = head->position;

        // Depth cueing: nearby stars are brighter and slightly larger
        const float z_factor = euler::saturate(1.0f - s.pos.z() / 1000.0f);
        const std::uint8_t brightness = static_cast <std::uint8_t>(50 + z_factor * 205);
        const std::uint8_t alpha = static_cast <std::uint8_t>(80 + z_factor * 175);

        if (curr.x >= viewport.x && curr.x < viewport.x + viewport.w &&
            curr.y >= viewport.y && curr.y < viewport.y + viewport.h) {

            // A streak from where the star was a streak's time ago: the star seen from a camera that
            // much further back
            perspective_params tail_view = view;
            tail_view.camera = speed * s.speed_scale * streak_seconds;
            const euler::point2 <float> prev = perspective(s.pos, tail_view).value().position;
            const neutrino::render_pos p_prev{prev.x, prev.y};
            const neutrino::render_pos p_curr{curr.x, curr.y};

            // Blue-white
            neutrino::color streak_color{
                brightness,
                static_cast <std::uint8_t>(brightness * 0.95f),
                255,
                alpha
            };
            neutrino::draw_line_aa(p_prev, p_curr, streak_color);

            // The star's head, white
            const float dot_radius = (z_factor > 0.7f) ? 2.0f : 1.0f;
            neutrino::draw_circle_fill(p_curr, dot_radius, neutrino::color{255, 255, 255, alpha});
        }
    }
}

std::unique_ptr <effect_base> make_warp_starfield() {
    return std::make_unique <warp_starfield>();
}

} // namespace demoscene
