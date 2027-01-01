#include "stretchers.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/pixels.hh"
#include "../../gallery/themes.hh"
#include "../../raster/scroll.hh"
#include "../../screen/display.hh"

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/core/types.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A scroll text stretched row by row by a table of steps, and wobbled up and down by a sine.
 *
 * The text scrolls up through a bitmap of 41 rows of 160 pixels: each time it moves a row, the
 * next row of the line's 8x8 glyphs comes in at the bottom, coloured 32 + ((character + pixel + i1)
 * and 63) from a 64-entry ramp, and i1 goes up by 1 and i2 down by 2. To draw it, a pen starts at
 * screen row 12 and each bitmap row y moves it down by s, diffsin[(y + i1 + i2) and 63] times the
 * stretch, rounded, and is drawn s + 1 rows tall there, down to row 179; a row whose s is 0 is left
 * out. As i1 and i2 move, the tall rows travel along the text. Each pixel of column x is moved down
 * by stab[(i2 + pen + x) and 255] times the wobble's amplitude, stab a sine of amplitude 20 over
 * 256 entries, and the 160 columns are doubled across the screen. Behind it are copper bars: each
 * row an entry of a dark ramp, from two sines of y moving in time.
 *
 * After: the gallery's own, after the idea of STRSCR.PAS (Bas van Gaalen); not a translation. The
 * second variant adds 6·sin(4t + 0.12x) to the wobble. W steps the wobble's amplitude through 1,
 * 2, 0 and 0.5, Up and Down change the stretch, Left and Right the scroll's speed, and B shows or
 * hides the copper bars; the settings are written along the bottom.
 */
class wobble_stretch_scroller final : public canvas_effect {
public:
    explicit wobble_stretch_scroller(bool harmonic);

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return m_harmonic ? "offset = diffsin[(y+i1+i2)&63]; y += stab[(i2+add+x)&255] + 6·sin(4t + 0.12x)"
                          : "offset = diffsin[(y+i1+i2)&63]; pos = (add + repy + stab[(i2+add+x)&255])·320";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return m_harmonic ? "The gallery's own harmonic STRSCR: the same stretcher with a second sine, moving in "
                            "time, added to its wobble."
                          : "The gallery's own STRSCR: a scroll text stretched row by row by a table of steps and "
                            "wobbled by a sine, over copper bars.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;
    // The copper bars: rows of the background ramp, two sines of y moving in time.
    void draw_backdrop();
    [[nodiscard]] std::string status() const;
    // Moves the bitmap up a row for each whole row the scroll covers in @p delta, the next text
    // row coming in below.
    void scroll_text(float delta);

    // STRSCR's table of steps
    static constexpr std::array <std::uint8_t, 64> row_steps = {
        0,0,0,1,0,1,1,2,1,2,2,3,2,3,3,4,3,4,4,5,
        4,5,5,4,5,4,4,3,4,3,3,2,3,2,2,1,2,1,1,0,
        1,0,0,0,0,1,2,2,3,3,3,4,4,4,4,3,3,3,2,2,1,0,0,0
    };
    std::array <std::int8_t, 256> m_wobble{};

    // The text's bitmap, 41 rows of 160 pixels, as STRSCR's
    static constexpr int bitmap_rows = 41;
    static constexpr int bitmap_cols = 160;
    static_assert(bitmap_cols * 2 <= screen_width, "a doubled column fits the screen");
    std::array <std::array <std::uint8_t, bitmap_cols>, bitmap_rows> m_bitmap{};

    bool m_harmonic;
    float m_wobble_scale = 1.0f;
    float m_stretch = 1.0f;
    float m_scroll_speed = 30.0f;

    // i1 and i2, STRSCR's indices
    int m_stretch_phase = 0;
    int m_wobble_phase = 40;
    int m_message_line = 0;
    float m_subpixel_scroll = 0.0f;

    // Text scroll messages, and each one's pixels (1x)
    std::vector <std::string> m_messages;
    std::vector <neutrino::bitmask> m_message_masks;

    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);    // the CGA's 8x8
    bool m_show_backdrop = true;
};

