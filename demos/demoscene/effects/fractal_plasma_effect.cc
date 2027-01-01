#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../screen/display.hh"
#include "../screen/retrace_clock.hh"

#include <neutrino/durations.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace demoscene {

namespace {

constexpr std::uint8_t empty = 0;            // a pixel no sample has reached yet, shown black
constexpr int band_top = 240;                // the plasma's values are 1 to band_top
constexpr int ramp_length = band_top / 3;    // each of a palette's three ramps
constexpr std::uint8_t frame_entry = 255;    // the square round the disc
constexpr int radius = 92;                   // the disc's, in pixels
constexpr int centre_x = screen_width / 2;
constexpr int centre_y = screen_height / 2;
constexpr int frame_half = radius + 3;       // the frame's half side
constexpr float ring_spacing = 0.5f;         // pixels between rings
constexpr int ring_count = static_cast <int>(static_cast <float>(radius) / ring_spacing);
constexpr int rings_per_step = 1;
constexpr int spoke_segments = 256;          // a spoke's samples, less one
// The angular gap halving stops at: the rim's samples under half a pixel apart
constexpr float min_angle = 0.5f / static_cast <float>(radius);
constexpr float roughness = 2.0f;            // a displacement's width per pixel of distance
constexpr float random_fade = 0.5f;          // values a pixel of distance takes off, random core
constexpr float quarter_turn = euler::constants <float>::half_pi;
constexpr float pixel_diagonal = euler::constants <float>::sqrt2;
constexpr int most_redraws = 16;             // draws of a radial value at most, while out of the band
constexpr std::uint64_t first_seed = 1995;

constexpr int spoke_steps = 21;              // steps the spokes show alone before the first ring
constexpr int rest_steps = 105;              // steps the grown plasma rests before the shows
constexpr int ticks_per_step = 2;            // palette ticks, each a shift of one entry
constexpr int glow_ticks = 210;              // fully lit between ignition and burn-out
constexpr int dark_ticks = 70;               // black after burn-out
constexpr int rotation_ticks = 2 * band_top; // two rounds of a rotation
// Each show's ticks: ignite and burn out, outward, inward, the wheel both ways
constexpr std::array <int, 4> show_ticks{2 * band_top + glow_ticks + dark_ticks, rotation_ticks,
                                         rotation_ticks, 2 * rotation_ticks};

/// The channel level of @p u from 0 to 1.
[[nodiscard]] std::uint8_t level(float u) noexcept {
    return static_cast <std::uint8_t>(euler::round(255.0f * euler::clamp(u, 0.0f, 1.0f)));
}

/// Entry @p entry (1 to band_top) of three ramps: black to red, red to yellow, yellow to white.
[[nodiscard]] neutrino::color fire_color(int entry) noexcept {
    const int segment = (entry - 1) / ramp_length;
    const float u = static_cast <float>((entry - 1) % ramp_length + 1) / static_cast <float>(ramp_length);
    switch (segment) {
        case 0: return {level(u), 0, 0};
        case 1: return {255, level(u), 0};
        default: return {255, 255, level(u)};
    }
}

/// Entry @p entry (1 to band_top) of a wheel that fades blue to red, red to green and green to
/// blue, so the last entry leads back into the first.
[[nodiscard]] neutrino::color wheel_color(int entry) noexcept {
    const int segment = (entry - 1) / ramp_length;
    const float u = static_cast <float>((entry - 1) % ramp_length) / static_cast <float>(ramp_length);
    switch (segment) {
        case 0: return {level(u), 0, level(1.0f - u)};
        case 1: return {level(1.0f - u), level(u), 0};
        default: return {0, level(1.0f - u), level(u)};
    }
}

/// @p entry moved round 1 to band_top by @p shift.
[[nodiscard]] int turned(int entry, int shift) noexcept {
    return 1 + cycle(entry - 1, band_top, shift);
}

/// @p v kept within the band.
[[nodiscard]] float to_band(float v) noexcept {
    return euler::clamp(v, 1.0f, static_cast <float>(band_top));
}

/// The field's index of the pixel at radius @p r and @p angle from the centre, y down, rounded.
[[nodiscard]] std::size_t pixel_at(float r, float angle) noexcept {
    const auto [sine, cosine] = euler::sincos(angle);
    const int x = centre_x + static_cast <int>(euler::round(r * cosine));
    const int y = centre_y + static_cast <int>(euler::round(r * sine));
    return static_cast <std::size_t>(y * screen_width + x);
}

/**
 * @brief A polar fractal plasma: a disc of fire grows from its centre ring by ring, then its
 *        palette plays shows on its own.
 *
 * The values are palette entries 1 to 240; 0 is an empty pixel. Four spokes along the axes come
 * first, each a midpoint displacement from the centre's value to its rim point's: a midpoint is
 * the mean of its ends ± s·d/2 - f·d, kept within 1 to 240, for its distance d from them in
 * pixels, roughness s = 2 and fade f. Then each step adds a ring, r rising by half a pixel up to
 * R = 92. Each quarter of a ring runs between the spokes' values at r and is halved while its gap
 * δ is above 0.5/R, so the rim's samples lie under half a pixel apart and leave no holes. A
 * midpoint at angle φ lands on the pixel round(c + r·(cos φ, sin φ)), y down. An empty pixel
 * takes w·a + (1 - w)·b, w uniform in [0.5, 0.75]: a is the mean of the two bracket values
 * ± s·h/2 - f·h, kept in the band, h = 2r·sin(δ/4) the chord to a bracket; b is the first filled
 * pixel inward along φ, √2 a step, ± s·k/2 for the k walked, drawn again while out of the band
 * (16 draws at most). A filled pixel keeps its value, which the halving carries on as a bracket.
 * The white-hot core starts at 240 with black rim points and no fade; the random core draws the
 * centre and the rim points, these lowered by f·R, with f = 0.5. Until the grown plasma has
 * rested 1.5 s the palette is three ramps of 80 entries, black to red to yellow to white; then
 * shows of 7 ms ticks, each a shift of one entry, run in turn: the ramp slides in from entry 240
 * down, so the core lights first, holds, and is swept black from 240 down; the ramp turns outward
 * two rounds, then inward two rounds; a wheel of blue, red and green turns two rounds each way.
 * P starts the next show; a plasma grown again keeps the show it had and starts it from its first
 * tick once grown and rested. A strip at the left edge shows the palette, and a square frames the
 * disc.
 *
 * The gallery's own, after an idea in Jason Trowbridge's CPlasma (1995).
 */
class fractal_plasma_effect final : public canvas_effect {
public:
    fractal_plasma_effect();

private:
    enum class show { ignite, outward, inward, wheel, count };
    enum class core { white_hot, random_seeds, count };

    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    /// Clears the field and draws the spokes from m_seed; the rings follow step by step.
    void regrow();
    /// One step of the 70 Hz clock: a pause, a ring or two palette ticks.
    void advance();
    [[nodiscard]] bool grown() const noexcept { return m_next_ring == ring_count; }
    [[nodiscard]] bool shows_running() const noexcept { return grown() && m_wait == 0; }

