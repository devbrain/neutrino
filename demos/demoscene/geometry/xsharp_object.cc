#include "xsharp_object.hh"
#include "../runtime/x86_conversion.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace demoscene {

namespace {

constexpr int right_angle = 900;            // tenths of a degree
constexpr int turn = 3600;

// COSTABLE: 16.16 cosines of 0 to 90 degrees in tenths
const std::array <std::int32_t, right_angle + 1>& cosines() {
    static const std::array <std::int32_t, right_angle + 1> table = [] {
        // GENCOS's PI, from Borland C++ 3.0's math.h
        constexpr double pi = 3.14159265358979323846;
        const double step = pi / (180 * 10);
        std::array <std::int32_t, right_angle + 1> t{};
        double angle = 0.0;
        for (std::int32_t& c : t) {
            c = xsharp_fixed(std::cos(angle));
            angle = angle + step;
        }
        return t;
    }();
    return table;
}

[[nodiscard]] std::int32_t cosine(int tenths) {
    return cosines()[static_cast <std::size_t>(tenths)];
}

[[nodiscard]] std::int32_t sum3(std::int32_t a, std::int32_t b, std::int32_t c) noexcept {
    return x86_sum(x86_sum(a, b), c);
}

// The new value of an entry a rotation works out: c · first + s · second
[[nodiscard]] std::int32_t turned(std::int32_t c, std::int32_t first, std::int32_t s, std::int32_t second) noexcept {
    return x86_sum(fixed_multiply_rounded(c, first), fixed_multiply_rounded(s, second));
}

// Rows p and q of @p m turned: p = c·p + s'·q and q = s''·p + c·q, as AppendRotationX to Z work
// them out
void rotate_rows(xsharp_transform& m, std::size_t p, std::size_t q, std::int32_t p_sine, std::int32_t q_sine,
                 std::int32_t c) noexcept {
    std::array <std::int32_t, 3> new_p{};
    std::array <std::int32_t, 3> new_q{};
    for (std::size_t k = 0; k < 3; ++k) {
        new_p[k] = turned(c, m[p][k], p_sine, m[q][k]);
        new_q[k] = turned(q_sine, m[p][k], c, m[q][k]);
    }
    for (std::size_t k = 0; k < 3; ++k) {
        m[p][k] = new_p[k];
        m[q][k] = new_q[k];
    }
}

// GENBALL's points: x, y, z in doubles (its w is 1 and its matrices' last row and column those
// of the identity, so they take no part)
struct real_point {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

using real_matrix = std::array <std::array <double, 3>, 3>;

constexpr real_matrix real_identity{{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}}};

// GENBALL's AppendRotationY and AppendRotationZ, on its identity
real_matrix real_rotation_y(double angle) {
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    real_matrix m = real_identity;
    m[0][0] = c * 1.0 + s * 0.0;
    m[0][2] = c * 0.0 + s * 1.0;
    m[2][0] = -s * 1.0 + c * 0.0;
    m[2][2] = -s * 0.0 + c * 1.0;
    return m;
}

real_matrix real_rotation_z(double angle) {
    const double c = std::cos(angle);
    const double s = std::sin(angle);
    real_matrix m = real_identity;
    m[0][0] = c * 1.0 + -s * 0.0;
    m[0][1] = c * 0.0 + -s * 1.0;
    m[1][0] = s * 1.0 + c * 0.0;
    m[1][1] = s * 0.0 + c * 1.0;
    return m;
}

real_point transformed(const real_matrix& m, const real_point& p) {
    return {m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z, m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z,
            m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z};
}

// GENBALL's UnitNormal: the end of the face's unit normal from @p base, its edges to @p first and
// @p last
real_point unit_normal_end(const real_point& base, const real_point& first, const real_point& last) {
    const double v1 = first.x - base.x;
    const double v2 = first.y - base.y;
    const double v3 = first.z - base.z;
    const double w1 = last.x - base.x;
    const double w2 = last.y - base.y;
    const double w3 = last.z - base.z;
    const real_point cross{v2 * w3 - v3 * w2, v3 * w1 - v1 * w3, v1 * w2 - v2 * w1};
    const double x_length = -(cross.x - base.x);
    const double y_length = -(cross.y - base.y);
    const double z_length = -(cross.z - base.z);
    const double length = std::sqrt(x_length * x_length + y_length * y_length + z_length * z_length);
    return {base.x + x_length / length, base.y + y_length / length, base.z + z_length / length};
}

[[nodiscard]] fixed_vector fixed_of(const real_point& p) noexcept {
    return {xsharp_fixed(p.x), xsharp_fixed(p.y), xsharp_fixed(p.z)};
}

} // namespace

