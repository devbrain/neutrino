#include "stretchers.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../raster/scroll.hh"
#include "../../screen/display.hh"

#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/with_blocks.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>
#include <memory>

namespace demoscene {

namespace {

/**
 * @brief The gallery's own, not a port, after STRSCR by Bas van Gaalen (Holland, 1994): a stretching, wobbling
 *        scanline scroller.
 *
 * - Non-linear scanline expansion from the differential sine table diffsin[64].
 * - A sine wobble stab[256] moving each column up and down.
 * - Scroll text rasterised a row at a time from the BIOS 8x8 font into a 160x41 bitmap,
 *   shown with its pixels doubled across the 320x200 canvas.
 *
 * The harmonic variant adds a second sine to the wobble. W steps the wobble's amplitude,
 * Up/Down the stretch, Left/Right the scroll speed. It draws over copper bars, which B switches
 * off and on, and writes its settings along the bottom.
 */
class strscr_stretcher final : public canvas_effect {
public:
    explicit strscr_stretcher(bool harmonic);

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return m_harmonic ? "offset = diffsin[(y+i1+i2)&63]; y += stab[(i2+add+x)&255] + 6·sin(4t + 0.12x)"
                          : "offset = diffsin[(y+i1+i2)&63]; pos = (add + repy + stab[(i2+add+x)&255])·320";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return m_harmonic ? "The gallery's own STRSCR: STRSCR's stretcher with a second sine, moving in time, added "
                            "to its wobble."
                          : "STRSCR: a scroll text stretched row by row by a differential sine table and wobbled "
                            "by a sine, over copper bars.";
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

    // Authentic tables from STRSCR.PAS
    static constexpr std::array<uint8_t, 64> s_diffsin = {
        0,0,0,1,0,1,1,2,1,2,2,3,2,3,3,4,3,4,4,5,
        4,5,5,4,5,4,4,3,4,3,3,2,3,2,2,1,2,1,1,0,
        1,0,0,0,0,1,2,2,3,3,3,4,4,4,4,3,3,3,2,2,1,0,0,0
    };
    std::array<int8_t, 256> m_stab{};

    // 41 rows x 160 columns bitmap buffer from STRSCR.PAS
    static constexpr int bitmap_rows = 41;
    static constexpr int bitmap_cols = 160;
    static_assert(bitmap_cols * 2 <= screen_width, "a doubled column fits the screen");
    std::array<std::array<uint8_t, bitmap_cols>, bitmap_rows> m_bitmap{};

    bool m_harmonic;
    float m_wobble_scale = 1.0f;
    float m_stretch_mult = 1.0f;
    float m_scroll_speed = 30.0f;

    // Animation indices from STRSCR.PAS
    int m_idx1 = 0;
    int m_idx2 = 40;
    int m_txt_line_idx = 0;
    float m_subpixel_scroll = 0.0f;

    // Text scroll messages, and each one's pixels (1x)
    std::vector<std::string> m_messages;
    std::vector<neutrino::bitmask> m_message_masks;

    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);    // the CGA's 8x8
    bool m_show_backdrop = true;
};

strscr_stretcher::strscr_stretcher(bool harmonic)
    : m_harmonic(harmonic) {
    // 0: Deep space black
    canvas().set_palette_color(0, neutrino::color(0, 0, 0));

    // 1..31: Background copper / dark navy
    for (int i = 1; i < 32; ++i) {
        const float t = static_cast<float>(i) / 31.0f;
        const uint8_t r = static_cast<uint8_t>(t * 40.0f);
        const uint8_t g = static_cast<uint8_t>(t * 20.0f);
        const uint8_t b = static_cast<uint8_t>(t * 80.0f);
        canvas().set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
    }

    // 32..95: STRSCR.PAS text color cycling gradient (64 colors)
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        uint8_t r, g, b;
        if (t < 0.33f) {
            const float k = t / 0.33f;
            r = static_cast<uint8_t>(255.0f * k);
            g = static_cast<uint8_t>(60.0f * k);
            b = static_cast<uint8_t>(30.0f * (1.0f - k));
        } else if (t < 0.66f) {
            const float k = (t - 0.33f) / 0.33f;
            r = 255;
            g = static_cast<uint8_t>(60.0f + 195.0f * k);
            b = static_cast<uint8_t>(200.0f * k);
        } else {
            const float k = (t - 0.66f) / 0.34f;
            r = static_cast<uint8_t>(255.0f * (1.0f - k * 0.5f));
            g = 255;
            b = 255;
        }
        canvas().set_palette_color(static_cast<uint8_t>(32 + i), neutrino::color(r, g, b));
    }

