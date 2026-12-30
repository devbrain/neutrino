#include "glenzes.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"
#include "../../raster/lines.hh"
#include "../../screen/display.hh"

#include <neutrino/coordinates.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <vector>
#include <euler/vector/vector.hh>
#include <euler/quaternion/quaternion.hh>
#include <euler/quaternion/quaternion_ops.hh>
#include <algorithm>
#include <cstring>
#include <memory>
#include <string_view>
#include <utility>
#include <euler/math/basic.hh>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own glenz vectors, not a port: translucent polyhedra whose facets add up.
 *
 * After the glenz vectors of Red Sector's Amiga megademo and Gardhage's glenzcube.cpp.
 *
 * Demonstrates:
 * - 3D rotating translucent polyhedron rendered with both front and back faces.
 * - Additive blending per rasterized pixel: framebuffer[y, x] += color.
 * - Overlapping crystal faces create luminous internal seams and gem-like refraction.
 * - 3D quaternion rotation via euler::quaternion<float> with hoisted matrix transforms.
 * - Multiple polyhedra: Glenz Cube, Diamond Octahedron, and a Star (stellated cube).
 */
class glenz_vector_effect final : public canvas_effect {
public:
    glenz_vector_effect();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P' = M·P; fb[y, x] = min(255, fb[y, x] + facet_intensity)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own: a translucent crystal polyhedron, its facets added up so that the overlapping "
               "ones show the seams inside it.";
    }

    enum class PolyType {
        Cube = 0,
        Octahedron,
        StarOctangula,
        Count
    };

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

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
    void draw_glenz_polygon(const std::vector<std::pair<int, int>>& pts,
                            const std::vector<neutrino::render_pos>& corners, uint8_t color,
                            const neutrino::canvas_lock<neutrino::image_kind::indexed>& px);

    std::vector<Model> m_models;
    PolyType m_poly_type = PolyType::Cube;
    int m_theme = 0; // 0=Ruby Crystal, 1=Emerald Gem, 2=Sapphire Neon, 3=Amethyst Violet

    euler::quaternion<float> m_orientation{euler::quaternion<float>::identity()};
    euler::vec3<float> m_angular_velocity{0.6f, 0.9f, 0.4f};
    float m_zoom = 160.0f;
};

} // namespace

glenz_vector_effect::glenz_vector_effect() {
    build_models();
    init_palette();
    reset();
}

void glenz_vector_effect::build_models() {
    m_models.resize(static_cast<size_t>(PolyType::Count));

    // ------------------------------------------------------------------------
    // Model 0: Glenz Cube (8 vertices, 6 quad faces)
    // ------------------------------------------------------------------------
    {
        auto& model = m_models[static_cast<size_t>(PolyType::Cube)];
        constexpr float s = 45.0f;
        model.vertices = {
            {-s, -s, -s}, { s, -s, -s}, { s,  s, -s}, {-s,  s, -s},
            {-s, -s,  s}, { s, -s,  s}, { s,  s,  s}, {-s,  s,  s}
        };
        model.faces = {
            {{0, 1, 2, 3}, 45}, // Front
            {{5, 4, 7, 6}, 45}, // Back
            {{4, 0, 3, 7}, 55}, // Left
            {{1, 5, 6, 2}, 55}, // Right
            {{4, 5, 1, 0}, 65}, // Top
            {{3, 2, 6, 7}, 65}  // Bottom
        };
    }

    // ------------------------------------------------------------------------
    // Model 1: Diamond Octahedron (6 vertices, 8 triangular faces)
    // ------------------------------------------------------------------------
    {
        auto& model = m_models[static_cast<size_t>(PolyType::Octahedron)];
        constexpr float r = 60.0f;
        model.vertices = {
            { 0,  r,  0}, // Top
            { 0, -r,  0}, // Bottom
            { r,  0,  0}, // Right
            {-r,  0,  0}, // Left
            { 0,  0,  r}, // Front
            { 0,  0, -r}  // Back
        };
        model.faces = {
            {{0, 2, 4}, 50}, {{0, 4, 3}, 55}, {{0, 3, 5}, 50}, {{0, 5, 2}, 55},
            {{1, 4, 2}, 60}, {{1, 3, 4}, 65}, {{1, 5, 3}, 60}, {{1, 2, 5}, 65}
        };
    }

    // ------------------------------------------------------------------------
    // Model 2: Star Polyhedron (stellated cube)
    // ------------------------------------------------------------------------
    {
        auto& model = m_models[static_cast<size_t>(PolyType::StarOctangula)];
        constexpr float s = 32.0f;
        constexpr float tip = 64.0f;
        // Inner cube + 6 pyramid tips
        model.vertices = {
            {-s, -s, -s}, { s, -s, -s}, { s,  s, -s}, {-s,  s, -s},
            {-s, -s,  s}, { s, -s,  s}, { s,  s,  s}, {-s,  s,  s},
            { tip, 0, 0}, {-tip, 0, 0}, {0,  tip, 0}, {0, -tip, 0}, {0, 0,  tip}, {0, 0, -tip}
        };
        // 24 triangular star facets
        model.faces = {
            {{8, 1, 2}, 40}, {{8, 2, 6}, 45}, {{8, 6, 5}, 40}, {{8, 5, 1}, 45},
            {{9, 0, 4}, 40}, {{9, 4, 7}, 45}, {{9, 7, 3}, 40}, {{9, 3, 0}, 45},
            {{10, 3, 2}, 50}, {{10, 2, 6}, 55}, {{10, 6, 7}, 50}, {{10, 7, 3}, 55},
            {{11, 0, 1}, 50}, {{11, 1, 5}, 55}, {{11, 5, 4}, 50}, {{11, 4, 0}, 55},
            {{12, 4, 5}, 60}, {{12, 5, 6}, 65}, {{12, 6, 7}, 60}, {{12, 7, 4}, 65},
            {{13, 0, 3}, 60}, {{13, 3, 2}, 65}, {{13, 2, 1}, 60}, {{13, 1, 0}, 65}
        };
    }
}

