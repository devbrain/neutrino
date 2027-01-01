#include "obj_model.hh"
#include "depth_sort.hh"
#include "rotations.hh"
#include "../raster/fire_blur.hh"
#include "../raster/lines.hh"
#include "../raster/polygon_fills.hh"
#include "../runtime/x86_conversion.hh"

#include <euler/angles/radian.hh>
#include <euler/coordinates/coord_transform.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/matrix/matrix_ops.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace demoscene {

namespace {

/// The OBJ text read as the library reads its file, with fscanf and fgets.
class obj_text {
public:
    explicit obj_text(std::string_view text) : m_text(text) {}

    /// %s: the next word between white space; empty at the end of the text.
    [[nodiscard]] std::string_view word() {
        skip_space();
        const std::size_t from = m_at;
        while (m_at < m_text.size() && !is_space(m_text[m_at])) {
            ++m_at;
        }
        return m_text.substr(from, m_at - from);
    }

    /// "%f %f %f\n": a vertex's three numbers, each a finite float.
    [[nodiscard]] std::array <float, 3> coordinates() {
        std::array <float, 3> xyz{};
        for (float& value : xyz) {
            if (!number(value) || !std::isfinite(value)) {
                throw std::invalid_argument("obj_model: a vertex without three finite numbers, at " +
                                            std::to_string(m_at) + " in the OBJ text");
            }
        }
        skip_space();
        return xyz;
    }

    /// "%f %f\n" for a vt line: up to 2 numbers, as many as there are, each a finite float;
    /// those not there 0.
    [[nodiscard]] std::array <float, 2> uv() {
        std::array <float, 2> uv{};
        for (float& value : uv) {
            if (!number(value)) {
                return uv;
            }
            if (!std::isfinite(value)) {
                throw std::invalid_argument("obj_model: a texture coordinate not finite, at " +
                                            std::to_string(m_at) + " in the OBJ text");
            }
        }
        skip_space();
        return uv;
    }

    /// "%f %f %f\n" for a vn line: up to 3 numbers, as many as there are, each a finite float;
    /// those not there 0.
    [[nodiscard]] std::array <float, 3> normal() {
        std::array <float, 3> xyz{};
        for (float& value : xyz) {
            if (!number(value)) {
                return xyz;
            }
            if (!std::isfinite(value)) {
                throw std::invalid_argument("obj_model: a normal's number not finite, at " +
                                            std::to_string(m_at) + " in the OBJ text");
            }
        }
        skip_space();
        return xyz;
    }

    /// "%d/%d/%d %d/%d/%d %d/%d/%d %d/%d/%d\n": a face's corners, as many as were read whole, at
    /// most 4; the vertex, the texture coordinates and the normal of each, counted from 1, into
    /// @p vertex, @p uv and @p normal.
    [[nodiscard]] int corners(std::array <int, 4>& vertex, std::array <int, 4>& uv, std::array <int, 4>& normal) {
        for (int corner = 0; corner < 4; ++corner) {
            skip_space();
            for (int n = 0; n < 3; ++n) {
                if (n > 0) {
                    if (m_at == m_text.size() || m_text[m_at] != '/') {
                        return corner;
                    }
                    ++m_at;
                }
                skip_space();
                int value = 0;
                const char* const begin = number_start();
                const auto [next, error] = std::from_chars(begin, m_text.data() + m_text.size(), value);
                if (error == std::errc::result_out_of_range) {
                    throw std::invalid_argument("obj_model: a face's number out of range at " +
                                                std::to_string(m_at) + " in the OBJ text");
                }
                if (error != std::errc{}) {
                    take_sign();
                    return corner;
                }
                m_at = static_cast <std::size_t>(next - m_text.data());
                if (n == 0) {
                    vertex[static_cast <std::size_t>(corner)] = value;
                } else if (n == 1) {
                    uv[static_cast <std::size_t>(corner)] = value;
                } else if (n == 2) {
                    normal[static_cast <std::size_t>(corner)] = value;
                }
            }
        }
        skip_space();
        return 4;
    }

