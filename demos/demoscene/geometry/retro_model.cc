#include "retro_model.hh"
#include "depth_sort.hh"
#include "../raster/retro_gfx.hh"
#include "../raster/retro_poly.hh"
#include "../runtime/x86_conversion.hh"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <system_error>
#include <array>
#include <cstdint>
#include <span>
#include <string_view>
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
                throw std::invalid_argument("retro_model: a vertex without three finite numbers, at " +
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
                throw std::invalid_argument("retro_model: a texture coordinate not finite, at " +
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
                throw std::invalid_argument("retro_model: a normal's number not finite, at " +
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
                    throw std::invalid_argument("retro_model: a face's number out of range at " +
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
            throw std::invalid_argument("retro_model: a number this does not read as the library does, at " +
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

/// The length of (@p x, @p y, @p z), in float as the library works it out.
[[nodiscard]] float length(float x, float y, float z) {
    return std::sqrt(x * x + y * y + z * z);
}

/// The library's turning of a normal by @p m, into its turned coordinates.
void turn(retro_model::normal_vector& n, const std::array <std::array <float, 3>, 3>& m) {
    n.rnx = n.nx * m[0][0] + n.ny * m[1][0] + n.nz * m[2][0];
    n.rny = n.nx * m[0][1] + n.ny * m[1][1] + n.nz * m[2][1];
    n.rnz = n.nx * m[0][2] + n.ny * m[1][2] + n.nz * m[2][2];
}

/// The library's points of face @p f: its corners on the screen, the rest of each point 0.
[[nodiscard]] std::array <retro_poly::polygon_point, 5> screen_points(const std::vector <retro_model::vertex>& vertices,
                                                                      const retro_model::face& f) {
    std::array <retro_poly::polygon_point, 5> points{};
    for (std::size_t j = 0; j < static_cast <std::size_t>(f.vertices); ++j) {
        const retro_model::vertex& v = vertices[static_cast <std::size_t>(f.vertex[j])];
        points[j].x = v.sx;
        points[j].y = v.sy;
    }
    return points;
}

/// Face @p f's edges, each from a corner to the next and the last to the first, each end truncated
/// to its pixel as x86 truncates, to @p line.
template <typename Line>
void draw_edges(const std::vector <retro_model::vertex>& vertices, const retro_model::face& f, Line line) {
    const auto corners = static_cast <std::size_t>(f.vertices);
    for (std::size_t j = 0; j < corners; ++j) {
        const retro_model::vertex& p1 = vertices[static_cast <std::size_t>(f.vertex[j])];
        const retro_model::vertex& p2 = vertices[static_cast <std::size_t>(f.vertex[(j + 1) % corners])];
        line(x86_int(p1.sx), x86_int(p1.sy), x86_int(p2.sx), x86_int(p2.sy));
    }
}

/// CLAMP: @p n held to @p l .. @p h - 1, the rest truncated; no number is the lowest int.
[[nodiscard]] int held(float n, int l, int h) {
    if (n < static_cast <float>(l)) {
        return l;
    }
    return n > static_cast <float>(h - 1) ? h - 1 : x86_int(n);
}

/// A 256x256 map that @p render reads.
/// @throws std::invalid_argument for a map of another size.
void check_map(std::span <const std::uint8_t> map, const char* render) {
    if (map.size() != 256u * 256u) {
        throw std::invalid_argument(std::string("retro_model::") + render + ": a map of other than 256x256 pixels");
    }
}

/// A map that @p render reads where it is not empty.
/// @throws std::invalid_argument for a map of other than 256x256 pixels.
void check_optional_map(std::span <const std::uint8_t> map, const char* render) {
    if (!map.empty()) {
        check_map(map, render);
    }
}

} // namespace

retro_model retro_model::load(std::string_view obj, int scale) {
    retro_model model;
    obj_text text(obj);
    for (std::string_view word = text.word(); !word.empty(); word = text.word()) {
        if (word == "v") {
            const auto [x, y, z] = text.coordinates();
            model.m_vertices.push_back(vertex{.x = x, .y = y, .z = z});
        } else if (word == "vt") {
            const auto [u, v] = text.uv();
            model.m_uvs.push_back(uv_point{.u = u * static_cast <float>(scale), .v = v * static_cast <float>(scale)});
        } else if (word == "vn") {
            const auto [x, y, z] = text.normal();
            model.m_normals.push_back(normal_vector{.nx = x, .ny = y, .nz = z, .nn = length(x, y, z)});
        } else if (word == "f") {
            std::array <int, 4> corners{};
            std::array <int, 4> uvs{};
            std::array <int, 4> normals{};
            face f;
            f.vertices = text.corners(corners, uvs, normals);
            for (std::size_t i = 0; i < static_cast <std::size_t>(f.vertices); ++i) {
                if (corners[i] < 1) {
                    throw std::invalid_argument("retro_model: a face's corner names vertex " +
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
        for (std::size_t i = 0; i < static_cast <std::size_t>(f.vertices); ++i) {
            if (f.vertex[i] >= count) {
                throw std::invalid_argument("retro_model: a face's corner names vertex " +
                                            std::to_string(f.vertex[i] + 1) + " of " + std::to_string(count));
            }
        }
    }
    // RETRO_InitializeVertexNormals, for a model with none: each vertex's own, from the origin to it,
    // whatever normals the corners name
    if (model.m_normals.empty()) {
        for (const vertex& v : model.m_vertices) {
            model.m_normals.push_back(
                normal_vector{.nx = v.x, .ny = v.y, .nz = v.z, .nn = length(v.x, v.y, v.z)});
        }
        for (face& f : model.m_faces) {
            f.normal = f.vertex;
        }
    } else {
        const auto normal_count = static_cast <int>(model.m_normals.size());
        for (face& f : model.m_faces) {
            for (std::size_t i = 0; i < static_cast <std::size_t>(f.vertices); ++i) {
                if (f.normal[i] < 1) {
                    throw std::invalid_argument("retro_model: a face's corner names normal " +
                                                std::to_string(f.normal[i]) + ", where they count from 1");
                }
                if (f.normal[i] > normal_count) {
                    throw std::invalid_argument("retro_model: a face's corner names normal " +
                                                std::to_string(f.normal[i]) + " of " + std::to_string(normal_count));
                }
                f.normal[i] -= 1;
            }
        }
    }
    // RETRO_InitializeFaceNormals: the cross product of the edges from the first corner
    for (face& f : model.m_faces) {
        const vertex& v0 = model.corner(f, 0);
        const vertex& v1 = model.corner(f, 1);
        const vertex& v2 = model.corner(f, 2);
        const float x1 = v0.x - v1.x;
        const float y1 = v0.y - v1.y;
        const float z1 = v0.z - v1.z;
        const float x2 = v0.x - v2.x;
        const float y2 = v0.y - v2.y;
        const float z2 = v0.z - v2.z;
        normal_vector& n = f.facenormal;
        n.nx = y1 * z2 - z1 * y2;
        n.ny = z1 * x2 - x1 * z2;
        n.nz = x1 * y2 - y1 * x2;
        n.nn = length(n.nx, n.ny, n.nz);
    }
    return model;
}

void retro_model::rotate(const retro_angles& a) {
    const float ax = a.x;
    const float ay = a.y;
    const float az = a.z;
    auto& m = m_matrix;
    m[0][0] = std::cos(az) * std::cos(ay);
    m[1][0] = std::sin(az) * std::cos(ay);
    m[2][0] = -std::sin(ay);
    m[0][1] = std::cos(az) * std::sin(ay) * std::sin(ax) - std::sin(az) * std::cos(ax);
    m[1][1] = std::sin(az) * std::sin(ay) * std::sin(ax) + std::cos(ax) * std::cos(az);
    m[2][1] = std::sin(ax) * std::cos(ay);
    m[0][2] = std::cos(az) * std::sin(ay) * std::cos(ax) + std::sin(az) * std::sin(ax);
    m[1][2] = std::sin(az) * std::sin(ay) * std::cos(ax) - std::cos(az) * std::sin(ax);
    m[2][2] = std::cos(ax) * std::cos(ay);
    for (vertex& v : m_vertices) {
        v.rx = v.x * m[0][0] + v.y * m[1][0] + v.z * m[2][0];
        v.ry = v.x * m[0][1] + v.y * m[1][1] + v.z * m[2][1];
        v.rz = v.x * m[0][2] + v.y * m[1][2] + v.z * m[2][2];
    }
    for (normal_vector& n : m_normals) {
        turn(n, m);
    }
    for (face& f : m_faces) {
        turn(f.facenormal, m);
    }
}

void retro_model::project(float scale, int x, int y, int eye) {
    for (vertex& v : m_vertices) {
        project_vertex(v, scale, x, y, eye);
    }
}

const retro_model::vertex& retro_model::corner(const face& f, std::size_t k) const noexcept {
    static constexpr vertex none{};
    const auto index = static_cast <std::size_t>(f.vertex[k]);
    return index < m_vertices.size() ? m_vertices[index] : none;
}

void retro_model::sort_faces(bool all) {
    m_visible.clear();
    for (std::size_t i = 0; i < m_faces.size(); ++i) {
        face& f = m_faces[i];
        const vertex& v0 = corner(f, 0);
        const vertex& v1 = corner(f, 1);
        const vertex& v2 = corner(f, 2);
        const float visible = (v1.sx - v0.sx) * (v0.sy - v2.sy) - (v1.sy - v0.sy) * (v0.sx - v2.sx);
        f.visible = visible > 0;
        if (!f.visible && !all) {
            continue;
        }
        f.z = 0;
        for (std::size_t j = 0; j < static_cast <std::size_t>(f.vertices); ++j) {
            f.z = x86_int(static_cast <float>(f.z) + m_vertices[static_cast <std::size_t>(f.vertex[j])].rz);
        }
        m_visible.push_back(static_cast <int>(i));
    }
    hoare_sort(m_visible.begin(), m_visible.end(), [this](int a, int b) {
        return m_faces[static_cast <std::size_t>(a)].z > m_faces[static_cast <std::size_t>(b)].z;
    });
}

void retro_model::render_fire_wireframe(std::span <std::uint8_t> buffer, glibc_random& random) {
    sort_faces(true);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto color = static_cast <std::uint8_t>(c + f.c);
        const auto intensity = static_cast <std::uint8_t>(cintensity);
        draw_edges(m_vertices, f, [buffer, color, intensity, &random](int x1, int y1, int x2, int y2) {
            retro_gfx::draw_fire_line(buffer, x1, y1, x2, y2, color, intensity, random);
        });
    }
}

void retro_model::render_dots(std::span <std::uint8_t> buffer) {
    for (const vertex& v : m_vertices) {
        retro_gfx::put_pixel(buffer, x86_int(v.sx), x86_int(v.sy), static_cast <std::uint8_t>(c));
    }
}

void retro_model::render_wireframe(std::span <std::uint8_t> buffer) {
    sort_faces(true);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto color = static_cast <std::uint8_t>(c + f.c);
        draw_edges(m_vertices, f, [buffer, color](int x1, int y1, int x2, int y2) {
            retro_gfx::draw_line(buffer, x1, y1, x2, y2, color);
        });
    }
}

void retro_model::set_light_source(float x, float y, float z) {
    // Turned by 0 about each axis, which leaves it as it is
    m_light = normal_vector{.nx = x, .ny = y, .nz = z, .nn = length(x, y, z), .rnx = x, .rny = y, .rnz = z};
}

void retro_model::render_hidden_lines(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto color = static_cast <std::uint8_t>(c + f.c);
        draw_edges(m_vertices, f, [buffer, color](int x1, int y1, int x2, int y2) {
            retro_gfx::draw_line(buffer, x1, y1, x2, y2, color);
        });
    }
}

void retro_model::render_flat(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = screen_points(m_vertices, f);
        retro_poly::draw_flat_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)),
                                      static_cast <std::uint8_t>(c + f.c));
    }
}

void retro_model::render_flat_shaded(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = screen_points(m_vertices, f);
        const float shade = static_cast <float>(c + f.c) + lit(f.facenormal) * static_cast <float>(cintensity) -
                            static_cast <float>(c);
        const int color = held(shade, c, c + f.c + cintensity);
        retro_poly::draw_flat_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)),
                                      static_cast <std::uint8_t>(color));
    }
}