    /// The spoke's samples from @p first to @p last, its ends set, by midpoint displacement.
    void displace(std::array <float, spoke_segments + 1>& spoke, int first, int last);
    /// Spoke @p axis's value at radius @p r, between its samples.
    [[nodiscard]] float spoke_value(int axis, float r) const noexcept;
    void grow_ring(int ring);
    /// The arc of the ring at @p r from @p from (value @p from_value) to @p to (@p to_value),
    /// halved while its gap is above min_angle.
    void bisect(float r, float from, float from_value, float to, float to_value);
    /// The value of an empty pixel at @p r and @p angle, between brackets @p gap apart.
    [[nodiscard]] float blend(float r, float angle, float gap, float from_value, float to_value);
    /// The first filled pixel inward from @p r along @p angle, displaced.
    [[nodiscard]] float inner_value(float r, float angle);
    /// A uniform offset of @p width about 0.
    [[nodiscard]] float offset(float width);

    void apply_palette();
    [[nodiscard]] neutrino::color show_color(int entry) const noexcept;

    retrace_clock m_steps{70};
    neutrino::random_generator m_random{first_seed};
    std::uint64_t m_seed = first_seed;
    core m_core = core::white_hot;
    float m_fade = 0.0f;
    std::vector <std::uint8_t> m_field = std::vector <std::uint8_t>(screen_pixel_count, empty);
    std::array <std::array <float, spoke_segments + 1>, 4> m_spokes{}; // right, down, left, up
    int m_next_ring = 0;
    int m_wait = 0;                   // steps of a pause still to run
    show m_show = show::ignite;
    int m_tick = 0;                   // ticks into the show
};

fractal_plasma_effect::fractal_plasma_effect() {
    canvas().set_palette_color(empty, neutrino::colors::black);
    canvas().set_palette_color(frame_entry, neutrino::color(40, 150, 190));
    regrow();
}

void fractal_plasma_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        ++m_seed;
        regrow();
    }
    if (in.pressed(neutrino::key::c)) {
        m_core = cycle(m_core, core::count);
        regrow();
    }
    if (in.pressed(neutrino::key::r)) {
        regrow();
    }
    if (in.pressed(neutrino::key::p)) {
        m_show = cycle(m_show, show::count);
        m_tick = 0;
        if (grown()) {
            m_wait = 0;
        }
        apply_palette();
    }

    const int steps = m_steps.advance(neutrino::sim_duration(delta));
    for (int i = 0; i < steps; ++i) {
        advance();
    }
    if (steps > 0 && shows_running()) {
        apply_palette();
    }
}