    // 96..191: Cyan to Magenta Neon Gradient (96 colors)
    for (int i = 0; i < 96; ++i) {
        const float t = static_cast<float>(i) / 95.0f;
        const uint8_t r = static_cast<uint8_t>(std::sin(t * std::numbers::pi_v<float>) * 255.0f);
        const uint8_t g = static_cast<uint8_t>((1.0f - t) * 230.0f);
        const uint8_t b = static_cast<uint8_t>(100.0f + t * 155.0f);
        canvas().set_palette_color(static_cast<uint8_t>(96 + i), neutrino::color(r, g, b));
    }

    // 192..255: Metallic Chrome & Gold Ramp (64 colors)
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        const uint8_t r = static_cast<uint8_t>(std::min(255.0f, t * 290.0f));
        const uint8_t g = static_cast<uint8_t>(std::min(255.0f, t * 240.0f));
        const uint8_t b = static_cast<uint8_t>(t * 160.0f);
        canvas().set_palette_color(static_cast<uint8_t>(192 + i), neutrino::color(r, g, b));
    }

    // Authentic STRSCR.PAS sine wobble table: stab[i] = round(sin(pi*i/128) * 20)
    for (int i = 0; i < 256; ++i) {
        const float a = std::numbers::pi_v<float> * static_cast<float>(i) / 128.0f;
        m_stab[i] = static_cast<int8_t>(std::round(std::sin(a) * 20.0f));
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

void strscr_stretcher::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::b)) {
        m_show_backdrop = !m_show_backdrop;
    }
    if (in.pressed(neutrino::key::w)) {
        if (m_wobble_scale < 0.6f) m_wobble_scale = 1.0f;
        else if (m_wobble_scale < 1.4f) m_wobble_scale = 2.0f;
        else if (m_wobble_scale < 2.5f) m_wobble_scale = 0.0f;
        else m_wobble_scale = 0.5f;
    }

    if (in.held(neutrino::key::up)) {
        m_stretch_mult = std::min(2.5f, m_stretch_mult + 1.2f * delta);
    }
    if (in.held(neutrino::key::down)) {
        m_stretch_mult = std::max(0.2f, m_stretch_mult - 1.2f * delta);
    }

    if (in.held(neutrino::key::left)) {
        m_scroll_speed = std::max(10.0f, m_scroll_speed - 25.0f * delta);
    }
    if (in.held(neutrino::key::right)) {
        m_scroll_speed = std::min(120.0f, m_scroll_speed + 25.0f * delta);
    }

    scroll_text(delta);
}

void strscr_stretcher::scroll_text(float delta) {
    m_subpixel_scroll += m_scroll_speed * delta;

    while (m_subpixel_scroll >= 1.0f) {
        m_subpixel_scroll -= 1.0f;

        // Shift bitmap buffer 1 row upwards: move(bitmap[1,0], bitmap[0,0], sizeof(bitmap)-160);
        scroll_left(m_bitmap, 1);
        m_bitmap[bitmap_rows - 1].fill(0);

        // Rasterize next scanline of characters onto the bottom row (m_bitmap[40]): one row of
        // the line's pixels, 8 per character; past the line's end get() is false.
        const auto& line = m_message_masks[m_txt_line_idx];
        const int glyph_row = m_idx1 & 7;

        for (int bx = 0; bx < bitmap_cols; ++bx) {
            if (line.get(bx, glyph_row)) {
                const int char_idx = bx / 8;
                const int i = bx % 8;
                // Authentic STRSCR.PAS color formula: 32 + (x + i + idx1) and $3f
                const uint8_t col = static_cast<uint8_t>(32 + ((char_idx + i + m_idx1) & 0x3f));
                m_bitmap[bitmap_rows - 1][bx] = col;
            }
        }

        ++m_idx1;
        m_idx2 = (m_idx2 - 2) & 0xff;

        // Advance to next text line after completing an 8-row glyph
        if ((m_idx1 % 8) == 0) {
            m_txt_line_idx = (m_txt_line_idx + 1) % m_messages.size();
        }
    }
}