fixed_angle xsharp_cos_sin(int tenths) {
    // CosSin takes the angle in 16 bits, into 0 to 3600 by whole turns
    int a = static_cast <std::int16_t>(tenths);
    while (a < 0) {
        a += turn;
    }
    while (a > turn) {
        a -= turn;
    }
    if (a <= turn / 2) {
        if (a <= right_angle) {
            return {cosine(right_angle - a), cosine(a)};
        }
        const int b = turn / 2 - a;
        return {cosine(right_angle - b), -cosine(b)};
    }
    const int b = turn - a;
    if (b <= right_angle) {
        return {-cosine(right_angle - b), cosine(b)};
    }
    const int c = turn / 2 - b;
    return {-cosine(right_angle - c), -cosine(c)};
}

fixed_vector xsharp_transform_point(const xsharp_transform& m, const fixed_vector& v) noexcept {
    const auto row = [&v](const std::array <std::int32_t, 4>& r) {
        return x86_sum(sum3(fixed_multiply_rounded(r[0], v.x), fixed_multiply_rounded(r[1], v.y),
                            fixed_multiply_rounded(r[2], v.z)),
                       r[3]);
    };
    return {row(m[0]), row(m[1]), row(m[2])};
}

xsharp_transform xsharp_concat(const xsharp_transform& first, const xsharp_transform& second) noexcept {
    xsharp_transform out{};
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 4; ++c) {
            out[r][c] = sum3(fixed_multiply_rounded(first[r][0], second[0][c]),
                             fixed_multiply_rounded(first[r][1], second[1][c]),
                             fixed_multiply_rounded(first[r][2], second[2][c]));
        }
        out[r][3] = x86_sum(out[r][3], first[r][3]);
    }
    return out;
}

fixed_vector xsharp_spot_direction(const fixed_vector& rays, const xsharp_transform& world_to_view) {
    const double x = rays.x / 65536.0;
    const double y = rays.y / 65536.0;
    const double z = rays.z / 65536.0;
    const double length = std::sqrt(x * x + y * y + z * z);
    if (length == 0.0) {
        throw std::invalid_argument("xsharp_spot_direction: rays of no length");
    }
    const fixed_vector world{xsharp_fixed(x / length), xsharp_fixed(y / length), xsharp_fixed(z / length)};
    const fixed_vector view = xsharp_transform_point(world_to_view, world);
    return {x86_difference(0, view.x), x86_difference(0, view.y), x86_difference(0, view.z)};
}

void xsharp_rotate_x(xsharp_transform& m, int tenths) {
    const fixed_angle a = xsharp_cos_sin(tenths);
    rotate_rows(m, 1, 2, x86_difference(0, a.sin), a.sin, a.cos);
}

void xsharp_rotate_y(xsharp_transform& m, int tenths) {
    const fixed_angle a = xsharp_cos_sin(tenths);
    rotate_rows(m, 0, 2, a.sin, x86_difference(0, a.sin), a.cos);
}

void xsharp_rotate_z(xsharp_transform& m, int tenths) {
    const fixed_angle a = xsharp_cos_sin(tenths);
    rotate_rows(m, 0, 1, x86_difference(0, a.sin), a.sin, a.cos);
}