void fractal_plasma_effect::advance() {
    if (m_wait > 0) {
        --m_wait;
    } else if (!grown()) {
        for (int i = 0; i < rings_per_step && !grown(); ++i) {
            grow_ring(m_next_ring++);
        }
        if (grown()) {
            m_wait = rest_steps;
        }
    } else {
        m_tick += ticks_per_step;
        if (m_tick >= show_ticks[static_cast <std::size_t>(m_show)]) {
            m_show = cycle(m_show, show::count);
            m_tick = 0;
        }
    }
}

void fractal_plasma_effect::regrow() {
    m_random.seed(m_seed);
    std::ranges::fill(m_field, empty);
    float centre = static_cast <float>(band_top);
    std::array <float, 4> rims{};
    if (m_core == core::white_hot) {
        m_fade = 0.0f;
    } else {
        m_fade = random_fade;
        centre = m_random.between(1.0f, static_cast <float>(band_top));
        for (float& rim : rims) {
            rim = to_band(m_random.between(1.0f, static_cast <float>(band_top)) - m_fade * radius);
        }
    }
    for (std::size_t axis = 0; axis < m_spokes.size(); ++axis) {
        auto& spoke = m_spokes[axis];
        spoke.front() = centre;
        spoke.back() = rims[axis];
        displace(spoke, 0, spoke_segments);
        const float angle = quarter_turn * static_cast <float>(axis);
        for (int i = 0; i <= spoke_segments; ++i) {
            const float r = static_cast <float>(i * radius) / static_cast <float>(spoke_segments);
            std::uint8_t& pixel = m_field[pixel_at(r, angle)];
            if (pixel == empty) {
                pixel = static_cast <std::uint8_t>(euler::round(spoke[static_cast <std::size_t>(i)]));
            }
        }
    }
    m_next_ring = 0;
    m_wait = spoke_steps;
    m_tick = 0;
    apply_palette();
}

void fractal_plasma_effect::displace(std::array <float, spoke_segments + 1>& spoke, int first, int last) {
    if (last - first < 2) {
        return;
    }
    const int mid = (first + last) / 2;
    const float distance = static_cast <float>((mid - first) * radius) / static_cast <float>(spoke_segments);
    const float mean = 0.5f * (spoke[static_cast <std::size_t>(first)] + spoke[static_cast <std::size_t>(last)]);
    spoke[static_cast <std::size_t>(mid)] = to_band(mean + offset(roughness * distance) - m_fade * distance);
    displace(spoke, first, mid);
    displace(spoke, mid, last);
}

float fractal_plasma_effect::spoke_value(int axis, float r) const noexcept {
    const auto& spoke = m_spokes[static_cast <std::size_t>(axis)];
    const float t = r / static_cast <float>(radius) * static_cast <float>(spoke_segments);
    const int i = euler::min(static_cast <int>(t), spoke_segments - 1);
    return euler::lerp(spoke[static_cast <std::size_t>(i)], spoke[static_cast <std::size_t>(i + 1)],
                       t - static_cast <float>(i));
}

void fractal_plasma_effect::grow_ring(int ring) {
    const float r = ring_spacing * static_cast <float>(ring + 1);
    for (int axis = 0; axis < 4; ++axis) {
        // The fourth quarter ends on the first spoke: 360° is 0°'s pixel
        bisect(r, quarter_turn * static_cast <float>(axis), spoke_value(axis, r),
               quarter_turn * static_cast <float>(axis + 1), spoke_value((axis + 1) % 4, r));
    }
}

