#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <vector>
#include <array>
#include <euler/vector/vector.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/quaternion/quaternion_ops.hh>

namespace demoscene {

/**
 * @brief 3D Rotating Gravitational Potential Well & Accretion Vortex.
 *
 * Origin: ROT7.PAS by Bas van Gaalen (Holland, June 22, 1994).
 *
 * Demonstrates:
 * - 3D warped gravitational spacetime funnel mesh and discrete potential well.
 * - 3-axis Euler and quaternion rotational kinematics using euler::quaternion<float>.
 * - Perspective depth projection: Xp = (Xc·Z - X·Zc) / (Z - Zc) + center.
 * - Keplerian particle accretion disk orbiting the central singularity.
 * - Authentic 1994 VGA DAC palette with cyan/emerald depth grading.
 */
class gravitational_well_effect final : public effect_base {
public:
    gravitational_well_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();
    void init_palette();
    void init_grid();
    void init_particles();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    static constexpr int grid_size = 13;
    static constexpr int total_grid_points = grid_size * grid_size; // 169 points
    std::array<euler::vec3<float>, total_grid_points> m_base_points{};

    struct particle {
        float radius;
        float angle;
        float speed;
        float z_offset;
        uint8_t color;
    };
    static constexpr size_t particle_count = 160;
    std::vector<particle> m_particles;

    int m_mode = 0;          // 0 = Authentic Points, 1 = Wireframe Mesh, 2 = Gravitational Vortex + Accretion Disk
    int m_theme = 0;         // 0 = Emerald Cyan (Authentic 1994), 1 = Event Horizon Violet, 2 = Solar Flare
    float m_well_depth = 1.0f;
    float m_zoom = 140.0f;
    float m_time = 0.0f;

    euler::quaternion<float> m_orientation{euler::quaternion<float>::identity()};
    euler::vec3<float> m_angular_velocity{-0.25f, 0.5f, 0.25f};
};

} // namespace demoscene
