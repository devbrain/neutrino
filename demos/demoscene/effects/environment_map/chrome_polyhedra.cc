#include "environment_maps.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/spin.hh"
#include "../../gallery/surfaces.hh"
#include "../../gallery/themes.hh"
#include "../../gallery/view3d.hh"
#include "../../screen/display.hh"

#include <neutrino/coordinates.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Sphere mapping: each corner's normal reflects the ray from the viewer into the picture
 *        of a lit sphere, and each face is filled with that picture between its corners.
 *
 * The environment is a 256 by 256 picture of a sphere seen from the front, each pixel shaded from
 * the sphere's normal there: two lights, a horizon and a sun, or a grid. Each frame the
 * shape is turned by a steady spin and its vertices projected from a camera 220 away. A vertex's
 * normal, the mean of its faces' normals, turned the same way, reflects the view ray:
 * R = 2(N·V)N - V, V = (0, 0, -1), and the corner reads the map at 128 + 115·(R_x, R_y). The
 * faces are drawn farthest first by their corners' mean depth, those turned away left out, each
 * triangle filled with the map's coordinates interpolated from its corners. The map being a
 * sphere's picture, the faces mirror it like polished metal, and the averaged normals let the
 * reflection run on over the edges.
 *
 * After: the gallery's own, after the idea of environcube.cpp (Johan Gardhage,
 * retro-demoeffects); not a translation. M changes the shape, C the environment and its colours,
 * the arrows steer the spin, W and S zoom, R starts again.
 */
class chrome_polyhedra final : public canvas_effect {
public:
    chrome_polyhedra();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "R = 2(N·V)N - V; (u, v) = 128 + 115·(R_x, R_y) on a 256x256 sphere map";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own chrome polyhedra: a cube, an octahedron and a hexagonal prism, each corner's "
               "reflected view ray picking its spot of a lit sphere's picture.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();

    struct tri_face {
        std::size_t v0, v1, v2;
    };

    /// A triangle's corner: its pixel and its environment-map coordinates there.
    struct env_corner {
        euler::point2 <int> pixel;
        euler::vec2 <float> uv;
    };

    void init_palette();
    void generate_envmap(int theme_idx);
    void build_shape(int shape_idx);
    void rasterize_env_triangle(const env_corner& c0, const env_corner& c1, const env_corner& c2);

    // Convex about the origin, each face wound so that its normal points out
    std::vector <euler::vec3 <float>> m_vertices;
    std::vector <tri_face> m_faces;
    std::vector <euler::vec3 <float>> m_normals;  // each vertex's: the mean of its faces' unit normals
    std::vector <std::uint8_t> m_environment_map;

    spin m_spin{euler::vec3 <float>{0.5f, 0.8f, 0.3f}};
    float m_zoom = 240.0f;

    int m_shape_idx = 0;   // 0 cube, 1 octahedron, 2 hexagonal prism
    int m_theme_idx = 0;   // 0 two lights, 1 horizon and sun, 2 grid
};

// The three themes, each a gradient from entry 0, which then becomes the background.
// Steel blue through silver to white
constexpr neutrino::palette_stop pale_blue[] = {{0, {30, 40, 60}}, {153, {180, 205, 255}}, {255, {255, 255, 255}}};
// Violet through orange to pale yellow; the knee halfway, between entries 127 and 128
constexpr neutrino::palette_stop violet_orange[] = {
    {0, {60, 10, 80}}, {127, {239, 70, 20}}, {128, {240, 71, 21}}, {255, {240, 250, 200}}};
// Dark green through green to pale cyan
constexpr neutrino::palette_stop green[] = {{0, {0, 30, 20}}, {153, {30, 230, 60}}, {255, {210, 255, 255}}};

constexpr std::array <palette_theme, 3> themes{pale_blue, violet_orange, green};

} // namespace

chrome_polyhedra::chrome_polyhedra()
    : m_environment_map(256 * 256, 0)
{
    build_shape(0);
    generate_envmap(0);
    reset();
}

