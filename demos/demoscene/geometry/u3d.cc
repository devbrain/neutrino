#include "u3d.hh"
#include "sine_table.hh"

#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace demoscene {

namespace {

/// A table of @p shape in 128ths, rounded as Pascal's round.
u3d_table rounded_table(wave shape) {
    u3d_table table{};
    fill_sine_table(table, {.amplitude = u3d_one, .shape = shape});
    return table;
}

/// The unit's real table of @p shape over 255 steps of a turn, 256 entries: entry 255 is a whole turn.
std::array <double, 256> real_table(wave shape) {
    std::array <double, 256> table{};
    fill_sine_table(table, {.period = 255, .shape = shape});
    return table;
}

} // namespace

const u3d_table& u3d_sine_table() {
    static const u3d_table table = rounded_table(wave::sine);
    return table;
}

const u3d_table& u3d_cosine_table() {
    static const u3d_table table = rounded_table(wave::cosine);
    return table;
}

u3d_table negated(const u3d_table& table) noexcept {
    u3d_table out{};
    for (std::size_t i = 0; i < table.size(); ++i) {
        out[i] = -table[i];
    }
    return out;
}

int wrapped_cos(const u3d_table& sine, std::uint8_t i) noexcept {
    return sine[(i + 192U) % 255U];
}

const u3d_tables& u3d_unit_tables() {
    static const u3d_tables tables{negated(u3d_sine_table()), negated(u3d_cosine_table())};
    return tables;
}

const u3d_tables& threedee_tables() {
    static const u3d_tables tables{u3d_sine_table(), negated(u3d_cosine_table())};
    return tables;
}

const u3d_tables& wrapped_cos_tables() {
    static const u3d_tables tables = [] {
        u3d_tables t{u3d_sine_table(), {}};
        for (std::size_t i = 0; i < t.cosine.size(); ++i) {
            t.cosine[i] = wrapped_cos(t.sine, static_cast <std::uint8_t>(i));
        }
        return t;
    }();
    return tables;
}

euler::vec3i u3d_rotate(const euler::vec3i& p, u3d_angles a, const u3d_tables& tables) noexcept {
    const u3d_table& c = tables.cosine;
    const u3d_table& s = tables.sine;
    const int i = (c[a.y] * p.x() - s[a.y] * p.z()) / u3d_one;
    const int j = (c[a.z] * p.y() - s[a.z] * i) / u3d_one;
    const int k = (c[a.y] * p.z() + s[a.y] * p.x()) / u3d_one;
    return {(c[a.z] * i + s[a.z] * p.y()) / u3d_one,
            (c[a.x] * j + s[a.x] * k) / u3d_one,
            (c[a.x] * k - s[a.x] * j) / u3d_one};
}

euler::vec3d u3d_rotate_real(const euler::vec3d& p, u3d_angles a) noexcept {
    static const std::array <double, 256> c = real_table(wave::cosine);
    static const std::array <double, 256> s = real_table(wave::sine);
    const double i = c[a.y] * p.x() - s[a.y] * p.z();
    const double j = c[a.z] * p.y() - s[a.z] * i;
    const double k = c[a.y] * p.z() + s[a.y] * p.x();
    return {c[a.z] * i + s[a.z] * p.y(), c[a.x] * j + s[a.x] * k, c[a.x] * k - s[a.x] * j};
}

u3d_tmap_corner u3d_tmap_project(const euler::vec3d& r, int depth, neutrino::point centre) noexcept {
    const double z = r.z() + 60;
    return {.screen = {centre.x + static_cast <int>(std::lround((r.x() * depth) / z)),
                       centre.y + static_cast <int>(std::lround((r.y() * depth * 0.8333) / z))},
            .shade = 15 + static_cast <int>(std::lround(r.z() / 1.2))};
}

neutrino::point u3d_project(const euler::vec3i& p, int distance, neutrino::point centre) noexcept {
    if (p.z() == distance) {
        return {centre.x - 1, centre.y - 1};
    }
    return {centre.x + p.x() * distance / (p.z() - distance), centre.y + p.y() * distance / (p.z() - distance)};
}

bool u3d_faces_front(neutrino::point a, neutrino::point b, neutrino::point c) noexcept {
    return static_cast <std::int16_t>(euler::cross(euler::vec2i{c.x - a.x, c.y - a.y},
                                                   euler::vec2i{b.x - a.x, b.y - a.y})) <= 0;
}

} // namespace demoscene