void strscr_stretcher::draw_backdrop() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    WITH_PIXELS(canvas(), pixels) {
        for (int y = 0; y < h; ++y) {
            const float fy = static_cast<float>(y);
            const float copper1 = std::sin(fy * 0.04f + time() * 2.0f);
            const float copper2 = std::cos(fy * 0.07f - time() * 1.5f);
            const float val = 0.5f + 0.5f * (copper1 * 0.6f + copper2 * 0.4f);

            const uint8_t bg_col = static_cast<uint8_t>(1 + static_cast<int>(val * 28.0f));
            std::memset(pixels.row(y).data(), bg_col, w);
        }
    }
}

void strscr_stretcher::draw() {
    if (m_show_backdrop) {
        draw_backdrop();
    } else {
        canvas().clear(0);
    }

    constexpr int h = screen_height;

    // Authentic STRSCR.PAS scanline repetition and wobble algorithm, from the baseline row 12
    WITH_PIXELS(canvas(), pixels) {
        const auto row_step = [this](int y) {
            const int offset = s_diffsin[(y + m_idx1 + m_idx2) & 0x3f];
            return static_cast<int>(std::round(static_cast<float>(offset) * m_stretch_mult));
        };
        stretch_rows(bitmap_rows, 12, row_step, [&](int y, int add, int offset) {
            int repy = 0;
            while (repy <= offset && (add + repy) < (h - 20)) {
                const int cur_y = add + repy;

                for (int x = 0; x < bitmap_cols; ++x) {
                    const uint8_t col = m_bitmap[y][x];
                    if (col == 0) continue;

                    // Sine wobble lookup
                    int wobble = m_stab[(m_idx2 + add + x) & 0xff];
                    if (m_harmonic) {
                        wobble += static_cast<int>(std::sin(time() * 4.0f + static_cast<float>(x) * 0.12f) * 6.0f);
                    }
                    const int pos_y = cur_y + static_cast<int>(static_cast<float>(wobble) * m_wobble_scale);

                    if (pos_y >= 0 && pos_y < h) {
                        // Horizontal pixel doubling (160 columns -> 320 canvas pixels)
                        const auto px = static_cast<size_t>(x * 2);
                        const auto row = pixels.row(pos_y);
                        row[px] = col;
                        row[px + 1] = col;
                    }
                }
                ++repy;
            }
        });
    }

    const auto text = neutrino::text_mask(status(), m_font);
    for (int y = 0; y < text.height(); ++y) {
        for (int x = 0; x < text.width(); ++x) {
            if (text.get(x, y)) {
                canvas().draw_point(4 + x, 188 + y, 255);
            }
        }
    }
}

std::string strscr_stretcher::status() const {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "Mode: %s | Stretch: %3.1fx | Wobble: %3.1fx",
                  m_harmonic ? "Harmonic Wobble" : "STRSCR Wobble", m_stretch_mult, m_wobble_scale);
    return buf;
}

} // namespace

std::unique_ptr <effect_base> make_strscr_stretcher() {
    return std::make_unique <strscr_stretcher>(false);
}

std::unique_ptr <effect_base> make_harmonic_stretcher() {
    return std::make_unique <strscr_stretcher>(true);
}

} // namespace demoscene
