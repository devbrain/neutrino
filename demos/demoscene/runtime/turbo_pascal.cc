#include "turbo_pascal.hh"
#include "../screen/retrace_clock.hh"

namespace demoscene::turbo_pascal {

time_of_day time_of_day_after(std::uint64_t retraces) noexcept {
    constexpr std::uint64_t per_second = retrace_clock::vga_per_second;
    const std::uint64_t seconds = retraces / per_second;
    const std::uint64_t minutes = seconds / 60;
    return {static_cast <int>((12 + minutes / 60) % 24), static_cast <int>(minutes % 60),
            static_cast <int>(seconds % 60), static_cast <int>(retraces % per_second * 100 / per_second)};
}

std::uint32_t randomize_seed(const time_of_day& t) noexcept {
    const auto cx = static_cast <std::uint32_t>(t.hour) << 8 | static_cast <std::uint32_t>(t.minute);
    const auto dx = static_cast <std::uint32_t>(t.second) << 8 | static_cast <std::uint32_t>(t.hundredths);
    return dx << 16 | cx;
}

} // namespace demoscene::turbo_pascal