void retro_model::render_gouraud(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        auto points = screen_points(m_vertices, f);
        for (std::size_t j = 0; j < static_cast <std::size_t>(f.vertices); ++j) {
            const float lint = lit(m_normals[static_cast <std::size_t>(f.normal[j])]);
            const float shade = static_cast <float>(c + f.c) + lint * static_cast <float>(cintensity);
            points[j].c = static_cast <float>(held(shade, c, c + f.c + cintensity));
        }
        retro_poly::draw_gouraud_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)));
    }
}

void retro_model::render_phong(std::span <std::uint8_t> buffer) {
    sort_faces(false);
    const retro_poly::light_point light{.nx = m_light.rnx, .ny = m_light.rny, .nz = m_light.rnz, .nn = m_light.nn,
                                        .c = c, .cintensity = cintensity};
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        auto points = screen_points(m_vertices, f);
        for (std::size_t j = 0; j < static_cast <std::size_t>(f.vertices); ++j) {
            const normal_vector& n = m_normals[static_cast <std::size_t>(f.normal[j])];
            points[j].nx = n.rnx;
            points[j].ny = n.rny;
            points[j].nz = n.rnz;
        }
        retro_poly::draw_phong_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)),
                                       light);
    }
}

void retro_model::render_glenz(std::span <std::uint8_t> buffer) {
    sort_faces(true);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = screen_points(m_vertices, f);
        retro_poly::draw_glenz_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)),
                                       static_cast <std::uint8_t>(c + f.c));
    }
}

