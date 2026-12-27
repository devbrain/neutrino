#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

namespace demoscene {

/**
 * @brief Reconstruction and expansion of Bas van Gaalen's Screen Sweep (SWEEP.PAS).
 *
 * Demonstrates:
 * - 360-degree rotating polar beam with Bresenham line sweep.
 * - Analog CRT phosphor persistence and linear decay trails.
 * - Dynamic radar targets (blips) illuminated during beam passage with heading lines.
 * - Concentric range rings, cardinal azimuth markers, and sonar/radar display modes.
 */
class radar_sweep_effect final : public effect_base {
public:
    radar_sweep_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    struct target_blip {
        euler::vec2<float> pos;
        euler::vec2<float> vel;
        float intensity = 0.0f;
    };

    void init_palette();
    void reset_targets();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::vector<target_blip> m_targets;

    float m_angle = 0.0f;
    float m_sweep_speed = 2.0f; // Radians per second
    float m_time = 0.0f;

    bool m_show_grid = true;
    int m_color_theme = 0; // 0 = P31 Green, 1 = P20 Amber, 2 = Sonar Blue
};

} // namespace demoscene
