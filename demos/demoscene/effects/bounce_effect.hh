#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's Bouncing Spheres (BOUNCE.PAS).
 *
 * Demonstrates:
 * - Kinematic bouncing physics with gravity integration, velocity damping, and restitution.
 * - Dynamic squash & stretch deformation upon floor impact preserving sphere volume.
 * - Real-time perspective elliptical shadow projection scaling with altitude.
 * - 3D spherical Lambertian diffuse shading with specular highlight.
 */
class bounce_effect final : public effect_base {
public:
    bounce_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    struct ball {
        float x = 0.0f;
        float y = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float radius = 16.0f;
        float squash = 0.0f;
        uint8_t base_color_idx = 40;
    };

    void init_palette();
    void reset_balls();
    void render_shaded_sphere(const neutrino::canvas_lock<neutrino::image_kind::indexed>& pixels,
                              int cx, int cy, float rx, float ry, uint8_t base_col);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::vector<ball> m_balls;

    float m_gravity = 480.0f;
    float m_restitution = 0.82f;
    float m_floor_y = 175.0f;
    int m_theme = 0; // 0 = Multi-Colored Rubber, 1 = Polished Chrome, 2 = Fiery Magma
};

} // namespace demoscene
