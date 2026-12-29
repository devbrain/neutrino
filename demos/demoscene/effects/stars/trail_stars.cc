#include "stars.hh"
#include "../../raster/lines.hh"
#include "../../raster/pixel_passes.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief starfld by Pierre-Jean Turpeau (oldskewlish): 500 stars flying at the viewer, each
 *        drawn as a line from where it was a frame before, white near and black far, gathering
 *        speed for the first five seconds; T moves between the sample's three ways of clearing:
 *        the screen dimmed to 0.7 each frame, blurred, or cleared.
 *
 * A star's line is drawn only where both its ends are on the screen. T past the third way
 * leaves a frame unclear before the first, as the sample's switch does. The sample's Space is
 * the card's here, so T moves to the next way.
 */
class trail_stars final : public screen_effect {
    static constexpr int width = oldskewlish_x86.size.width;
    static constexpr int height = oldskewlish_x86.size.height;

public:
    trail_stars();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x, y) = 130·(X, Y) / z, z ← z - v, v += 0.0005·Δt for 5 s; c = 256 - 256·z / 520";
    }
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    struct star {
        int x = 0, y = 0;                   // on the screen, from the middle
        float px = 0, py = 0, pz = 0;       // in space
        float z_speed = 0;
        float proj = 0;
        int prev_x = 0, prev_y = 0;
    };

    static constexpr int count = 500;
    // a field of view of 90°: the mean of the screen's half width and half height
    static constexpr float focal_length = (width / 2 + height / 2) / 2;
    static constexpr float far_length = focal_length * 4;
    static constexpr float color_scale = static_cast <float>(256) / far_length;

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void init_star(star& s);
    static void move_star(star& s);
    void attenuate_screen();
    void blur_screen();
    void draw_line(int x1, int y1, int x2, int y2, std::uint8_t color);

    glibc_random m_random;
    std::array <star, count> m_stars{};
    int m_draw_type = 0;
    std::uint32_t m_start = 0;
    std::uint32_t m_prev = 0;
};

trail_stars::trail_stars()
    : screen_effect(oldskewlish_x86, frame_start::keep) {
    screen().set_palette(grey_palette());
    for (star& s : m_stars) {
        init_star(s);
    }
    m_stars[0].px = 1;
    m_stars[0].py = 1;
}

std::string_view trail_stars::description() const noexcept {
    switch (m_draw_type) {
        case 1: return "starfld: stars streaking at the viewer, their trails blurred away.";
        case 2: return "starfld: stars streaking at the viewer, the screen cleared each frame.";
        default: return "starfld: stars streaking at the viewer, their trails dimmed away.";
    }
}

void trail_stars::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::t)) {
        ++m_draw_type;
    }
}

void trail_stars::init_star(star& s) {
    s.px = oldskewlish_float_random(m_random, -width / 2, width / 2);
    s.py = oldskewlish_float_random(m_random, -height / 2, height / 2);
    s.pz = oldskewlish_float_random(m_random, far_length, far_length * 2);
    s.z_speed = 2;
    s.proj = focal_length / s.pz;
    s.x = static_cast <int>(s.px * s.proj);
    s.y = static_cast <int>(s.py * s.proj);
}

void trail_stars::move_star(star& s) {
    s.pz -= s.z_speed;
    if (s.pz <= 0) {
        s.pz += far_length;
        s.proj = focal_length / s.pz;
        s.x = static_cast <int>(s.px * s.proj);
        s.y = static_cast <int>(s.py * s.proj);
    }
    s.proj = focal_length / s.pz;
    s.prev_x = s.x;
    s.prev_y = s.y;
    s.x = static_cast <int>(s.px * s.proj);
    s.y = static_cast <int>(s.py * s.proj);
}

void trail_stars::attenuate_screen() {
    static constexpr index_table seven_tenths = attenuate_table(7, 10);
    remap_indices(screen().pixels(), seven_tenths);
}

void trail_stars::blur_screen() {
    const auto video = screen().pixels();
    std::memset(video.data(), 0, width);
    std::memset(video.data() + (height - 1) * width, 0, width);
    // in place, so each pixel sees its left and upper neighbours already blurred; a row's
    // first pixel's left is the last of the row above
    mean4_in_place(video, width,
                   {.first_row = 1, .end_row = height - 1, .first_column = 0, .end_column = width,
                    .taps = {-1, -width, width, 1}},
                   less_one);
}

void trail_stars::draw_line(int x1, int y1, int x2, int y2, std::uint8_t color) {
    // DrawLineNotClipped: only a line with both ends on the screen, by DrawLine's Bresenham
    if (!(x1 >= 0 && x1 < width && x2 >= 0 && x2 < width && y1 >= 0 && y1 < height && y2 >= 0 && y2 < height)) {
        return;
    }
    const auto video = screen().pixels();
    for (const auto p : zingl_line_pixels({x1, y1}, {x2, y2})) {
        video[static_cast <std::size_t>(p.y() * width + p.x())] = color;
    }
}

void trail_stars::frame() {
    const std::uint32_t elapsed = oldskewlish_milliseconds(time()) - m_start;
    const std::uint32_t dt = oldskewlish_milliseconds(time()) - m_prev;
    switch (m_draw_type) {
        case 0: attenuate_screen(); break;
        case 1: blur_screen(); break;
        case 2: std::memset(screen().pixels().data(), 0, screen().pixels().size()); break;
        default: m_draw_type = 0;
    }
    for (star& s : m_stars) {
        move_star(s);
    }
    for (const star& s : m_stars) {
        if (s.pz <= far_length) {
            // the colour's float kept to its low byte, as the conversion to u8 kept it on x86
            const float c = 256 - color_scale * s.pz;
            draw_line(s.x + width / 2, s.y + height / 2, s.prev_x + width / 2, s.prev_y + height / 2,
                      static_cast <std::uint8_t>(static_cast <int>(c)));
        }
    }
    if (elapsed < 5000) {
        for (star& s : m_stars) {
            s.z_speed += static_cast <float>(dt) * 0.0005f;
        }
    }
    m_prev = oldskewlish_milliseconds(time());
}

} // namespace

std::unique_ptr <effect_base> make_trail_stars() {
    return std::make_unique <trail_stars>();
}

} // namespace demoscene
