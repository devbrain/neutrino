#pragma once

#include "effect_base.hh"

#include <vector>
#include <euler/vector/vector.hh>
#include <neutrino/random.hh>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's Warp Starfield (STARS.PAS).
 *
 * Demonstrates:
 * - 3D depth perspective projection using euler::vec3<float>.
 * - Anti-aliased velocity motion streaks with neutrino::draw_line_aa().
 * - Dynamic warp acceleration (hyperdrive mode).
 */
class stars_effect final : public effect_base {
public:
    stars_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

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

} // namespace demoscene