xsharp_mesh xsharp_ball(int radius, int bands) {
    if (radius == 0) {
        throw std::invalid_argument("xsharp_ball: a radius of 0");
    }
    if (bands < 2) {
        throw std::invalid_argument("xsharp_ball: " + std::to_string(bands) + " bands, under 2");
    }
    // GENBALL's PI
    constexpr double pi = 3.14159265358979323846;
    const int around = 2 * bands;
    const real_matrix about_y = real_rotation_y(pi / bands);
    const real_matrix about_z = real_rotation_z(pi / bands);
    std::vector <real_point> points;
    points.push_back({0.0, static_cast <double>(radius), 0.0});
    real_point band = points.front();
    for (int i = 1; i < bands; ++i) {
        band = transformed(about_z, band);
        real_point p = band;
        for (int j = 0; j < around; ++j) {
            points.push_back(p);
            p = transformed(about_y, p);
        }
    }
    points.push_back({0.0, static_cast <double>(-radius), 0.0});

    xsharp_mesh mesh;
    // GENBALL's NUM_REAL_VERTS counts 2 + 1 + the bands' + 1
    mesh.real_vertices = static_cast <std::size_t>(2 + 1 + around * (bands - 1) + 1);
    const auto add_face = [&](std::initializer_list <int> corners) {
        xsharp_face f;
        f.normal_end = static_cast <int>(points.size());
        f.corners = static_cast <int>(corners.size());
        std::size_t k = 0;
        for (const int c : corners) {
            f.corner[k++] = c;
        }
        const auto at = [&points](int n) { return points[static_cast <std::size_t>(n)]; };
        points.push_back(unit_normal_end(at(f.corner[0]), at(f.corner[1]), at(f.corner[k - 1])));
        mesh.faces.push_back(f);
    };
    for (int i = 0; i < around; ++i) {
        add_face({0, (i + 1) % around + 1, i + 1});
    }
    for (int j = 0; j < bands - 2; ++j) {
        const int top = j * around + 1;
        const int bottom = (j + 1) * around + 1;
        for (int i = 0; i < around; ++i) {
            add_face({i + top, (i + 1) % around + top, (i + 1) % around + bottom, i + bottom});
        }
    }
    const int last = around * (bands - 1) + 1;
    const int last_band = around * (bands - 2) + 1;
    for (int i = 0; i < around; ++i) {
        add_face({last_band + i, last_band + (i + 1) % around, last});
    }
    for (const real_point& p : points) {
        mesh.vertices.push_back(fixed_of(p));
    }
    return mesh;
}

void transform_and_project_xsharp_object(xsharp_object& object, const xsharp_transform& world_to_view) {
    constexpr std::int32_t projection = xsharp_fixed(-2.0 * 160);    // PROJECTION_RATIO · half the width
    constexpr std::int32_t half = xsharp_fixed(0.5);
    object.to_view = xsharp_concat(world_to_view, object.to_world);
    const std::vector <fixed_vector>& vertices = object.mesh.vertices;
    if (object.mesh.real_vertices > vertices.size()) {
        throw std::invalid_argument("transform_and_project_xsharp_object: " +
                                    std::to_string(object.mesh.real_vertices) + " vertices projected of " +
                                    std::to_string(vertices.size()));
    }
    object.in_view.resize(vertices.size());
    object.on_screen.resize(object.mesh.real_vertices);
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        object.in_view[i] = xsharp_transform_point(object.to_view, vertices[i]);
    }
    for (std::size_t i = 0; i < object.mesh.real_vertices; ++i) {
        const fixed_vector& v = object.in_view[i];
        const std::int32_t x = fixed_multiply_rounded(fixed_divide(v.x, v.z), projection);
        const std::int32_t y = fixed_multiply_rounded(fixed_divide(v.y, v.z), projection);
        const auto shown_x = static_cast <std::int16_t>(x86_sum(x, half) >> 16);
        const auto shown_y = static_cast <std::int16_t>(x86_sum(y, half) >> 16);
        object.on_screen[i] = {static_cast <std::int16_t>(shown_x + 160),
                               static_cast <std::int16_t>(-shown_y + 120)};
    }
}

} // namespace demoscene
