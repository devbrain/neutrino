#include "fixed_point_object.hh"
#include "../runtime/turbo_pascal_real.hh"
#include "../runtime/x86_conversion.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <stdexcept>

namespace demoscene {

namespace {

constexpr std::size_t header_bytes = 6;
constexpr std::size_t point_bytes = 12;
constexpr std::size_t face_bytes = 9;
constexpr std::size_t most_faces_a_point = 15;     // PointInFace's row: HowMuch less the count
constexpr int last_angle = 511;                    // the sine tables run from -511 to 511

[[nodiscard]] std::uint16_t word_at(std::span <const std::uint8_t> bytes, std::size_t at) {
    return static_cast <std::uint16_t>(bytes[at] | (bytes[at + 1] << 8));
}

[[nodiscard]] std::int32_t long_at(std::span <const std::uint8_t> bytes, std::size_t at) {
    return static_cast <std::int32_t>(static_cast <std::uint32_t>(word_at(bytes, at)) |
                                      (static_cast <std::uint32_t>(word_at(bytes, at + 2)) << 16));
}

/// InitArrays: each face's normal, the cross product of its first three corners' differences
/// made length 1, then each point's, the mean of the normals of the faces it is a corner of, a
/// face counted once for each time it names the point, made length 1. A vector is made length 1
/// over the fixed_sqrt() of its squares' sum: its 8 steps stop short of the root for a vector over
/// about 50 long, which so comes out shorter (100 long, about 0.99), and the sum wraps in 32 bits
/// for one 256 or more long, as the cube's faces' cross products are, which come out about 9.
void work_out_normals(fixed_point_object& object) {
    const auto unit = [](const fixed_vector& v) {
        const std::int32_t length = fixed_sqrt(
            x86_sum(x86_sum(fixed_square(v.x), fixed_square(v.y)), fixed_square(v.z)));
        return length == 0 ? fixed_vector{}
                           : fixed_vector{fixed_divide(v.x, length), fixed_divide(v.y, length),
                                          fixed_divide(v.z, length)};
    };
    for (fixed_point_face& f : object.faces) {
        const fixed_vector& a = object.points[f.corner[0]].position;
        const fixed_vector& b = object.points[f.corner[1]].position;
        const fixed_vector& c = object.points[f.corner[2]].position;
        const auto cross = [](std::int32_t u1, std::int32_t v1, std::int32_t u2, std::int32_t v2) {
            return x86_difference(fixed_multiply(u1, v1), fixed_multiply(u2, v2));
        };
        const fixed_vector n{
            cross(x86_difference(a.y, b.y), x86_difference(a.z, c.z), x86_difference(a.z, b.z),
                  x86_difference(a.y, c.y)),
            cross(x86_difference(a.z, b.z), x86_difference(a.x, c.x), x86_difference(a.x, b.x),
                  x86_difference(a.z, c.z)),
            cross(x86_difference(a.x, b.x), x86_difference(a.y, c.y), x86_difference(a.y, b.y),
                  x86_difference(a.x, c.x))};
        f.normal = unit(n);
    }
    std::vector <std::size_t> faces;
    for (std::size_t p = 0; p < object.points.size(); ++p) {
        faces.clear();
        for (std::size_t f = 0; f < object.faces.size(); ++f) {
            const fixed_point_face& face = object.faces[f];
            for (int k = 0; k < face.corners; ++k) {
                if (face.corner[static_cast <std::size_t>(k)] == p) {
                    faces.push_back(f);
                }
            }
        }
        if (faces.empty() || faces.size() > most_faces_a_point) {
            throw std::invalid_argument("fixed_point_object: a point in no face, or in more than 15");
        }
        fixed_vector sum = object.faces[faces[0]].normal;
        for (std::size_t k = 1; k < faces.size(); ++k) {
            const fixed_vector& n = object.faces[faces[k]].normal;
            sum = {x86_sum(sum.x, n.x), x86_sum(sum.y, n.y), x86_sum(sum.z, n.z)};
        }
        const auto count = static_cast <std::int32_t>(faces.size()) * 65535;
        object.points[p].normal = unit({fixed_divide(sum.x, count), fixed_divide(sum.y, count),
                                        fixed_divide(sum.z, count)});
    }
}

} // namespace

fixed_point_object read_666_object(std::span <const std::uint8_t> file) {
    if (file.size() < header_bytes) {
        throw std::invalid_argument("fixed_point_object: a file too short");
    }
    const std::uint16_t points = word_at(file, 0);
    const std::uint16_t faces = word_at(file, 2);
    const auto mixed = static_cast <std::uint16_t>(points ^ faces);
    if (word_at(file, 4) != static_cast <std::uint16_t>((mixed >> 8) | (mixed << 8))) {
        throw std::invalid_argument("fixed_point_object: the check word does not match");
    }
    if (file.size() < header_bytes + points * point_bytes + faces * face_bytes) {
        throw std::invalid_argument("fixed_point_object: a file too short");
    }
    fixed_point_object object;
    object.points.resize(points);
    std::size_t at = header_bytes;
    for (fixed_point_corner& p : object.points) {
        p.position = {long_at(file, at), long_at(file, at + 4), long_at(file, at + 8)};
        at += point_bytes;
    }
    object.faces.resize(faces);
    for (fixed_point_face& f : object.faces) {
        f.corners = file[at];
        if (f.corners != 3 && f.corners != 4) {
            throw std::invalid_argument("fixed_point_object: a face of other than 3 or 4 corners");
        }
        for (std::size_t k = 0; k < f.corner.size(); ++k) {
            const std::uint16_t number = word_at(file, at + 1 + 2 * k);
            if (k < static_cast <std::size_t>(f.corners) && (number == 0 || number > points)) {
                throw std::invalid_argument("fixed_point_object: a face with a point the file does not have");
            }
            f.corner[k] = static_cast <std::uint16_t>(number == 0 ? 0 : number - 1);
        }
        at += face_bytes;
    }
    work_out_normals(object);
    return object;
}

fixed_point_object fixed_point_cube() {
    constexpr std::int32_t side = 12 * 65535;
    fixed_point_object cube;
    cube.points.resize(8);
    constexpr std::array <std::array <int, 3>, 8> corners{{
        {-1, 1, 1}, {1, 1, 1}, {-1, -1, 1}, {1, -1, 1}, {-1, 1, -1}, {1, 1, -1}, {-1, -1, -1}, {1, -1, -1}}};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        cube.points[i].position = {corners[i][0] * side, corners[i][1] * side, corners[i][2] * side};
    }
    constexpr std::array <std::array <std::uint16_t, 4>, 6> faces{{
        {0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}}};
    cube.faces.resize(faces.size());
    for (std::size_t i = 0; i < faces.size(); ++i) {
        cube.faces[i].corners = 4;
        cube.faces[i].corner = faces[i];
    }
    work_out_normals(cube);
    return cube;
}