    /// fgets into the library's row of 128: the rest of the line, its end included, but no more
    /// than 127 characters of it; the rest of a longer line is read on as words.
    void skip_line() {
        for (int n = 0; n < 127 && m_at < m_text.size(); ++n) {
            if (m_text[m_at++] == '\n') {
                return;
            }
        }
    }

private:
    static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; }

    void skip_space() {
        while (m_at < m_text.size() && is_space(m_text[m_at])) {
            ++m_at;
        }
    }

    /// %f: white space, then a decimal float; false where there is none, as scanf fails. Throws
    /// where glibc's %f reads on past a decimal number -- a hexadecimal one, an exponent with no
    /// digits -- and where the number is out of a float's range.
    [[nodiscard]] bool number(float& value) {
        skip_space();
        const char* const begin = number_start();
        const char* const end = m_text.data() + m_text.size();
        const auto [next, error] = std::from_chars(begin, end, value);
        if (error == std::errc::invalid_argument) {
            take_sign();
            return false;
        }
        const char* const digits = begin != end && (*begin == '-' || *begin == '+') ? begin + 1 : begin;
        const bool hexadecimal = next - digits == 1 && *digits == '0' && next != end && (*next == 'x' || *next == 'X');
        const bool bare_exponent = next != end && (*next == 'e' || *next == 'E');
        if (error != std::errc{} || hexadecimal || bare_exponent) {
            throw std::invalid_argument("obj_model: a number this does not read as the library does, at " +
                                        std::to_string(m_at) + " in the OBJ text");
        }
        m_at = static_cast <std::size_t>(next - m_text.data());
        return true;
    }

    /// The sign glibc's scanf takes before it finds no number after it.
    void take_sign() {
        if (m_at < m_text.size() && (m_text[m_at] == '+' || m_text[m_at] == '-')) {
            ++m_at;
        }
    }

    /// Where a number begins, past a '+' that starts one, which from_chars does not read.
    [[nodiscard]] const char* number_start() const {
        const char* at = m_text.data() + m_at;
        if (m_at + 1 < m_text.size() && *at == '+' && at[1] != '-' && at[1] != '+') {
            ++at;
        }
        return at;
    }

    std::string_view m_text;
    std::size_t m_at = 0;
};

/// The normal in @p direction, with its length as the library works it out, in float.
[[nodiscard]] obj_model::normal_vector normal_to(const euler::vec3f& direction) {
    return {.direction = direction, .length = euler::length(direction)};
}

/// The library's points of face @p f: its corners on the screen, the rest of each point 0.
[[nodiscard]] std::array <polygon_fills::polygon_point, 5> screen_points(
    const std::vector <obj_model::vertex>& vertices, const obj_model::face& f) {
    std::array <polygon_fills::polygon_point, 5> points{};
    const std::size_t corners = f.corners();
    for (std::size_t j = 0; j < corners; ++j) {
        const obj_model::vertex& v = vertices[static_cast <std::size_t>(f.vertex[j])];
        points[j].screen = v.screen;
    }
    return points;
}

/// Face @p f's edges, each from a corner to the next and the last to the first, each end truncated
/// to its pixel as x86 truncates, to @p line.
template <typename Line>
void draw_edges(const std::vector <obj_model::vertex>& vertices, const obj_model::face& f, Line line) {
    const auto corners = f.corners();
    for (std::size_t j = 0; j < corners; ++j) {
        const obj_model::vertex& p1 = vertices[static_cast <std::size_t>(f.vertex[j])];
        const obj_model::vertex& p2 = vertices[static_cast <std::size_t>(f.vertex[(j + 1) % corners])];
        line(x86_int(p1.screen.x), x86_int(p1.screen.y), x86_int(p2.screen.x), x86_int(p2.screen.y));
    }
}

/// CLAMP: @p n held to @p l .. @p h - 1, the rest truncated; no number is the lowest int.
[[nodiscard]] int held(float n, int l, int h) noexcept {
    return x86_clamp(n, l, h - 1);
}

/// A map that @p render reads where it is not empty.
/// @throws std::invalid_argument for a map of other than 256x256 pixels.
void check_optional_map(std::span <const std::uint8_t> map, const char* render) {
    if (!map.empty()) {
        polygon_fills::check_map_256(map, std::string("obj_model::") + render);
    }
}

} // namespace

