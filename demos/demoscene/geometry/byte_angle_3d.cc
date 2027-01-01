#include "byte_angle_3d.hh"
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
trig_table rounded_table(wave shape) {
    trig_table table{};
    fill_sine_table(table, {.amplitude = trig_table_one, .shape = shape});
    return table;
}

/// The unit's real table of @p shape over 255 steps of a turn, 256 entries: entry 255 is a whole turn.
std::array <double, 256> real_table(wave shape) {
    std::array <double, 256> table{};
    fill_sine_table(table, {.period = 255, .shape = shape});
    return table;
}

} // namespace

const trig_table& sine_table_128() {
    static const trig_table table = rounded_table(wave::sine);
    return table;
}

const trig_table& cosine_table_128() {
    static const trig_table table = rounded_table(wave::cosine);
    return table;
}

trig_table negated(const trig_table& table) noexcept {
    trig_table out{};
    for (std::size_t i = 0; i < table.size(); ++i) {
        out[i] = -table[i];
    }
    return out;
}

int wrapped_cosine(const trig_table& sine, std::uint8_t i) noexcept {
    return sine[(i + 192U) % 255U];
}

const trig_tables& negated_trig_tables() {
    static const trig_tables tables{negated(sine_table_128()), negated(cosine_table_128())};
    return tables;
}

const trig_tables& negated_cosine_tables() {
    static const trig_tables tables{sine_table_128(), negated(cosine_table_128())};
    return tables;
}

const trig_tables& wrapped_cosine_tables() {
    static const trig_tables tables = [] {
        trig_tables t{sine_table_128(), {}};
        for (std::size_t i = 0; i < t.cosine.size(); ++i) {
            t.cosine[i] = wrapped_cosine(t.sine, static_cast <std::uint8_t>(i));
        }
        return t;
    }();
    return tables;
}

euler::vec3i rotate_by_tables(const euler::vec3i& p, byte_angles a, const trig_tables& tables) noexcept {
    const trig_table& c = tables.cosine;
    const trig_table& s = tables.sine;
    const int i = (c[a.y] * p.x() - s[a.y] * p.z()) / trig_table_one;
    const int j = (c[a.z] * p.y() - s[a.z] * i) / trig_table_one;
    const int k = (c[a.y] * p.z() + s[a.y] * p.x()) / trig_table_one;
    return {(c[a.z] * i + s[a.z] * p.y()) / trig_table_one,
            (c[a.x] * j + s[a.x] * k) / trig_table_one,
            (c[a.x] * k - s[a.x] * j) / trig_table_one};
}

euler::vec3d rotate_in_reals(const euler::vec3d& p, byte_angles a) noexcept {
    static const std::array <double, 256> c = real_table(wave::cosine);
    static const std::array <double, 256> s = real_table(wave::sine);
    const double i = c[a.y] * p.x() - s[a.y] * p.z();
    const double j = c[a.z] * p.y() - s[a.z] * i;
    const double k = c[a.y] * p.z() + s[a.y] * p.x();
    return {c[a.z] * i + s[a.z] * p.y(), c[a.x] * j + s[a.x] * k, c[a.x] * k - s[a.x] * j};
}

shaded_corner project_shaded_corner(const euler::vec3d& r, int depth, neutrino::point centre) noexcept {
    const double z = r.z() + 60;
    return {.screen = {centre.x + static_cast <int>(std::lround((r.x() * depth) / z)),
                       centre.y + static_cast <int>(std::lround((r.y() * depth * 0.8333) / z))},
            .shade = 15 + static_cast <int>(std::lround(r.z() / 1.2))};
}

neutrino::point perspective_project(const euler::vec3i& p, int distance, neutrino::point centre) noexcept {
    if (p.z() == distance) {
        return {centre.x - 1, centre.y - 1};
    }
    return {centre.x + p.x() * distance / (p.z() - distance), centre.y + p.y() * distance / (p.z() - distance)};
}

bool faces_front(neutrino::point a, neutrino::point b, neutrino::point c) noexcept {
    return static_cast <std::int16_t>(euler::cross(euler::vec2i{c.x - a.x, c.y - a.y},
                                                   euler::vec2i{b.x - a.x, b.y - a.y})) <= 0;
}

} // namespace demoscene