void retro_model::render_glenz_shaded(std::span <std::uint8_t> buffer) {
    sort_faces(true);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = screen_points(m_vertices, f);
        float lint = lit(f.facenormal);
        if (!f.visible) {
            lint /= 2;
        }
        const int shade = held(static_cast <float>(c + f.c) + lint * static_cast <float>(cintensity), c,
                               c + f.c + cintensity);
        retro_poly::draw_glenz_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)),
                                       static_cast <std::uint8_t>(shade));
    }
}

void retro_model::render_texture(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texmap) {
    check_map(texmap, "render_texture");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        auto points = screen_points(m_vertices, f);
        for (std::size_t j = 0; j < static_cast <std::size_t>(f.vertices); ++j) {
            const auto at = static_cast <std::size_t>(f.uv[j]);
            const uv_point uv = f.uv[j] >= 0 && at < m_uvs.size() ? m_uvs[at] : uv_point{};
            points[j].u = uv.u;
            points[j].v = uv.v;
        }
        retro_poly::draw_texmap_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)),
                                        texmap);
    }
}

std::array <retro_poly::polygon_point, 5> retro_model::mapped_points(const face& f) const noexcept {
    auto points = screen_points(m_vertices, f);
    for (std::size_t j = 0; j < static_cast <std::size_t>(f.vertices); ++j) {
        const auto at = static_cast <std::size_t>(f.uv[j]);
        const uv_point uv = f.uv[j] >= 0 && at < m_uvs.size() ? m_uvs[at] : uv_point{};
        const normal_vector& n = m_normals[static_cast <std::size_t>(f.normal[j])];
        points[j].u = uv.u;
        points[j].v = uv.v;
        points[j].e = static_cast <float>(c) + static_cast <float>(cintensity) * n.rnx / n.nn;
        points[j].w = static_cast <float>(c) + static_cast <float>(cintensity) * n.rny / n.nn;
    }
    return points;
}

