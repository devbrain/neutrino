#include "table_plasma.hh"

#include <cmath>
#include <cstddef>
#include <numbers>

namespace demoscene::table_plasma {

namespace {

// Pascal stores round(...) + 128 in a byte: what does not fit wraps.
std::array <std::uint8_t, 256> make_table(double (*f)(double)) {
    std::array <std::uint8_t, 256> table{};
    for (std::size_t x = 0; x < table.size(); ++x) {
        const double angle = 2.0 * std::numbers::pi * static_cast <double>(x) / 255.0;
        table[x] = static_cast <std::uint8_t>(std::lround(f(angle) * 128.0) + 128);
    }
    return table;
}

} // namespace

const std::array <std::uint8_t, 256> stab1 = make_table([](double a) { return std::sin(a); });
const std::array <std::uint8_t, 256> stab2 = make_table([](double a) { return std::cos(a); });

} // namespace demoscene::table_plasma
