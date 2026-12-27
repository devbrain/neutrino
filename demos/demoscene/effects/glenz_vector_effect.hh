#pragma once

#include "effect_base.hh"
#include "../screen.hh"

#include <array>
#include <vector>
#include <euler/vector/vector.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/quaternion/quaternion_ops.hh>

namespace demoscene {

/**
 * @brief 3D Glenz Vector Polyhedron with Additive Translucent Facets.
 *
 * Origin: Classic Amiga Megademo (Red Sector) & glenzcube.cpp by Johan Gardhage.
 *
 * Demonstrates:
 * - 3D rotating translucent polyhedron rendered with both front and back faces.
 * - Additive blending per rasterized pixel: framebuffer[y, x] += color.
 * - Overlapping crystal faces create luminous internal seams and gem-like refraction.
 * - 3D quaternion rotation via euler::quaternion<float> with hoisted matrix transforms.
 * - Multiple polyhedra: Glenz Cube, Diamond Octahedron, and a Star (stellated cube).
 */
class glenz_vector_effect final : public effect_base {
public:
    glenz_vector_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

    enum class PolyType {
        Cube = 0,
        Octahedron,
        StarOctangula,
        Count
    };

private:
    void reset();

    struct Face {
        std::vector<int> vertex_indices;
        uint8_t base_color;
    };

    struct Model {
        std::vector<euler::vec3<float>> vertices;
        std::vector<Face> faces;
    };

    void init_palette();
    void build_models();
    void draw_glenz_polygon(const std::vector<std::pair<int, int>>& pts, uint8_t color,
                            const neutrino::canvas_lock<neutrino::image_kind::indexed>& px);

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);

    std::vector<Model> m_models;
    PolyType m_poly_type = PolyType::Cube;
    int m_theme = 0; // 0=Ruby Crystal, 1=Emerald Gem, 2=Sapphire Neon, 3=Amethyst Violet

    euler::quaternion<float> m_orientation{euler::quaternion<float>::identity()};
    euler::vec3<float> m_angular_velocity{0.6f, 0.9f, 0.4f};
    float m_zoom = 160.0f;
    float m_time = 0.0f;
};

} // namespace demoscene