void retro_model::render_texture_table(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texmap,
                                       std::span <const std::uint8_t> envmap,
                                       std::span <const std::uint8_t> shadetable) {
    check_map(texmap, "render_texture_table");
    check_optional_map(envmap, "render_texture_table");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = mapped_points(f);
        retro_poly::draw_texmap_envmap_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)),
                                               texmap, envmap, shadetable, static_cast <std::uint8_t>(c + f.c));
    }
}

void retro_model::render_texture_flat_shaded(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texmap,
                                             std::span <const std::uint8_t> envmap,
                                             std::span <const std::uint8_t> shadetable) {
    check_map(texmap, "render_texture_flat_shaded");
    check_optional_map(envmap, "render_texture_flat_shaded");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = mapped_points(f);
        const int shade = held(static_cast <float>(c + f.c) + lit(f.facenormal) * 128, 0, 128);
        retro_poly::draw_texmap_envmap_polygon(buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)),
                                               texmap, envmap, shadetable, static_cast <std::uint8_t>(shade));
    }
}

void retro_model::render_texture_gouraud(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texmap,
                                         std::span <const std::uint8_t> shadetable) {
    check_map(texmap, "render_texture_gouraud");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        auto points = mapped_points(f);
        for (std::size_t j = 0; j < static_cast <std::size_t>(f.vertices); ++j) {
            const float lint = lit(m_normals[static_cast <std::size_t>(f.normal[j])]);
            points[j].c = static_cast <float>(held(static_cast <float>(c + f.c) + lint * 128, 0, 128));
        }
        retro_poly::draw_texmap_gouraud_polygon(
            buffer, std::span(points.data(), static_cast <std::size_t>(f.vertices)), texmap, shadetable);
    }
}