void glenz_vector_effect::init_palette() {
    switch (m_theme) {
    case 0: // Ruby Crystal Flame
        set_palette_curve(canvas(), 0, 255, power_ramp{{300.0f}, {180.0f, 2.0f}, {240.0f, 3.0f}});
        break;
    case 1: // Emerald Matrix Gem
        set_palette_curve(canvas(), 0, 255, power_ramp{{140.0f, 2.0f}, {290.0f}, {190.0f}});
        break;
    case 2: // Sapphire Cosmic Ice
        set_palette_curve(canvas(), 0, 255, power_ramp{{180.0f, 2.0f}, {220.0f}, {240.0f, 1.0f, 60.0f}});
        break;
    case 3: // Amethyst Violet
        set_palette_curve(canvas(), 0, 255, power_ramp{{255.0f}, {110.0f, 2.0f}, {280.0f}});
        break;
    }
    canvas().set_palette_color(0, neutrino::color(0, 0, 0)); // Black
}

void glenz_vector_effect::reset() {
    canvas().clear(0);
    init_palette();
    m_orientation = euler::quaternion<float>::identity();
    m_angular_velocity = {0.6f, 0.9f, 0.4f};
    m_zoom = 160.0f;
}

void glenz_vector_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::p)) {
        m_poly_type = cycle(m_poly_type, PolyType::Count);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme = cycle(m_theme, 4);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_zoom = euler::clamp(m_zoom + 80.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 60.0f, 300.0f);

    m_angular_velocity[1] = euler::clamp(
        m_angular_velocity[1] + 2.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), -8.0f, 8.0f);
    m_angular_velocity[0] = euler::clamp(
        m_angular_velocity[0] + 2.0f * delta * held_axis(in, neutrino::key::up, neutrino::key::down), -8.0f, 8.0f);

    // Quaternion auto-rotation
    const float speed = m_angular_velocity.length();
    if (speed > 1e-4f) {
        const euler::vec3<float> axis = m_angular_velocity.normalized();
        const euler::radian<float> angle_delta = euler::radian<float>(speed * delta);
        const euler::quaternion<float> delta_rot = euler::quaternion<float>::from_axis_angle(axis, angle_delta);
        m_orientation = (delta_rot * m_orientation).normalized();
    }
}

