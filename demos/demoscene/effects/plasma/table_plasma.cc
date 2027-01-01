#include "table_plasma.hh"
#include "../../geometry/sine_table.hh"
#include "../../runtime/turbo_pascal_real.hh"

#include <cmath>
#include <cstddef>
#include <numbers>

namespace demoscene::table_plasma {

namespace {

// Pascal stores round(...) + 128 in a byte: what does not fit wraps.
std::array <std::uint8_t, 256> make_table(wave shape) {
    std::array <std::uint8_t, 256> table{};
    fill_sine_table(table, {.amplitude = 128, .offset = 128, .period = 255, .shape = shape});
    return table;
}

} // namespace

const std::array <std::uint8_t, 256> sine_table = make_table(wave::sine);
const std::array <std::uint8_t, 256> cosine_table = make_table(wave::cosine);

dac_palette three_sine_palette(int blue_turns) {
    namespace tp = turbo_pascal;
    const double pi = tp::software_real(std::numbers::pi);
    const auto level = [](double wave) { return 32 + static_cast <int>(std::trunc(tp::software_product(31, wave))); };
    dac_palette entries{};
    for (int i = 0; i < 256; ++i) {
        const double turn = tp::software_product(i, pi);
        entries[static_cast <std::size_t>(i)] = {
            level(tp::software_sin(tp::software_ratio(turn, 128))),
            level(tp::software_sin(tp::software_ratio(tp::software_product(turn, 2), 128))),
            level(tp::software_cos(tp::software_ratio(tp::software_product(turn, blue_turns), 128)))};
    }
    return entries;
}

void draw_table_plasma(screen& s, const neutrino::rect& cells, std::uint8_t x_phase, std::uint8_t y_phase) {
    const auto at = [](int index) { return static_cast <std::size_t>(index % 255); };
    const std::uint8_t y_shift = sine_table[at(y_phase)];
    for (int y = cells.y; y < cells.y + cells.h; ++y) {
        const auto row = s.row(y);
        const std::uint8_t x_shift = sine_table[at(y + x_phase)];
        for (int x = cells.x; x < cells.x + cells.w; ++x) {
            // c is a byte: the sum wraps at 256 before the mod 255
            const auto c = static_cast <std::uint8_t>(sine_table[at(x + x_shift)] + cosine_table[at(y + y_shift)]);
            row[static_cast <std::size_t>(x)] = static_cast <std::uint8_t>(c % 255);
        }
    }
}

} // namespace demoscene::table_plasma
