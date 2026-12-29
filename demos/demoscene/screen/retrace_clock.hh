#pragma once

#include <neutrino/durations.hh>

#include <algorithm>

namespace demoscene {

/**
 * @brief A display's vertical retraces, for an effect whose program did its work once a retrace:
 *        the VGA's 70 a second in mode 13h, Mode X and the text modes, or another display's.
 *
 * advance() tells how many retraces a frame brings; the fraction of one waits for the next frame,
 * and a long frame catches up 8 at most.
 */
class retrace_clock {
public:
    /// The VGA's retraces a second in mode 13h, Mode X and the text modes.
    static constexpr int vga_per_second = 70;

    /// The retraces of a display that shows @p per_second frames a second.
    explicit retrace_clock(int per_second = vga_per_second) noexcept : m_per_second(per_second) {}

    /// The display's retraces a second.
    [[nodiscard]] int per_second() const noexcept { return m_per_second; }

    /// The retraces @p dt brings.
    [[nodiscard]] int advance(neutrino::sim_duration dt) noexcept {
        m_owed = std::min(m_owed + static_cast <double>(dt.count()) * m_per_second, most_owed);
        int retraces = 0;
        while (m_owed >= 1.0) {
            m_owed -= 1.0;
            ++retraces;
        }
        return retraces;
    }

private:
    static constexpr double most_owed = 8.0;
    int m_per_second;
    double m_owed = 0.0;
};

} // namespace demoscene