wobble_stretch_scroller::wobble_stretch_scroller(bool harmonic)
    : m_harmonic(harmonic) {
    set_palette_gradient(canvas(), {
        // 1..31: the copper bars' dark navy, begun at entry 0, which the black backdrop takes
        {0, {0, 0, 0}}, {31, {40, 20, 80}},
        // 32..95: the text's 64 colours, dark blue to orange, white and cyan
        {32, {0, 0, 30}}, {52, {245, 58, 1}}, {53, {255, 62, 2}}, {73, {255, 250, 194}}, {74, {253, 255, 255}},
        {95, {128, 255, 255}},
    });

    // 0: black
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));

    // 96..191: cyan to magenta
    set_palette_curve(canvas(), 96, 191, [](float t) {
        return neutrino::color(
            static_cast <std::uint8_t>(std::lround(euler::sin(t * euler::constants <float>::pi) * 255.0f)),
            static_cast <std::uint8_t>(std::lround((1.0f - t) * 230.0f)),
            static_cast <std::uint8_t>(std::lround(100.0f + t * 155.0f)));
    });

    // 192..255: black to gold
    set_palette_gradient(canvas(),
                         {{192, {0, 0, 0}}, {247, {253, 210, 140}}, {248, {255, 213, 142}}, {255, {255, 240, 160}}});

    // The wobble's sine: stab[i] = round(sin(pi*i/128) * 20)
    for (int i = 0; i < 256; ++i) {
        const float a = euler::constants <float>::pi * static_cast <float>(i) / 128.0f;
        m_wobble[i] = static_cast <std::int8_t>(euler::round(euler::sin(a) * 20.0f));
    }

    m_messages = {
        "  NEUTRINO DEMOS   ",
        " EFFECT 40 OF 58   ",
        "  STRETCH & WOBBLE ",
        " BY BAS VAN GAALEN ",
        "  HOLLAND - 1994   ",
        " PORTED TO C++20   ",
        " VGA MODE 13H DEMO ",
        " ACCORDION EFFECT4 ",
        " GREETINGS TO ALL  ",
        " OLD-SKOOL SCENERS ",
        " FUTURE CREW * TRSI",
        " FARBRAUSCH * KEFRE",
        " RAZOR 1911 * CNCD ",
        " BAS'S DEMO ARCHIVE",
        " EULER MATH ENGINE ",
        " PURE RETRO NOSTALG",
        "  ENJOY THE VIBES  "
    };

    for (const auto& msg : m_messages) {
        m_message_masks.push_back(neutrino::text_mask(msg, m_font));
    }
}

void wobble_stretch_scroller::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::b)) {
        m_show_backdrop = !m_show_backdrop;
    }
    // The wobble cycles 1 -> 2 -> 0 -> 0.5 -> 1
    if (in.pressed(neutrino::key::w)) {
        if (m_wobble_scale < 0.25f) m_wobble_scale = 0.5f;
        else if (m_wobble_scale < 0.6f) m_wobble_scale = 1.0f;
        else if (m_wobble_scale < 1.4f) m_wobble_scale = 2.0f;
        else m_wobble_scale = 0.0f;
    }

    m_stretch = euler::clamp(
        m_stretch + 1.2f * delta * held_axis(in, neutrino::key::down, neutrino::key::up), 0.2f, 2.5f);

    m_scroll_speed = euler::clamp(
        m_scroll_speed + 25.0f * delta * held_axis(in, neutrino::key::left, neutrino::key::right), 10.0f, 120.0f);

    scroll_text(delta);
}