obj_model obj_model::load(std::span <const std::uint8_t> file, int scale) {
    return load(std::string_view(reinterpret_cast <const char*>(file.data()), file.size()), scale);
}

obj_model obj_model::load(std::string_view obj, int scale) {
    obj_model model;
    obj_text text(obj);
    for (std::string_view word = text.word(); !word.empty(); word = text.word()) {
        if (word == "v") {
            const auto [x, y, z] = text.coordinates();
            model.m_vertices.push_back(vertex{.position = {x, y, z}});
        } else if (word == "vt") {
            const auto [u, v] = text.uv();
            model.m_uvs.push_back(euler::point2f(u, v) * static_cast <float>(scale));
        } else if (word == "vn") {
            const auto [x, y, z] = text.normal();
            model.m_normals.push_back(normal_to({x, y, z}));
        } else if (word == "f") {
            std::array <int, 4> corners{};
            std::array <int, 4> uvs{};
            std::array <int, 4> normals{};
            face f;
            f.vertices = text.corners(corners, uvs, normals);
            const std::size_t read = f.corners();
            for (std::size_t i = 0; i < read; ++i) {
                if (corners[i] < 1) {
                    throw std::invalid_argument("obj_model: a face's corner names vertex " +
                                                std::to_string(corners[i]) + ", where they count from 1");
                }
                f.vertex[i] = corners[i] - 1;
                f.uv[i] = uvs[i] - 1;
                f.normal[i] = normals[i];       // counted from 1 until the model's normals are known
            }
            model.m_faces.push_back(f);
        } else {
            text.skip_line();
        }
    }
    // A face may name a vertex that comes after it
    const auto count = static_cast <int>(model.m_vertices.size());
    for (const face& f : model.m_faces) {
        const std::size_t corners = f.corners();
        for (std::size_t i = 0; i < corners; ++i) {
            if (f.vertex[i] >= count) {
                throw std::invalid_argument("obj_model: a face's corner names vertex " +
                                            std::to_string(f.vertex[i] + 1) + " of " + std::to_string(count));
            }
        }
    }
    // RETRO_InitializeVertexNormals, for a model with none: each vertex's own, from the origin to it,
    // whatever normals the corners name
    if (model.m_normals.empty()) {
        for (const vertex& v : model.m_vertices) {
            model.m_normals.push_back(normal_to(v.position.vec()));
        }
        for (face& f : model.m_faces) {
            f.normal = f.vertex;
        }
    } else {
        const auto normal_count = static_cast <int>(model.m_normals.size());
        for (face& f : model.m_faces) {
            const std::size_t corners = f.corners();
            for (std::size_t i = 0; i < corners; ++i) {
                if (f.normal[i] < 1) {
                    throw std::invalid_argument("obj_model: a face's corner names normal " +
                                                std::to_string(f.normal[i]) + ", where they count from 1");
                }
                if (f.normal[i] > normal_count) {
                    throw std::invalid_argument("obj_model: a face's corner names normal " +
                                                std::to_string(f.normal[i]) + " of " + std::to_string(normal_count));
                }
                f.normal[i] -= 1;
            }
        }
    }
    // RETRO_InitializeFaceNormals: the cross product of the edges from the first corner
    for (face& f : model.m_faces) {
        const euler::point3f& p0 = model.corner(f, 0).position;
        f.face_normal = normal_to(euler::cross(p0 - model.corner(f, 1).position, p0 - model.corner(f, 2).position));
    }
    return model;
}

void obj_model::rotate(const radian_angles& a) {
    // The library's matrix, Rz · Ry · Rx multiplied in that order, its entries the same products
    const euler::matrix <float, 4, 4> m = (euler::rotation_matrix3_z(euler::radianf(a.z)) *
                                           euler::rotation_matrix3_y(euler::radianf(a.y))) *
                                          euler::rotation_matrix3_x(euler::radianf(a.x));
    const euler::matrix <float, 3, 3> back = euler::transpose(without_translation(m));
    for (vertex& v : m_vertices) {
        v.turned = euler::point3f(back * v.position.vec());
    }
    for (normal_vector& n : m_normals) {
        n.turned = back * n.direction;
    }
    for (face& f : m_faces) {
        f.face_normal.turned = back * f.face_normal.direction;
    }
}