void fractal_plasma_effect::bisect(float r, float from, float from_value, float to, float to_value) {
    const float gap = to - from;
    if (gap <= min_angle) {
        return;
    }
    const float mid = 0.5f * (from + to);
    std::uint8_t& pixel = m_field[pixel_at(r, mid)];
    if (pixel == empty) {
        pixel = static_cast <std::uint8_t>(blend(r, mid, gap, from_value, to_value));
    }
    const auto mid_value = static_cast <float>(pixel);
    bisect(r, from, from_value, mid, mid_value);
    bisect(r, mid, mid_value, to, to_value);
}

float fractal_plasma_effect::blend(float r, float angle, float gap, float from_value, float to_value) {
    const float chord = 2.0f * r * euler::sin(0.25f * gap);
    const float angular = to_band(0.5f * (from_value + to_value) + offset(roughness * chord) - m_fade * chord);
    const float radial = inner_value(r, angle);
    const float weight = m_random.between(0.5f, 0.75f);
    return to_band(euler::round(weight * angular + (1.0f - weight) * radial));
}

float fractal_plasma_effect::inner_value(float r, float angle) {
    float inner = r - pixel_diagonal;
    auto found = static_cast <float>(m_field[pixel_at(0.0f, 0.0f)]); // the centre, never empty
    while (inner > 0.0f) {
        const std::uint8_t pixel = m_field[pixel_at(inner, angle)];
        if (pixel != empty) {
            found = static_cast <float>(pixel);
            break;
        }
        inner -= pixel_diagonal;
    }
    const float walked = r - euler::max(inner, 0.0f);
    float value = found;
    for (int i = 0; i < most_redraws; ++i) {
        value = found + offset(roughness * walked);
        if (value >= 1.0f && value <= static_cast <float>(band_top)) {
            return value;
        }
    }
    return to_band(value);
}

float fractal_plasma_effect::offset(float width) {
    const float half = 0.5f * width;
    return m_random.between(-half, half);
}

void fractal_plasma_effect::apply_palette() {
    for (int entry = 1; entry <= band_top; ++entry) {
        canvas().set_palette_color(entry, shows_running() ? show_color(entry) : fire_color(entry));
    }
}

neutrino::color fractal_plasma_effect::show_color(int entry) const noexcept {
    int t = m_tick;
    switch (m_show) {
        case show::ignite: {
            // The ramp slides in from the top entry down, then a black front follows it
            if (t < band_top) {
                const int from = entry - band_top + t;
                return from >= 1 ? fire_color(from) : neutrino::colors::black;
            }
            t -= band_top;
            if (t < glow_ticks) {
                return fire_color(entry);
            }
            t -= glow_ticks;
            return t < band_top && entry <= band_top - t ? fire_color(entry) : neutrino::colors::black;
        }
        case show::outward: return fire_color(turned(entry, t));
        case show::inward: return fire_color(turned(entry, -t));
        case show::wheel: return wheel_color(turned(entry, t < rotation_ticks ? t : rotation_ticks - t));
        case show::count: break;
    }
    return fire_color(entry);
}

void fractal_plasma_effect::draw() {
    WITH_PIXELS(canvas(), px) {
        copy_rows(px, m_field);
    }
    canvas().draw_rect(centre_x - frame_half, centre_y - frame_half, centre_x + frame_half, centre_y + frame_half,
                       frame_entry);
    for (int y = 0; y < screen_height; ++y) {
        canvas().draw_point(0, y, static_cast <std::uint8_t>(band_top - y * (band_top - 1) / (screen_height - 1)));
    }
}

const registration card{{
    .number = 64,
    .name = "Fractal Plasma",
    .summary = "A fire plasma growing ring by ring",
    .original_file = "the gallery's own, after CPlasma (1995)",
    .author = "the gallery, after Jason Trowbridge",
    .math_formula = "v = w·(mean ± s·h/2 - f·h) + (1 - w)·(v_in ± s·k/2), h = 2r·sin(δ/4), w = 0.5 to 0.75, "
                    "(x, y) = round(c + r·(cos φ, sin φ))",
    .description = "A fire-coloured polar plasma grows from its centre ring by ring, each quarter arc halved with "
                   "fractal noise, then its palette ignites, burns out, flows out and in and turns a hue wheel.",
    .controls_hint = "Space: New Plasma | P: Palette Show | C: Core | R: Regrow",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <fractal_plasma_effect>();
    }}};

} // namespace

} // namespace demoscene