void glenz_vector_effect::draw_glenz_polygon(const std::vector<std::pair<int, int>>& pts,
                                             const std::vector<neutrino::render_pos>& corners, uint8_t color,
                                             const neutrino::canvas_lock<neutrino::image_kind::indexed>& px) {
    if (pts.size() < 3) return;

    // The facet, a fan of triangles from its first corner at the projected positions, which keep the
    // facet convex; its colour is added to what is under it
    const neutrino::rect clip{0, 0, px.width(), px.height()};
    const size_t n = corners.size();
    for (size_t i = 1; i + 1 < n; ++i) {
        for_each_triangle_span(corners[0], corners[i], corners[i + 1], clip, [&](int y, int x_begin, int x_end) {
            const auto row = px.row(y);
            for (int x = x_begin; x < x_end; ++x) {
                row[static_cast<size_t>(x)] = saturating_add(row[static_cast<size_t>(x)], color);
            }
        });
    }

    // Draw bright Glenz wireframe facet borders
    auto draw_line = [&px](int x0, int y0, int x1, int y1, uint8_t border_col) {
        for (const auto p : zingl_line_pixels({x0, y0}, {x1, y1})) {
            if (p.x() >= 0 && p.x() < px.width() && p.y() >= 0 && p.y() < px.height()) {
                uint8_t& pixel = px.row(p.y())[static_cast<size_t>(p.x())];
                pixel = saturating_add(pixel, border_col);
            }
        }
    };

    for (size_t i = 0; i < n; ++i) {
        const auto& p1 = pts[i];
        const auto& p2 = pts[(i + 1) % n];
        draw_line(p1.first, p1.second, p2.first, p2.second, 70);
    }
}

void glenz_vector_effect::draw() {
    canvas().clear(0);

    const auto& model = m_models[static_cast<size_t>(m_poly_type)];
    constexpr float camera_z = 220.0f;

    const auto mat = m_orientation.to_matrix3();
    const float r00 = mat(0, 0), r01 = mat(0, 1), r02 = mat(0, 2);
    const float r10 = mat(1, 0), r11 = mat(1, 1), r12 = mat(1, 2);
    const float r20 = mat(2, 0), r21 = mat(2, 1), r22 = mat(2, 2);

    // Transform and project all vertices
    std::vector<std::pair<int, int>> screen_pts(model.vertices.size());
    std::vector<neutrino::render_pos> screen_pos(model.vertices.size());
    std::vector<float> vertex_z(model.vertices.size());

    for (size_t i = 0; i < model.vertices.size(); ++i) {
        const auto& pt = model.vertices[i];
        const float x = pt.x();
        const float y = pt.y();
        const float z = pt.z();

        const float pz = r20 * x + r21 * y + r22 * z + camera_z;
        vertex_z[i] = pz;

        const float inv_z = (pz > 10.0f) ? (m_zoom / pz) : 1.0f;
        const float sx = (r00 * x + r01 * y + r02 * z) * inv_z;
        const float sy = (r10 * x + r11 * y + r12 * z) * inv_z;
        screen_pos[i] = {160.0f + sx, 100.0f + sy};
        // The edge lines run through the pixels the facets' corners fall in
        screen_pts[i].first = static_cast<int>(euler::floor(screen_pos[i].x));
        screen_pts[i].second = static_cast<int>(euler::floor(screen_pos[i].y));
    }

    // Sort all faces by average Z (Painter's algorithm back-to-front so back-faces blend through)
    struct FaceZ {
        size_t face_index;
        float avg_z;
    };
    std::vector<FaceZ> sorted_faces(model.faces.size());

    for (size_t fi = 0; fi < model.faces.size(); ++fi) {
        const auto& face = model.faces[fi];
        float sum_z = 0.0f;
        for (int vi : face.vertex_indices) {
            sum_z += vertex_z[static_cast<size_t>(vi)];
        }
        sorted_faces[fi] = {fi, sum_z / static_cast<float>(face.vertex_indices.size())};
    }

    std::sort(sorted_faces.begin(), sorted_faces.end(), [](const FaceZ& a, const FaceZ& b) {
        return a.avg_z > b.avg_z; // Back faces first
    });

    // Render each translucent face with additive blending!
    WITH_PIXELS(canvas(), px) {
        std::vector<std::pair<int, int>> poly_pts;
        std::vector<neutrino::render_pos> poly_corners;
        for (const auto& fz : sorted_faces) {
            const auto& face = model.faces[fz.face_index];
            poly_pts.clear();
            poly_corners.clear();
            for (int vi : face.vertex_indices) {
                poly_pts.push_back(screen_pts[static_cast<size_t>(vi)]);
                poly_corners.push_back(screen_pos[static_cast<size_t>(vi)]);
            }
            draw_glenz_polygon(poly_pts, poly_corners, face.base_color, px);
        }
    }
}

std::unique_ptr <effect_base> make_glenz_vector() {
    return std::make_unique <glenz_vector_effect>();
}

} // namespace demoscene
