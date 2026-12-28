// An oldschool demo intro on a 256-colour screen: a plasma, copper bars and a sine scroller.
//
// The screen holds palette entries, not colours, and the palette can change every frame.
// The DOS and Amiga demos built their effects on that, and so does this one:
//   - the plasma is drawn once; turning its entries round each frame makes it flow;
//   - each row of the top and bottom strips is an entry of its own, so recolouring those
//     entries moves the copper bars without drawing a pixel;
//   - only the scroller is drawn every frame: its band of the plasma is put back, then the
//     letters go on top.
// The screen fades in from black at the start, and out again on Escape.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string_view>
#include <utility>

#include <neutrino/simplex/entry_point.hh>
#include <neutrino/simplex/application.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/palette_builder.hh>

using namespace neutrino;

namespace {
    constexpr int screen_w = 320;
    constexpr int screen_h = 200;

    // How the 256 palette entries are shared out.
    constexpr int letters_first = 1; // 1-7: the scroller's letters
    constexpr int white = 8; // 8: the strips' text
    constexpr int copper_first = 16; // 16-63: one entry for each row of the two strips
    constexpr int plasma_first = 64; // 64-255: the plasma, turned round every frame
    constexpr int plasma_last = 255;
    constexpr int plasma_colours = plasma_last - plasma_first + 1;

    constexpr int strip_h = 24; // the copper strips at the top and the bottom
    constexpr int letter = 16; // the 8x8 font at scale 2
    constexpr int wave_middle = 100; // the line the scroller waves about
    constexpr int wave_height = 28;
    // The rows the scroller can reach, shadow included: put back from the plasma every frame.
    constexpr int band_top = wave_middle - letter / 2 - wave_height;
    constexpr int band_bottom = wave_middle + letter / 2 + wave_height + 2;

    constexpr float scroll_speed = 90.0f; // pixels a second
    constexpr float cycle_speed = 60.0f; // plasma entries a second
    constexpr float fade_seconds = 1.0f;
    constexpr float tau = 2.0f * std::numbers::pi_v <float>;

    constexpr std::string_view message =
        "HELLO FROM NEUTRINO SIMPLEX!   320 X 200 PIXELS, 256 COLOURS AND A PALETTE THAT CHANGES "
        "EVERY FRAME...   THE PLASMA WAS DRAWN ONCE: TURNING ITS PALETTE MAKES IT FLOW.   THE "
        "COPPER BARS NEVER DRAW A PIXEL.   ONLY THIS SCROLLER'S BAND IS DRAWN AGAIN EACH FRAME.   "
        "GREETINGS TO EVERY DEMOSCENER WHO EVER WAITED FOR THE VERTICAL RETRACE!   ";

    // The palette the program starts with, as a DOS demo loaded its own. The copper entries
    // start black: on_update() gives them their colours.
    palette make_palette() {
        palette_builder b(256);
        b.set(letters_first, std::array <color, 7>{
                  {
                      {255, 90, 90, 255},
                      {255, 180, 70, 255},
                      {255, 245, 90, 255},
                      {110, 255, 120, 255},
                      {100, 235, 255, 255},
                      {140, 160, 255, 255},
                      {245, 130, 255, 255}
                  }
              });
        b.set(white, colors::white);
        // The plasma: dark, cool colours that end where they start, so turning them round
        // shows no seam, and the bright letters stand out on them.
        for (int i = 0; i < plasma_colours; ++i) {
            const float a = tau * static_cast <float>(i) / static_cast <float>(plasma_colours);
            const auto channel = [a](float phase, float low, float high) {
                const float wave = 0.5f + 0.5f * std::sin(a + phase);
                return static_cast <std::uint8_t>(std::lround(low + (high - low) * wave));
            };
            b.set(plasma_first + i, color{
                      channel(0.0f, 20.0f, 150.0f), channel(tau / 3.0f, 10.0f, 100.0f),
                      channel(2.0f * tau / 3.0f, 60.0f, 190.0f), 255
                  });
        }
        return std::move(b).build();
    }

    // The plasma's entry at (x, y): four sine waves added, their sum running through the
    // gradient twice.
    std::uint8_t plasma_entry(int x, int y) {
        const auto fx = static_cast <float>(x);
        const auto fy = static_cast <float>(y);
        const float v = std::sin(fx / 16.0f) + std::sin(fy / 8.0f) + std::sin((fx + fy) / 16.0f)
                        + std::sin(std::hypot(fx - 160.0f, fy - 100.0f) / 8.0f);
        const auto i = static_cast <int>((v + 4.0f) / 4.0f * static_cast <float>(plasma_colours));
        return static_cast <std::uint8_t>(plasma_first + i % plasma_colours);
    }

    // Rows @p top to @p bottom (exclusive) of the plasma, as a picture made with the screen's
    // palette: drawn, it keeps its palette entries, so it flows with the palette as the screen
    // does.
    image plasma_picture(const palette& pal, int top, int bottom) {
        indexed_image_builder b({screen_w, bottom - top}, pal);
        for (int y = top; y < bottom; ++y) {
            auto row = b.row(y - top);
            for (int x = 0; x < screen_w; ++x) {
                row[static_cast <std::size_t>(x)] = plasma_entry(x, y);
            }
        }
        return std::move(b).build();
    }