void obj_model::project(float scale, neutrino::point centre, int eye) {
    for (vertex& v : m_vertices) {
        project_vertex(v, scale, centre, eye);
    }
}

const obj_model::vertex& obj_model::corner(const face& f, std::size_t k) const noexcept {
    static constexpr vertex none{};
    const auto index = static_cast <std::size_t>(f.vertex[k]);
    return index < m_vertices.size() ? m_vertices[index] : none;
}

euler::point2f obj_model::corner_uv(const face& f, std::size_t k) const noexcept {
    const auto at = static_cast <std::size_t>(f.uv[k]);
    return f.uv[k] >= 0 && at < m_uvs.size() ? m_uvs[at] : euler::point2f{};
}

void obj_model::sort_faces(bool all) {
    m_visible.clear();
    for (std::size_t i = 0; i < m_faces.size(); ++i) {
        face& f = m_faces[i];
        const euler::point2f& s0 = corner(f, 0).screen;
        f.visible = euler::cross(corner(f, 1).screen - s0, s0 - corner(f, 2).screen) > 0;
        if (!f.visible && !all) {
            continue;
        }
        f.z = 0;
        const std::size_t corners = f.corners();
        for (std::size_t j = 0; j < corners; ++j) {
            f.z = x86_int(static_cast <float>(f.z) + m_vertices[static_cast <std::size_t>(f.vertex[j])].turned.z);
        }
        m_visible.push_back(static_cast <int>(i));
    }
    hoare_sort(m_visible.begin(), m_visible.end(), [this](int a, int b) {
        return m_faces[static_cast <std::size_t>(a)].z > m_faces[static_cast <std::size_t>(b)].z;
    });
}

void obj_model::render_fire_wireframe(std::span <std::uint8_t> buffer, glibc_random& random) {
    sort_faces(true);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto color = static_cast <std::uint8_t>(base_color + f.added_color);
        const auto intensity = static_cast <std::uint8_t>(shade_count);
        draw_edges(m_vertices, f, [buffer, color, intensity, &random](int x1, int y1, int x2, int y2) {
            draw_fire_line(buffer, x1, y1, x2, y2, color, intensity, random);
        });
    }
}

void obj_model::render_dots(std::span <std::uint8_t> buffer) {
    for (const vertex& v : m_vertices) {
        draw_point_wrapped(buffer, x86_int(v.screen.x), x86_int(v.screen.y), static_cast <std::uint8_t>(base_color));
    }
}

void obj_model::render_wireframe(std::span <std::uint8_t> buffer) {
    sort_faces(true);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto color = static_cast <std::uint8_t>(base_color + f.added_color);
        draw_edges(m_vertices, f, [buffer, color](int x1, int y1, int x2, int y2) {
            draw_line(buffer, x1, y1, x2, y2, color);
        });
    }
}

void obj_model::set_light_source(float x, float y, float z) {
    // Turned by 0 about each axis, which leaves it as it is
    m_light = normal_to({x, y, z});
    m_light.turned = m_light.direction;
}

void obj_model::render_hidden_lines(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto color = static_cast <std::uint8_t>(base_color + f.added_color);
        draw_edges(m_vertices, f, [buffer, color](int x1, int y1, int x2, int y2) {
            draw_line(buffer, x1, y1, x2, y2, color);
        });
    }
}

void obj_model::render_flat(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = screen_points(m_vertices, f);
        polygon_fills::draw_flat_polygon(buffer, std::span(points.data(), f.corners()),
                                         static_cast <std::uint8_t>(base_color + f.added_color));
    }
}

void obj_model::render_flat_shaded(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = screen_points(m_vertices, f);
        const float shade = static_cast <float>(base_color + f.added_color) +
                            lit(f.face_normal) * static_cast <float>(shade_count) - static_cast <float>(base_color);
        const int color = held(shade, base_color, base_color + f.added_color + shade_count);
        polygon_fills::draw_flat_polygon(buffer, std::span(points.data(), f.corners()),
                                         static_cast <std::uint8_t>(color));
    }
}

