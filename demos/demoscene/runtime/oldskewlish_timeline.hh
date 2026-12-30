#pragma once

#include <cstdint>
#include <optional>

namespace demoscene {

/**
 * The timeline of Pierre-Jean Turpeau's oldskewlish framework (x86/timeline.h): the milliseconds
 * since it started, which a jump sets back.
 *
 * Each frame calls update() first, then asks it what the time is for, in the order the sample
 * did.
 */
class oldskewlish_timeline {
public:
    /// UpdateTimelineTime: the time @p system_time milliseconds of the program give. The first
    /// update, and the first after a jump, is at the timeline's start: time 0, or the time the
    /// jump went back to.
    void update(std::uint32_t system_time) noexcept;
    /// The time, in milliseconds.
    [[nodiscard]] std::int32_t now() const noexcept { return m_now; }
    /// ExecuteActionOnTime's test: whether the last update took the time from before @p at to
    /// @p at or past it, both read as unsigned.
    [[nodiscard]] bool reached(std::uint32_t at) const noexcept;
    /// How far the time is into the @p duration milliseconds from @p start: 0 to 1, and none
    /// before @p start or past its end. @throws std::invalid_argument for a @p duration of 0.
    [[nodiscard]] std::optional <float> progress(std::uint32_t start, std::uint32_t duration) const;
    /// JumpTimelineTo(@p to, @p at): once the time is @p at or past it, the next update starts
    /// the timeline again at @p to.
    void jump(std::int32_t to, std::int32_t at) noexcept;

private:
    std::int32_t m_start = -1;              // -1 for a start still to come
    std::int32_t m_shift = 0;               // the time the next start is at
    std::int32_t m_now = 0;
    std::int32_t m_previous = 0;
};

} // namespace demoscene