void wobble_stretch_scroller::scroll_text(float delta) {
    m_subpixel_scroll += m_scroll_speed * delta;

    while (m_subpixel_scroll >= 1.0f) {
        m_subpixel_scroll -= 1.0f;

        // The bitmap up a row: move(bitmap[1,0], bitmap[0,0], sizeof(bitmap)-160)
        scroll_left(m_bitmap, 1);
        m_bitmap[bitmap_rows - 1].fill(0);

        // The line's next row of pixels onto the bottom row, 8 per character; past the line's end
        // get() is false
        const auto& line = m_message_masks[m_message_line];
        const int glyph_row = m_stretch_phase & 7;

        for (int bx = 0; bx < bitmap_cols; ++bx) {
            if (line.get(bx, glyph_row)) {
                const int char_index = bx / 8;
                const int i = bx % 8;
                // STRSCR's colour: 32 + (x + i + idx1) and $3f, x the character and i its pixel
                const std::uint8_t color = static_cast <std::uint8_t>(32 + ((char_index + i + m_stretch_phase) & 0x3f));
                m_bitmap[bitmap_rows - 1][bx] = color;
            }
        }

        ++m_stretch_phase;
        m_wobble_phase = (m_wobble_phase - 2) & 0xff;

        // The next line after a glyph's 8 rows
        if ((m_stretch_phase % 8) == 0) {
            m_message_line = cycle(m_message_line, m_messages.size());
        }
    }
}

void wobble_stretch_scroller::draw_backdrop() {
    constexpr int h = screen_height;

    WITH_PIXELS(canvas(), pixels) {
        fill_rows(pixels, 0, h, [this](int y) {
            const float fy = static_cast <float>(y);
            const float copper1 = euler::sin(fy * 0.04f + time() * 2.0f);
            const float copper2 = euler::cos(fy * 0.07f - time() * 1.5f);
            const float val = 0.5f + 0.5f * (copper1 * 0.6f + copper2 * 0.4f);

            return static_cast <std::uint8_t>(1 + static_cast <int>(val * 28.0f));
        });
    }
}

void wobble_stretch_scroller::draw() {
    if (m_show_backdrop) {
        draw_backdrop();
    } else {
        canvas().clear(0);
    }

    constexpr int h = screen_height;

    // The rows stretched from row 12, each pixel moved by the wobble
    WITH_PIXELS(canvas(), pixels) {
        const auto row_step = [this](int y) {
            const int offset = row_steps[(y + m_stretch_phase + m_wobble_phase) & 0x3f];
            return static_cast <int>(euler::round(static_cast <float>(offset) * m_stretch));
        };
        stretch_rows(bitmap_rows, 12, row_step, [&](int y, int add, int offset) {
            int repy = 0;
            while (repy <= offset && (add + repy) < (h - 20)) {
                const int cur_y = add + repy;

                for (int x = 0; x < bitmap_cols; ++x) {
                    const std::uint8_t color = m_bitmap[y][x];
                    if (color == 0) continue;

                    int wobble = m_wobble[(m_wobble_phase + add + x) & 0xff];
                    if (m_harmonic) {
                        wobble += static_cast <int>(euler::sin(time() * 4.0f + static_cast <float>(x) * 0.12f) * 6.0f);
                    }
                    const int pos_y = cur_y + static_cast <int>(static_cast <float>(wobble) * m_wobble_scale);

                    if (pos_y >= 0 && pos_y < h) {
                        // Each column doubled across: 160 to 320 pixels
                        const auto px = static_cast <std::size_t>(x * 2);
                        const auto row = pixels.row(pos_y);
                        row[px] = color;
                        row[px + 1] = color;
                    }
                }
                ++repy;
            }
        });
    }

    canvas().draw_text(4, 188, status(), 255);
}

std::string wobble_stretch_scroller::status() const {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Mode: %s | Stretch: %3.1fx | Wobble: %3.1fx",
                  m_harmonic ? "Harmonic Wobble" : "STRSCR Wobble", m_stretch, m_wobble_scale);
    return buf;
}

} // namespace

std::unique_ptr <effect_base> make_wobble_stretch_scroller() {
    return std::make_unique <wobble_stretch_scroller>(false);
}

std::unique_ptr <effect_base> make_harmonic_wobble_stretch_scroller() {
    return std::make_unique <wobble_stretch_scroller>(true);
}

} // namespace demoscene
