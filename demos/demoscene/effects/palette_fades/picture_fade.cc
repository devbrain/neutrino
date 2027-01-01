#include "palette_fades.hh"
#include "../../pictures/gfx_fx2_pictures.hh"
#include "../../raster/draw_picture.hh"
#include "../../screen/screen_effect.hh"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A fade in and out: the palette scaled from black up to the picture's colours and back
 *        down, while the picture stays.
 *
 * Each frame the picture is copied to the screen. After 30 frames of black each colour
 * component is set to c·step/500, the step moving on 200 a second, so the fade takes 2.5 s;
 * after 60 frames held it falls the same way, c·(500 - step)/500, and after 30 frames of black
 * it starts again.
 *
 * Port notes: fade by Johan Gardhage (retro-demoeffects). The program's picture is of unknown
 * origin, so the port fades Bas van Gaalen's BOTS.PCX, centred on the 320x240 screen with 20
 * black rows above and below.
 */
class picture_fade final : public screen_effect {
    static constexpr int width = window_320x240.size.width;
    static constexpr int height = window_320x240.size.height;

public:
    picture_fade();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "in: c·step / 500, out: c·(500 - step) / 500, step += 200·dt";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "fade: Gardhage's fade in and out over 500 steps, on Bas's BOTS.PCX.";
    }

private:
    static constexpr int fade_in_steps = 500;
    static constexpr int fade_out_steps = 500;
    static constexpr int top = 20;                      // rows above the picture

    void frame() override;
    bool fade_in(int steps, int step);
    bool fade_out(int steps, int step);

    std::vector <std::uint8_t> m_image = std::vector <std::uint8_t>(static_cast <std::size_t>(width * height), 0);
    bool m_fading_in = true;
    int m_delay = 30;
    double m_step = 0;
};

picture_fade::picture_fade()
    : screen_effect(window_320x240, frame_start::clear) {
    draw_picture(m_image, width, 0, top, bots_picture());
}

bool picture_fade::fade_in(int steps, int step) {
    if (step >= steps) {
        return true;
    }
    for (int i = 0; i < 256; ++i) {
        const neutrino::color& c = bots_picture().palette[static_cast <std::size_t>(i)];
        const auto part = [&](std::uint8_t v) {
            return static_cast <std::uint8_t>(static_cast <float>(v) / static_cast <float>(steps) *
                                              static_cast <float>(step));
        };
        screen().set_palette_color(i, neutrino::color(part(c.r), part(c.g), part(c.b)));
    }
    return false;
}

bool picture_fade::fade_out(int steps, int step) {
    if (step >= steps) {
        return true;
    }
    for (int i = 0; i < 256; ++i) {
        const neutrino::color& c = bots_picture().palette[static_cast <std::size_t>(i)];
        const auto part = [&](std::uint8_t v) {
            return static_cast <std::uint8_t>(static_cast <float>(v) / static_cast <float>(steps) *
                                              static_cast <float>(steps - step));
        };
        screen().set_palette_color(i, neutrino::color(part(c.r), part(c.g), part(c.b)));
    }
    return false;
}

void picture_fade::frame() {
    const double seconds = seconds_since_last_frame(time());
    std::ranges::copy(m_image, screen().pixels().begin());
    if (m_fading_in && m_delay == 0) {
        if (fade_in(fade_in_steps, static_cast <int>(m_step))) {
            m_fading_in = false;
            m_step = 0;
            m_delay = 60;
        } else {
            m_step += seconds * 200;
        }
    }
    if (!m_fading_in && m_delay == 0) {
        if (fade_out(fade_out_steps, static_cast <int>(m_step))) {
            m_fading_in = true;
            m_step = 0;
            m_delay = 30;
        } else {
            m_step += seconds * 200;
        }
    }
    if (m_delay != 0) {
        --m_delay;
    }
}

} // namespace

std::unique_ptr <effect_base> make_picture_fade() {
    return std::make_unique <picture_fade>();
}

} // namespace demoscene
