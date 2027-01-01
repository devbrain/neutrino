#pragma once

// The time a ported program's frame happens at, in the one form the screen's base gives it,
// and each family's own time made from it as its framework made it.

#include <cstdint>

namespace demoscene {

/// A frame of a display: the frames shown before it, and the display's frames a second.
struct frame_time {
    std::uint64_t frames = 0;               ///< before this one: 0 for the first
    int per_second = 70;

    constexpr bool operator==(const frame_time&) const noexcept = default;
};

/// RETRO's deltatime: the seconds since the frame before, 1/60 on its 60 Hz display; 0 for the
/// first, as the library's clock starts at its first reading.
[[nodiscard]] constexpr double seconds_since_last_frame(const frame_time& t) noexcept {
    return t.frames == 0 ? 0.0 : 1.0 / static_cast <double>(t.per_second);
}

/// oldskewlish's GetTime(): the milliseconds from the first frame to this one, truncated.
[[nodiscard]] constexpr std::uint32_t milliseconds_since_start(const frame_time& t) noexcept {
    return static_cast <std::uint32_t>(t.frames * 1000 / static_cast <std::uint64_t>(t.per_second));
}

/// The oldskewlish x framework's time step: the milliseconds since the frame before, as its main
/// loop measures them; 0 for the first.
[[nodiscard]] constexpr float milliseconds_since_last_frame(const frame_time& t) noexcept {
    return t.frames == 0 ? 0.0f : 1000.0f / static_cast <float>(t.per_second);
}

} // namespace demoscene