    // The colour of row @p row of a copper strip at time @p t: three bars bobbing up and down,
    // each lit brightest at its middle row, their light added where they cross.
    color copper_colour(int row, float t) {
        static constexpr std::array <color, 3> bars{{{255, 60, 40, 255}, {60, 230, 80, 255}, {70, 110, 255, 255}}};
        float r = 0.0f;
        float g = 0.0f;
        float b = 0.0f;
        for (std::size_t k = 0; k < bars.size(); ++k) {
            const float middle = (strip_h - 1) / 2.0f
                                 + std::sin(t + static_cast <float>(k) * tau / 3.0f) * (strip_h / 2.0f - 2.0f);
            const float light = std::max(0.0f, 1.0f - std::abs(static_cast <float>(row) - middle) / 3.5f);
            r += light * bars[k].r;
            g += light * bars[k].g;
            b += light * bars[k].b;
        }
        const auto channel = [](float v) { return static_cast <std::uint8_t>(std::min(255.0f, v)); };
        return {channel(r), channel(g), channel(b), 255};
    }

    class intro : public simplex::application {
        public:
            intro() {
                set_palette(m_palette);
            }

            bool on_create() override {
                // Black until the first frames fade the palette in.
                fade_palette(colors::black, 255);

                // The plasma, once; and its band under the scroller, to put back every frame.
                draw_image(0, strip_h, plasma_picture(m_palette, strip_h, screen_h - strip_h));
                m_band = plasma_picture(m_palette, band_top, band_bottom);

                // The strips: each row in an entry of its own, which on_update() recolours.
                for (int row = 0; row < strip_h; ++row) {
                    draw_line(0, row, screen_w - 1, row, copper_first + row);
                    draw_line(0, screen_h - strip_h + row, screen_w - 1, screen_h - strip_h + row,
                              copper_first + strip_h + row);
                }
                // Text on the strips, in an entry the bars never change.
                draw_centred("NEUTRINO * SIMPLEX", (strip_h - 8) / 2);
                draw_centred("PRESS ESC TO LEAVE", screen_h - strip_h + (strip_h - 8) / 2);
                return true;
            }

            bool on_update(float dt, const input_snapshot& input) override {
                m_time += dt;
                if (input.key(key::escape).pressed && m_leaving < 0.0f) {
                    m_leaving = 0.0f;
                }
                if (!fade(dt)) {
                    return false;
                }

                // The plasma flows: its colours move along its entries, the pixels stay.
                m_cycle += dt * cycle_speed;
                const int steps = static_cast <int>(m_cycle);
                cycle_palette(plasma_first, plasma_last, steps);
                m_cycle -= static_cast <float>(steps);

                // The copper bars move: each strip's rows get their colours for this moment.
                for (int row = 0; row < strip_h; ++row) {
                    set_palette_color(copper_first + row, copper_colour(row, m_time * 2.0f));
                    set_palette_color(copper_first + strip_h + row, copper_colour(row, -m_time * 1.7f + 1.0f));
                }

                draw_scroller();
                return true;
            }

        private:
            // In from black over the first second; out after Escape, and then the end.
            bool fade(float dt) {
                float shown = std::min(m_time / fade_seconds, 1.0f);
                if (m_leaving >= 0.0f) {
                    m_leaving += dt;
                    if (m_leaving >= fade_seconds) {
                        return false;
                    }
                    shown = std::min(shown, 1.0f - m_leaving / fade_seconds);
                }
                fade_palette(colors::black, static_cast <std::uint8_t>(std::lround((1.0f - shown) * 255.0f)));
                return true;
            }

            void draw_scroller() {
                // The pixels persist, so last frame's letters are still there: put the plasma
                // back under them first.
                draw_image(0, band_top, m_band);
                // The message enters on the right, and starts again once it has left on the left.
                const float length = static_cast <float>(message.size()) * letter + screen_w;
                const float offset = std::fmod(m_time * scroll_speed, length);
                for (std::size_t i = 0; i < message.size(); ++i) {
                    const auto x = static_cast <int>(static_cast <float>(screen_w) - offset)
                                   + static_cast <int>(i) * letter;
                    if (x <= -letter || x >= screen_w || message[i] == ' ') {
                        continue;
                    }
                    // Each letter rides the wave where it is now.
                    const float wave = std::sin(static_cast <float>(x) * 0.035f + m_time * 3.0f);
                    const int y = wave_middle - letter / 2 + static_cast <int>(std::lround(wave * wave_height));
                    const std::string_view one = message.substr(i, 1);
                    draw_text(x + 2, y + 2, one, 0, 2); // the shadow, in black
                    draw_text(x, y, one, letters_first + static_cast <int>(i % 7), 2);
                }
            }

            void draw_centred(std::string_view text, int y) {
                const int x = (screen_w - static_cast <int>(text.size()) * 8) / 2;
                draw_text(x + 1, y + 1, text, 0);
                draw_text(x, y, text, white);
            }

            palette m_palette = make_palette();
            image m_band;
            float m_time = 0.0f;
            float m_cycle = 0.0f;
            float m_leaving = -1.0f; // seconds since Escape; negative before it
    };
}

SIMPLEX_MAIN(intro, screen_w, screen_h, "Oldschool intro", 3.0f);