fixed_angle sine_cosine_512ths(int a) {
    static const std::array <fixed_angle, 2 * last_angle + 1> table = [] {
        namespace tp = turbo_pascal;
        std::array <fixed_angle, 2 * last_angle + 1> angles{};
        const double pi = tp::software_real(std::numbers::pi);
        for (int k = -last_angle; k <= last_angle; ++k) {
            const double x = tp::software_ratio(tp::software_product(k, pi), 256);
            angles[static_cast <std::size_t>(k + last_angle)] = {
                static_cast <std::int32_t>(std::lround(tp::software_product(65535, tp::software_sin(x)))),
                static_cast <std::int32_t>(std::lround(tp::software_product(65535, tp::software_cos(x))))};
        }
        return angles;
    }();
    if (a < -last_angle || a > last_angle) {
        throw std::out_of_range("fixed_point_object: an angle past 511 512ths of a turn");
    }
    return table[static_cast <std::size_t>(a + last_angle)];
}

fixed_matrix turn_by_512ths(int a, int b, int c) {
    return fixed_turn(sine_cosine_512ths(a), sine_cosine_512ths(b), sine_cosine_512ths(c));
}

void rotate_fixed_point_object(fixed_point_object& object, const fixed_matrix& by) {
    for (fixed_point_corner& p : object.points) {
        p.turned = fixed_rotate(by, p.position);
        p.turned_normal = fixed_rotate(by, p.normal);
    }
    for (fixed_point_face& f : object.faces) {
        f.turned_normal = fixed_rotate(by, f.normal);
    }
}

void wobble_fixed_point_object(fixed_point_object& object, std::uint32_t pass) {
    const auto turn = [](std::uint32_t a) { return static_cast <int>(a % (last_angle + 1)); };
    const auto held = [](std::int32_t v) { return std::clamp(v, -65535, 65535); };
    for (std::size_t n = 0; n < object.points.size(); ++n) {
        fixed_point_corner& p = object.points[n];
        const auto c = static_cast <std::uint32_t>(n + 1);
        const std::int32_t t = sine_cosine_512ths(turn(64 * pass + 128 * c)).sin;
        p.turned.x = x86_sum(p.turned.x, t);
        p.turned.y = x86_sum(p.turned.y, sine_cosine_512ths(turn(32 * pass + 64 * c)).cos);
        p.turned.z = x86_sum(p.turned.z, 2 * t);
        const std::int32_t u = sine_cosine_512ths(turn(8 * pass + 128 * c)).sin / 4;
        p.turned_normal.x = held(x86_sum(p.turned_normal.x, u));
        p.turned_normal.y = held(x86_difference(p.turned_normal.y, u));
    }
}

void project_fixed_point_object(fixed_point_object& object, const fixed_point_view& view) {
    // cdq, then imul eax, dist: the product's low 32 bits over the sum's sign
    const auto shown = [&view](std::int32_t v, std::int32_t depth, std::int16_t centre) {
        const std::uint32_t low = static_cast <std::uint32_t>(v) * static_cast <std::uint32_t>(view.distance);
        const std::int64_t dividend = static_cast <std::int64_t>(low) - (v < 0 ? (std::int64_t{1} << 32) : 0);
        const auto q = static_cast <std::uint16_t>(fixed_quotient(dividend, depth));
        return static_cast <std::int16_t>(static_cast <std::uint16_t>(q + static_cast <std::uint16_t>(centre)));
    };
    const auto environment = [](std::int32_t n) {
        return static_cast <std::uint16_t>(static_cast <std::uint32_t>(x86_sum(n, 65535)) >> 2);
    };
    for (fixed_point_corner& p : object.points) {
        const std::int32_t depth = x86_sum(p.turned.z, view.z_3d);
        p.x = shown(x86_sum(p.turned.x, view.x_3d), depth, view.x);
        p.y = shown(x86_sum(p.turned.y, view.y_3d), depth, view.y);
        p.z = static_cast <std::int16_t>(static_cast <std::uint16_t>(static_cast <std::uint32_t>(p.turned.z) >> 6));
        p.environment_x = environment(p.turned_normal.x);
        p.environment_y = environment(p.turned_normal.y);
    }
}

} // namespace demoscene
