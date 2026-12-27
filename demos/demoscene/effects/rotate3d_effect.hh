#pragma once

#include "effect_base.hh"

#include <vector>
#include <euler/angles/degree.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/quaternion/quaternion_ops.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>
#include <neutrino/video/color.hh>

namespace demoscene {

/**
 * @brief Reconstruction of Bas van Gaalen's 3D Rotation routines (ROTATE1.PAS, ROT3.PAS).
 *
 * Demonstrates:
 * - 3D orientation tracking using euler::quaternion<float> (eliminating gimbal lock).
 * - Perspective divide: x' = x·d / (z + z0).
 * - Sub-pixel anti-aliased vector rendering using neutrino::draw_line_aa().
 */
class rotate3d_effect final : public effect_base {
public:
    rotate3d_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

private:
    void reset();

    struct edge {
        size_t a;
        size_t b;
    };

    struct face {
        size_t v0, v1, v2;
        neutrino::color base_color;
    };

    void build_mesh(int model_index);

    std::vector<euler::vec3<float>> m_base_vertices;
    std::vector<edge> m_edges;
    std::vector<face> m_faces;

    euler::quaternion<float> m_orientation;
    euler::vec3<float> m_angular_velocity{0.5f, 0.8f, 0.3f};
    float m_zoom = 280.0f;
    int m_current_model = 0; // 0 = Octahedron, 1 = Icosahedron, 2 = Cube
};

} // namespace demoscene
