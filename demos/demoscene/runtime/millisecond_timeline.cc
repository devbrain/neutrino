#include "millisecond_timeline.hh"

#include <cstdint>
#include <optional>
#include <stdexcept>

namespace demoscene {

void millisecond_timeline::update(std::uint32_t system_time) noexcept {
    if (m_start == -1) {
        m_start = static_cast <std::int32_t>(system_time - static_cast <std::uint32_t>(m_shift));
    }
    m_previous = m_now;
    m_now = static_cast <std::int32_t>(system_time - static_cast <std::uint32_t>(m_start));
}

bool millisecond_timeline::reached(std::uint32_t at) const noexcept {
    return static_cast <std::uint32_t>(m_previous) < at && static_cast <std::uint32_t>(m_now) >= at;
}

std::optional <float> millisecond_timeline::progress(std::uint32_t start, std::uint32_t duration) const {
    if (duration == 0) {
        throw std::invalid_argument("millisecond_timeline: a span of 0 milliseconds");
    }
    const auto elapsed = static_cast <std::int32_t>(static_cast <std::uint32_t>(m_now) - start);
    if (elapsed < 0 || static_cast <std::uint32_t>(elapsed) > duration) {
        return std::nullopt;
    }
    return static_cast <float>(elapsed) / static_cast <float>(duration);
}

void millisecond_timeline::jump(std::int32_t to, std::int32_t at) noexcept {
    if (m_now >= at) {
        m_start = -1;
        m_shift = to;
    }
}

} // namespace demoscene
