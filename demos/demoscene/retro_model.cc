#include "retro_model.hh"
#include "retro_gfx.hh"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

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

    /// "%f %f\n" for a vt line, "%f %f %f\n" for a vn one: up to @p count numbers read past, as
    /// many as there are.
    void skip_numbers(int count) {
        float value = 0;
        for (int n = 0; n < count; ++n) {
            if (!number(value)) {
                return;
            }
        }
        skip_space();
    }

    /// "%d/%d/%d %d/%d/%d %d/%d/%d %d/%d/%d\n": a face's corners, as many as were read whole, at
    /// most 4; the vertex of each, counted from 1, into @p vertex.
    [[nodiscard]] int corners(std::array <int, 4>& vertex) {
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

} // namespace

retro_model retro_model::load(std::string_view obj) {
    retro_model model;
    obj_text text(obj);
    for (std::string_view word = text.word(); !word.empty(); word = text.word()) {
        if (word == "v") {
            const auto [x, y, z] = text.coordinates();
            model.m_vertices.push_back(vertex{.x = x, .y = y, .z = z});
        } else if (word == "vt") {
            text.skip_numbers(2);
        } else if (word == "vn") {
            text.skip_numbers(3);
        } else if (word == "f") {
            std::array <int, 4> corners{};
            face f;
            f.vertices = text.corners(corners);
            for (std::size_t i = 0; i < static_cast <std::size_t>(f.vertices); ++i) {
                if (corners[i] < 1) {
                    throw std::invalid_argument("retro_model: a face's corner names vertex " +
                                                std::to_string(corners[i]) + ", where they count from 1");
                }
                f.vertex[i] = corners[i] - 1;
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
    return model;
}

void retro_model::rotate(float ax, float ay, float az) {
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
}

void retro_model::project(float scale, int x, int y, int eye) {
    const auto e = static_cast <float>(eye);
    for (vertex& v : m_vertices) {
        v.sx = static_cast <float>(x) + (scale * v.rx * e) / (scale * v.rz + e);
        v.sy = static_cast <float>(y) + (scale * v.ry * e) / (scale * v.rz + e);
    }
}

void retro_model::sort_all_faces() {
    m_visible.clear();
    for (std::size_t i = 0; i < m_faces.size(); ++i) {
        face& f = m_faces[i];
        f.z = 0;
        for (std::size_t j = 0; j < static_cast <std::size_t>(f.vertices); ++j) {
            f.z = static_cast <int>(static_cast <float>(f.z) + m_vertices[static_cast <std::size_t>(f.vertex[j])].rz);
        }
        m_visible.push_back(static_cast <int>(i));
    }
    if (!m_visible.empty()) {
        quicksort(0, static_cast <int>(m_visible.size()) - 1);
    }
}

void retro_model::quicksort(int lo, int hi) {
    const auto depth = [this](int i) {
        return m_faces[static_cast <std::size_t>(m_visible[static_cast <std::size_t>(i)])].z;
    };
    int i = lo;
    int j = hi;
    const int z = depth((lo + hi) / 2);
    while (i <= j) {
        while (depth(i) > z) {
            ++i;
        }
        while (depth(j) < z) {
            --j;
        }
        if (i <= j) {
            std::swap(m_visible[static_cast <std::size_t>(i)], m_visible[static_cast <std::size_t>(j)]);
            ++i;
            --j;
        }
    }
    if (i < hi) {
        quicksort(i, hi);
    }
    if (lo < j) {
        quicksort(lo, j);
    }
}

void retro_model::render_fire_wireframe(std::span <std::uint8_t> buffer, retro_random& random) {
    sort_all_faces();
    for (const int index : m_visible) {
        const face& f = m_faces[static_cast <std::size_t>(index)];
        const auto color = static_cast <std::uint8_t>(c + f.c);
        const auto corners = static_cast <std::size_t>(f.vertices);
        for (std::size_t j = 0; j < corners; ++j) {
            const vertex& p1 = m_vertices[static_cast <std::size_t>(f.vertex[j])];
            const vertex& p2 = m_vertices[static_cast <std::size_t>(f.vertex[(j + 1) % corners])];
            retro_gfx::draw_fire_line(buffer, static_cast <int>(p1.sx), static_cast <int>(p1.sy),
                                      static_cast <int>(p2.sx), static_cast <int>(p2.sy), color,
                                      static_cast <std::uint8_t>(cintensity), random);
        }
    }
}

} // namespace demoscene
