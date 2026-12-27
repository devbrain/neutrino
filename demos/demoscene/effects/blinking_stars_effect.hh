#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <array>
#include <vector>
#include <neutrino/random.hh>

namespace demoscene {

/**
 * @brief Asynchronous Twinkling & Blinking Stars with Diffraction Flare Bitmasks.
 *
 * Origin: STARS2.PAS by Bas van Gaalen (1995).
 *
 * Demonstrates:
 * - Asynchronous stellar twinkling with 20-phase luminance envelopes.
 * - Dual 5x5 diffraction spike flare bitmasks (compact cross -> extended stellar flare).
 * - Multi-band DAC palette organization (6 spectral color groups: Red, Green, Blue, Yellow, Cyan, White).
 * - Constellation line graph synthesis between neighboring stellar peaks.
 * - Real-time meteor / shooting star streaks.
 */
class blinking_stars_effect final : public effect_base {
public:
    blinking_stars_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void reset_stars();
    void spawn_meteor();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    struct star {
        int x;
        int y;
        int phase;
        int color_group;
        int duration;
        bool active;
    };

    struct meteor {
        float x;
        float y;
        float vx;
        float vy;
        float life;
        bool active;
    };

    static constexpr size_t max_stars = 300;
    std::vector<star> m_stars;
    size_t m_star_count = 120;

    std::vector<meteor> m_meteors;

    int m_sky_mode = 0;      // 0 = Authentic 1995 Stars, 1 = Constellation Graph, 2 = Galactic Cluster
    int m_theme = 0;         // 0 = Authentic Spectral Rainbow, 1 = Diamond White, 2 = Cyberpunk Neon
    float m_meteor_timer = 0.0f;
    float m_nebula_time = 0.0f;

    neutrino::random_generator m_rng{1995};
};

} // namespace demoscene