void obj_model::render_gouraud(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        auto points = screen_points(m_vertices, f);
        const std::span corners(points.data(), f.corners());
        for (std::size_t j = 0; j < corners.size(); ++j) {
            const float lint = lit(m_normals[static_cast <std::size_t>(f.normal[j])]);
            const float shade = static_cast <float>(base_color + f.added_color) +
                                lint * static_cast <float>(shade_count);
            corners[j].color = static_cast <float>(held(shade, base_color, base_color + f.added_color + shade_count));
        }
        polygon_fills::draw_gouraud_polygon(buffer, corners);
    }
}

void obj_model::render_phong(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    const polygon_fills::light_point light{.direction = m_light.turned, .length = m_light.length,
                                           .base_color = base_color, .shade_count = shade_count};
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        auto points = screen_points(m_vertices, f);
        const std::span corners(points.data(), f.corners());
        for (std::size_t j = 0; j < corners.size(); ++j) {
            corners[j].normal = m_normals[static_cast <std::size_t>(f.normal[j])].turned;
        }
        polygon_fills::draw_phong_polygon(buffer, corners, light);
    }
}

void obj_model::render_glenz(std::span <std::uint8_t> buffer) {
    sort_faces(true);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = screen_points(m_vertices, f);
        polygon_fills::draw_glenz_polygon(buffer, std::span(points.data(), f.corners()),
                                          static_cast <std::uint8_t>(base_color + f.added_color));
    }
}

void obj_model::render_glenz_shaded(std::span <std::uint8_t> buffer) {
    sort_faces(true);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = screen_points(m_vertices, f);
        float lint = lit(f.face_normal);
        if (!f.visible) {
            lint /= 2;
        }
        const int shade = held(static_cast <float>(base_color + f.added_color) +
                               lint * static_cast <float>(shade_count),
                               base_color, base_color + f.added_color + shade_count);
        polygon_fills::draw_glenz_polygon(buffer, std::span(points.data(), f.corners()),
                                          static_cast <std::uint8_t>(shade));
    }
}

void obj_model::render_texture(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture) {
    polygon_fills::check_map_256(texture, "obj_model::render_texture");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        auto points = screen_points(m_vertices, f);
        const std::span corners(points.data(), f.corners());
        for (std::size_t j = 0; j < corners.size(); ++j) {
            corners[j].uv = corner_uv(f, j);
        }
        polygon_fills::draw_textured_polygon(buffer, corners, texture);
    }
}

std::array <polygon_fills::polygon_point, 5> obj_model::mapped_points(const face& f) const {
    auto points = screen_points(m_vertices, f);
    const std::size_t corners = f.corners();
    for (std::size_t j = 0; j < corners; ++j) {
        const normal_vector& n = m_normals[static_cast <std::size_t>(f.normal[j])];
        points[j].uv = corner_uv(f, j);
        points[j].environment = {
            static_cast <float>(base_color) + static_cast <float>(shade_count) * n.turned.x() / n.length,
            static_cast <float>(base_color) + static_cast <float>(shade_count) * n.turned.y() / n.length};
    }
    return points;
}

void obj_model::render_texture_table(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture,
                                     std::span <const std::uint8_t> environment_map,
                                     std::span <const std::uint8_t> shade_table) {
    polygon_fills::check_map_256(texture, "obj_model::render_texture_table");
    check_optional_map(environment_map, "render_texture_table");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = mapped_points(f);
        polygon_fills::draw_textured_environment_polygon(buffer, std::span(points.data(), f.corners()),
                                                         texture, environment_map, shade_table,
                                                         static_cast <std::uint8_t>(base_color + f.added_color));
    }
}

void obj_model::render_texture_flat_shaded(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture,
                                           std::span <const std::uint8_t> environment_map,
                                           std::span <const std::uint8_t> shade_table) {
    polygon_fills::check_map_256(texture, "obj_model::render_texture_flat_shaded");
    check_optional_map(environment_map, "render_texture_flat_shaded");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = mapped_points(f);
        const int shade = held(static_cast <float>(base_color + f.added_color) + lit(f.face_normal) * 128, 0, 128);
        polygon_fills::draw_textured_environment_polygon(buffer, std::span(points.data(), f.corners()),
                                                         texture, environment_map, shade_table,
                                                         static_cast <std::uint8_t>(shade));
    }
}

