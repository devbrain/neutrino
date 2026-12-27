#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <euler/angles/radian.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/quaternion/quaternion_ops.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

namespace demoscene {

/**
 * @brief Reconstruction and expansion of Bas van Gaalen's Vectorballs (BOPS.PAS).
 *
 * Demonstrates:
 * - 3D vectorball structures (rotating cube, double helix, torus knot) rotated via euler::quaternion<float>.
 * - Painter's Algorithm depth sorting for correct ball occlusion.
 * - Perspective 1/z ball radius scaling and 3D spherical Lambertian + specular shading.
 * - Dynamic color themes and interactive orbital controls.
 */
class vectorballs_effect final : public effect_base {
public:
    vectorballs_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    struct ball {
        euler::vec3<float> local_pos;
        float radius = 10.0f;
    };

    void init_palette();
    void build_shape(int shape_idx);
    void draw_shaded_ball(int cx, int cy, float radius, uint8_t base_col,
                          const neutrino::canvas_lock<neutrino::image_kind::indexed>& pixels);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::vector<ball> m_balls;

    euler::quaternion<float> m_orientation;
    euler::vec3<float> m_angular_velocity{0.6f, 0.9f, 0.4f};
    float m_zoom = 220.0f;
    float m_time = 0.0f;

    int m_shape_idx = 0;   // 0 = 3D Cube (3x3x3, hollow), 1 = Double Helix, 2 = Torus Knot
    int m_color_theme = 0; // 0 = Metallic Chrome, 1 = Synthwave Magenta, 2 = Emerald Gold
};

} // namespace demoscene