void chrome_polyhedra::build_shape(int shape_idx) {
    m_vertices.clear();
    m_faces.clear();

    switch (shape_idx) {
    case 0: { // A cube
        constexpr float s = 45.0f;
        m_vertices = {
            {-s, -s, -s}, { s, -s, -s}, { s,  s, -s}, {-s,  s, -s},
            {-s, -s,  s}, { s, -s,  s}, { s,  s,  s}, {-s,  s,  s}
        };

        const std::array <std::array <std::size_t, 3>, 12> tris = {{
            {0, 2, 1}, {0, 3, 2}, // Back
            {4, 5, 6}, {4, 6, 7}, // Front
            {0, 4, 7}, {0, 7, 3}, // Left
            {1, 2, 6}, {1, 6, 5}, // Right
            {3, 7, 6}, {3, 6, 2}, // Top
            {0, 1, 5}, {0, 5, 4}  // Bottom
        }};
        for (const auto& t : tris) {
            m_faces.push_back({t[0], t[1], t[2]});
        }
        break;
    }
    case 1: { // An octahedron
        constexpr float s = 65.0f;
        m_vertices = {
            { 0, -s,  0}, { s,  0,  0}, { 0,  0,  s},
            {-s,  0,  0}, { 0,  0, -s}, { 0,  s,  0}
        };

        const std::array <std::array <std::size_t, 3>, 8> tris = {{
            {0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 1},
            {5, 2, 1}, {5, 3, 2}, {5, 4, 3}, {5, 1, 4}
        }};
        for (const auto& t : tris) {
            m_faces.push_back({t[0], t[1], t[2]});
        }
        break;
    }
    case 2: { // Hexagonal prism, its caps bent along the diagonals 2-5 and 8-11
        m_vertices = {
            {-25, -25,  35}, { 25, -25,  35}, { 50, -50,   0}, { 25, -25, -35},
            {-25, -25, -35}, {-50, -50,   0}, {-25,  25,  35}, { 25,  25,  35},
            { 50,  50,   0}, { 25,  25, -35}, {-25,  25, -35}, {-50,  50,   0}
        };

        const std::array <std::array <std::size_t, 3>, 20> tris = {{
            {0, 1, 7}, {0, 7, 6}, {1, 2, 8}, {1, 8, 7},
            {2, 3, 9}, {2, 9, 8}, {3, 4, 10}, {3, 10, 9},
            {4, 5, 11}, {4, 11, 10}, {5, 0, 6}, {5, 6, 11},
            {0, 2, 1}, {2, 4, 3}, {0, 5, 2}, {2, 5, 4},     // the bottom cap
            {6, 7, 8}, {8, 9, 10}, {6, 8, 11}, {8, 10, 11}  // the top cap
        }};
        for (const auto& t : tris) {
            m_faces.push_back({t[0], t[1], t[2]});
        }
        break;
    }
    default:
        break;
    }

    m_normals.assign(m_vertices.size(), euler::vec3 <float>{0.0f, 0.0f, 0.0f});
    for (const auto& f : m_faces) {
        const euler::vec3 <float> n = face_normal(m_vertices[f.v0], m_vertices[f.v1], m_vertices[f.v2]);
        m_normals[f.v0] += n;
        m_normals[f.v1] += n;
        m_normals[f.v2] += n;
    }
    for (auto& n : m_normals) {
        n = n.normalized();
    }
}

void chrome_polyhedra::generate_envmap(int theme_idx) {
    constexpr int size = 256;

    // The sphere seen from the front fills the map's disc, and the corners outside it are 0
    std::fill(m_environment_map.begin(), m_environment_map.end(), std::uint8_t{0});
    const pixel_rows rows(m_environment_map, size);
    shade_sphere(rows, neutrino::rect{0, 0, size, size}, {128.0f, 128.0f}, {128.0f, 128.0f},
                 [theme_idx](const euler::vec3 <float>& n) {
        std::uint8_t col = 0;
        switch (theme_idx) {
        case 0: { // Two lights over a base lit from the front
            const float s1 = euler::pow(euler::max(0.0f, euler::dot(n, euler::vec3 <float>{0.5f, 0.7f, 0.5f})), 12.0f);
            const float s2 = euler::pow(euler::max(0.0f, euler::dot(n, euler::vec3 <float>{-0.6f, -0.4f, 0.7f})), 8.0f);
            const float base = n.z() * 0.45f + 0.10f;
            col = static_cast <std::uint8_t>(
                euler::clamp((base + s1 * 0.65f + s2 * 0.35f) * 254.0f + 1.0f, 1.0f, 255.0f));
            break;
        }
        case 1: { // Light growing away from a dark horizon, and a sun
            const float horizon = euler::sin(n.y() * euler::constants <float>::half_pi);
            const float sun =
                euler::pow(euler::max(0.0f, euler::dot(n, euler::vec3 <float>{0.2f, 0.2f, 0.95f})), 16.0f);
            const float val = euler::abs(horizon) * 0.5f + sun * 0.5f;
            col = static_cast <std::uint8_t>(euler::clamp(val * 254.0f + 1.0f, 1.0f, 255.0f));
            break;
        }
        case 2: { // Dark squares in a grid of bright lines
            const int gx = static_cast <int>(euler::abs(n.x()) * 12.0f);
            const int gy = static_cast <int>(euler::abs(n.y()) * 12.0f);
            const bool grid = (gx % 2 == 0) || (gy % 2 == 0);
            const float val = grid ? (0.7f + 0.3f * n.z()) : (0.2f * n.z());
            col = static_cast <std::uint8_t>(euler::clamp(val * 254.0f + 1.0f, 1.0f, 255.0f));
            break;
        }
        default:
            break;
        }
        return col;
    });
}

void chrome_polyhedra::init_palette() {
    set_palette_gradient(canvas(), themes[m_theme_idx]);
    canvas().set_palette_color(0, neutrino::color(8, 10, 16));
}