void retro_model::render_texture_environment(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texmap,
                                             std::span <const std::uint8_t> envmap,
                                             std::span <const std::uint8_t> bumpmap,
                                             std::span <const std::uint8_t> shadetable) {
    check_map(texmap, "render_texture_environment");
    check_optional_map(envmap, "render_texture_environment");
    check_optional_map(bumpmap, "render_texture_environment");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = mapped_points(f);
        const auto corners = std::span(points.data(), static_cast <std::size_t>(f.vertices));
        if (bumpmap.empty()) {
            retro_poly::draw_texmap_envmap_polygon(buffer, corners, texmap, envmap, shadetable, 0);
        } else {
            retro_poly::draw_texmap_envmap_bump_polygon(buffer, corners, texmap, envmap, bumpmap, shadetable, 0);
        }
    }
}

void retro_model::render_environment(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> envmap,
                                     std::span <const std::uint8_t> bumpmap) {
    check_map(envmap, "render_environment");
    check_optional_map(bumpmap, "render_environment");
    sort_faces(false);
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto points = mapped_points(f);
        const auto corners = std::span(points.data(), static_cast <std::size_t>(f.vertices));
        if (bumpmap.empty()) {
            retro_poly::draw_envmap_polygon(buffer, corners, envmap);
        } else {
            retro_poly::draw_envmap_bump_polygon(buffer, corners, envmap, bumpmap);
        }
    }
}

float retro_model::lit(const normal_vector& n) const noexcept {
    return (n.rnx * m_light.rnx + n.rny * m_light.rny + n.rnz * m_light.rnz) / (n.nn * m_light.nn);
}

void retro_angles::advance(double deltatime, double rate) noexcept {
    x = static_cast <float>(static_cast <double>(x) + deltatime * rate);
    y = static_cast <float>(static_cast <double>(y) + deltatime * rate);
    z = static_cast <float>(static_cast <double>(z) + deltatime * rate);
}

retro_turn retro_turn::of(const retro_angles& a) noexcept {
    return {std::cos(a.x), std::sin(a.x), std::cos(a.y), std::sin(a.y), std::cos(a.z), std::sin(a.z)};
}

void rotate_vertex(retro_model::vertex& v, const retro_turn& t) noexcept {
    v.ry = v.y * t.cos_x - v.z * t.sin_x;
    v.rz = v.y * t.sin_x + v.z * t.cos_x;
    v.rx = v.x * t.cos_y + v.rz * t.sin_y;
    v.rz = v.x * -t.sin_y + v.rz * t.cos_y;
    const float rx = v.rx * t.cos_z - v.ry * t.sin_z;
    v.ry = v.rx * t.sin_z + v.ry * t.cos_z;
    v.rx = rx;
}

void project_vertex(retro_model::vertex& v, float scale, int x, int y, int eye) noexcept {
    const auto e = static_cast <float>(eye);
    v.sx = static_cast <float>(x) + (scale * v.rx * e) / (scale * v.rz + e);
    v.sy = static_cast <float>(y) + (scale * v.ry * e) / (scale * v.rz + e);
}

} // namespace demoscene