void obj_model::render_texture_gouraud(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture,
                                       std::span <const std::uint8_t> shade_table) {
    polygon_fills::check_map_256(texture, "obj_model::render_texture_gouraud");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        auto points = mapped_points(f);
        const std::span corners(points.data(), f.corners());
        for (std::size_t j = 0; j < corners.size(); ++j) {
            const float lint = lit(m_normals[static_cast <std::size_t>(f.normal[j])]);
            corners[j].color =
                static_cast <float>(held(static_cast <float>(base_color + f.added_color) + lint * 128, 0, 128));
        }
        polygon_fills::draw_textured_shaded_polygon(buffer, corners, texture, shade_table);
    }
}

void obj_model::render_texture_environment(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture,
                                           std::span <const std::uint8_t> environment_map,
                                           std::span <const std::uint8_t> bump_map,
                                           std::span <const std::uint8_t> shade_table) {
    polygon_fills::check_map_256(texture, "obj_model::render_texture_environment");
    check_optional_map(environment_map, "render_texture_environment");
    check_optional_map(bump_map, "render_texture_environment");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = mapped_points(f);
        const auto corners = std::span(points.data(), f.corners());
        if (bump_map.empty()) {
            polygon_fills::draw_textured_environment_polygon(buffer, corners, texture, environment_map, shade_table, 0);
        } else {
            polygon_fills::draw_textured_environment_bump_polygon(buffer, corners, texture, environment_map, bump_map,
                                                                  shade_table, 0);
        }
    }
}

void obj_model::render_environment(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> environment_map,
                                   std::span <const std::uint8_t> bump_map) {
    polygon_fills::check_map_256(environment_map, "obj_model::render_environment");
    check_optional_map(bump_map, "render_environment");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = mapped_points(f);
        const auto corners = std::span(points.data(), f.corners());
        if (bump_map.empty()) {
            polygon_fills::draw_environment_polygon(buffer, corners, environment_map);
        } else {
            polygon_fills::draw_environment_bump_polygon(buffer, corners, environment_map, bump_map);
        }
    }
}

float obj_model::lit(const normal_vector& n) const noexcept {
    return euler::dot(n.turned, m_light.turned) / (n.length * m_light.length);
}

void radian_angles::advance(double deltatime, double rate) noexcept {
    x = static_cast <float>(static_cast <double>(x) + deltatime * rate);
    y = static_cast <float>(static_cast <double>(y) + deltatime * rate);
    z = static_cast <float>(static_cast <double>(z) + deltatime * rate);
}

axis_turns axis_turns::of(const radian_angles& a) {
    return {without_translation(euler::rotation_matrix3_x(euler::radianf(a.x))),
            without_translation(euler::rotation_matrix3_y(euler::radianf(a.y))),
            without_translation(euler::rotation_matrix3_z(euler::radianf(a.z)))};
}

axis_turns axis_turns::about_each(float cosine, float sine) {
    return {euler::matrix <float, 3, 3>{{1, 0, 0}, {0, cosine, -sine}, {0, sine, cosine}},
            euler::matrix <float, 3, 3>{{cosine, 0, sine}, {0, 1, 0}, {-sine, 0, cosine}},
            euler::matrix <float, 3, 3>{{cosine, -sine, 0}, {sine, cosine, 0}, {0, 0, 1}}};
}

void rotate_vertex(obj_model::vertex& v, const axis_turns& t) noexcept {
    v.turned = euler::point3f(t.about_z * (t.about_y * (t.about_x * v.position.vec())));
}

void project_vertex(obj_model::vertex& v, float scale, neutrino::point centre, int eye) noexcept {
    const auto e = static_cast <float>(eye);
    const euler::point3f& r = v.turned;
    v.screen = {static_cast <float>(centre.x) + (scale * r.x * e) / (scale * r.z + e),
                static_cast <float>(centre.y) + (scale * r.y * e) / (scale * r.z + e)};
}

} // namespace demoscene