void chrome_polyhedra::reset() {
    m_spin.reset();
    m_zoom = 240.0f;
    m_shape_idx = 0;
    m_theme_idx = 0;
    init_palette();
    canvas().clear(0);
    build_shape(0);
    generate_envmap(0);
}

void chrome_polyhedra::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::m)) {
        m_shape_idx = cycle(m_shape_idx, 3);
        build_shape(m_shape_idx);
    }

    if (in.pressed(neutrino::key::c)) {
        m_theme_idx = cycle(m_theme_idx, static_cast <int>(themes.size()));
        generate_envmap(m_theme_idx);
        init_palette();
    }

    m_zoom = euler::clamp(m_zoom + 100.0f * delta * held_axis(in, neutrino::key::s, neutrino::key::w), 120.0f, 450.0f);

    m_spin.steer(held_arrows(in), delta);

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    m_spin.advance(delta);
}

void chrome_polyhedra::rasterize_env_triangle(const env_corner& c0, const env_corner& c1, const env_corner& c2) {
    const auto position = [](const env_corner& c) {
        return neutrino::render_pos{static_cast <float>(c.pixel.x), static_cast <float>(c.pixel.y)};
    };
    const neutrino::render_pos a = position(c0);
    const neutrino::render_pos b = position(c1);
    const neutrino::render_pos c = position(c2);
    // The environment-map coordinates, affine across the triangle and read at each pixel's centre
    const triangle_plane u_plane(a, b, c, c0.uv.x(), c1.uv.x(), c2.uv.x());
    const triangle_plane v_plane(a, b, c, c0.uv.y(), c1.uv.y(), c2.uv.y());
    const std::uint8_t* env = m_environment_map.data();

    WITH_PIXELS(canvas(), px) {
        for_each_triangle_span(a, b, c, neutrino::rect{0, 0, px.width(), px.height()},
                               [&](int y, int x_begin, int x_end) {
            const auto row = px.row(y);
            const float yc = static_cast <float>(y) + 0.5f;
            for (int x = x_begin; x < x_end; ++x) {
                const float xc = static_cast <float>(x) + 0.5f;
                const int iu = euler::clamp(static_cast <int>(u_plane.at(xc, yc)), 0, 255);
                const int iv = euler::clamp(static_cast <int>(v_plane.at(xc, yc)), 0, 255);

                row[static_cast <std::size_t>(x)] = env[(iv << 8) | iu];
            }
        });
    }
}

void chrome_polyhedra::draw() {
    canvas().clear(0);

    // The camera 220 from the origin: the shapes, within 80 of it, stay in front
    const perspective_params view{.focal = m_zoom, .camera = 220.0f};
    const euler::vec3 <float> to_viewer{0.0f, 0.0f, -1.0f};

    // Each vertex turned and projected, and where its reflection reads the map
    std::vector <float> rotated_z(m_vertices.size());
    std::vector <std::optional <euler::point2 <float>>> screen_pos(m_vertices.size());
    std::vector <euler::vec2 <float>> env_uv(m_vertices.size());

    for (std::size_t i = 0; i < m_vertices.size(); ++i) {
        const euler::vec3 <float> rot = m_spin.orientation().rotate(m_vertices[i]);
        rotated_z[i] = rot.z();
        if (const std::optional <projected_point> p = perspective(rot, view)) {
            screen_pos[i] = p->position;
        }

        // Spherical reflection at the vertex: R = 2(N·V)N - V where V = (0, 0, -1)
        const euler::vec3 <float> r = -euler::reflect(to_viewer, m_spin.orientation().rotate(m_normals[i]));
        env_uv[i] = euler::vec2 <float>{r.x(), r.y()} * 115.0f + 128.0f;
    }

    // The faces drawn farthest first, by their corners' mean depth
    std::vector <float> face_depths(m_faces.size());
    for (std::size_t i = 0; i < m_faces.size(); ++i) {
        const tri_face& face = m_faces[i];
        face_depths[i] = (rotated_z[face.v0] + rotated_z[face.v1] + rotated_z[face.v2]) / 3.0f;
    }

    for (const std::size_t face_idx : back_to_front(face_depths)) {
        const auto& face = m_faces[face_idx];
        const std::optional <euler::point2 <float>>& p0 = screen_pos[face.v0];
        const std::optional <euler::point2 <float>>& p1 = screen_pos[face.v1];
        const std::optional <euler::point2 <float>>& p2 = screen_pos[face.v2];
        if (!p0 || !p1 || !p2) {
            continue;
        }

        // Backface culling on the projected corners: the faces are wound so that a face the
        // camera sees runs counterclockwise on the screen (y down), its corners reversed clockwise
        if (!faces_viewer(*p0, *p2, *p1)) {
            continue;
        }

        rasterize_env_triangle({euler::floor(*p0), env_uv[face.v0]}, {euler::floor(*p1), env_uv[face.v1]},
                               {euler::floor(*p2), env_uv[face.v2]});
    }
}

std::unique_ptr <effect_base> make_chrome_polyhedra() {
    return std::make_unique <chrome_polyhedra>();
}

} // namespace demoscene
