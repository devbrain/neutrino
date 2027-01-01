#include "table_plasma.hh"
#include "../../geometry/sine_table.hh"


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

} // namespace demoscene::table_plasma
