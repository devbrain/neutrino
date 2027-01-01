#include "stars.hh"
#include "../../raster/lines.hh"
#include "../../raster/pixel_passes.hh"
#include "../../runtime/glibc_random.hh"
#include "../../screen/palette.hh"
#include "../../screen/screen_effect.hh"

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point3.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief A starfield with trails: stars flying at the viewer, each drawn as a line from where it
 *        was a frame before, over a screen dimmed, blurred or cleared each frame.
 *
 * 500 stars start at random x and y and at depths from 520 to 1040, the focal length 130. Each
 * frame a star moves its speed nearer, and one that reaches the viewer goes 520 back; it is
 * projected as 130·(x, y) / z from the centre and, once within 520, drawn as a line from there to
 * where it was the frame before, in a grey of 256 - 256·z / 520, white near and black far. The
 * speed starts at 2 and grows by 0.0005 a millisecond for the first five seconds. Before the stars
 * the screen is dimmed to 0.7, so the lines leave fading trails, or blurred, each pixel the mean
 * of its four neighbours less one, or cleared; T moves to the next of the three.
 *
 * Port notes: starfld by Pierre-Jean Turpeau (oldskewlish). A line is drawn only where both its
 * ends are on the screen. T past the third way leaves a frame unclear before the first, as the
 * sample's switch does. T is the sample's Space, which is the card's here.
 */
class trail_stars final : public screen_effect {
    static constexpr int width = mode_13h_framework.size.width;
    static constexpr int height = mode_13h_framework.size.height;

public:
    trail_stars();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "(x, y) = 130·(X, Y) / z, z ← z - v, v += 0.0005·Δt for 5 s; c = 256 - 256·z / 520";
    }
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    struct star {
        euler::point2i screen;              // from the middle
        euler::point3f position;            // in space
        float z_speed = 0;
        float perspective = 0;
        euler::point2i previous;            // on the screen, the frame before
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
    std::uint32_t m_previous_milliseconds = 0;
};

trail_stars::trail_stars()
    : screen_effect(mode_13h_framework, frame_start::keep) {
    screen().set_palette(grey_palette());
    for (star& s : m_stars) {
        init_star(s);
    }
    m_stars[0].position.x = 1;
    m_stars[0].position.y = 1;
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
    s.position.x = random_between(m_random, static_cast <float>(-width / 2), static_cast <float>(width / 2));
    s.position.y = random_between(m_random, static_cast <float>(-height / 2), static_cast <float>(height / 2));
    s.position.z = random_between(m_random, far_length, far_length * 2);
    s.z_speed = 2;
    s.perspective = focal_length / s.position.z;
    s.screen.x = static_cast <int>(s.position.x * s.perspective);
    s.screen.y = static_cast <int>(s.position.y * s.perspective);
}

void trail_stars::move_star(star& s) {
    s.position.z -= s.z_speed;
    if (s.position.z <= 0) {
        s.position.z += far_length;
        s.perspective = focal_length / s.position.z;
        s.screen.x = static_cast <int>(s.position.x * s.perspective);
        s.screen.y = static_cast <int>(s.position.y * s.perspective);
    }
    s.perspective = focal_length / s.position.z;
    s.previous = s.screen;
    s.screen.x = static_cast <int>(s.position.x * s.perspective);
    s.screen.y = static_cast <int>(s.position.y * s.perspective);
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
    for (const auto p : bresenham_line_pixels({x1, y1}, {x2, y2})) {
        video[static_cast <std::size_t>(p.y() * width + p.x())] = color;
    }
}

void trail_stars::frame() {
    const std::uint32_t elapsed = milliseconds_since_start(time()) - m_start;
    const std::uint32_t milliseconds = milliseconds_since_start(time()) - m_previous_milliseconds;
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
        if (s.position.z <= far_length) {
            // the colour's float kept to its low byte, as the conversion to u8 kept it on x86
            const float c = 256 - color_scale * s.position.z;
            draw_line(s.screen.x + width / 2, s.screen.y + height / 2,
                      s.previous.x + width / 2, s.previous.y + height / 2,
                      static_cast <std::uint8_t>(static_cast <int>(c)));
        }
    }
    if (elapsed < 5000) {
        for (star& s : m_stars) {
            s.z_speed += static_cast <float>(milliseconds) * 0.0005f;
        }
    }
    m_previous_milliseconds = milliseconds_since_start(time());
}

} // namespace

std::unique_ptr <effect_base> make_trail_stars() {
    return std::make_unique <trail_stars>();
}

} // namespace demoscene
