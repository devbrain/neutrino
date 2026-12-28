#include "copper_stretcher.hh"
#include "stretchers.hh"

#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/draw_text.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief EFFECT4 by Bas van Gaalen (Holland, 1994), "Stretcher!": a 102x32 logo, one of whose
 *        scanlines -- its last, or up to 14 above -- is copied down over the rows below, the
 *        row and the pull bouncing like an accordion.
 */
class effect4_stretcher final : public copper_stretcher {
public:
    effect4_stretcher();

private:
    void step(float, const neutrino::input_snapshot&) override {}
    void draw() override;
    [[nodiscard]] std::string status() const override { return "Mode: EFFECT4 Accordion"; }

    // Effect4 logo buffer (102 x 32)
    static constexpr int logo_w = 102;
    static constexpr int logo_h = 32;
    std::array<uint8_t, logo_w * logo_h> m_logo_pixels{};
};

effect4_stretcher::effect4_stretcher() {
    // Initialize logo for Accordion Stretcher (EFFECT4.PAS)
    std::fill(m_logo_pixels.begin(), m_logo_pixels.end(), 0);

    auto draw_logo_str = [this](std::string_view str, int px, int py, uint8_t color) {
        const auto text = neutrino::text_mask(str, font());
        for (int ty = 0; ty < text.height(); ++ty) {
            for (int tx = 0; tx < text.width(); ++tx) {
                const int x = px + tx;
                const int y = py + ty;
                if (text.get(tx, ty) && x >= 0 && x < logo_w && y >= 0 && y < logo_h) {
                    m_logo_pixels[y * logo_w + x] = color;
                }
            }
        }
    };

    // Draw retro badge onto m_logo_pixels
    // Border
    for (int x = 0; x < logo_w; ++x) {
        m_logo_pixels[0 * logo_w + x] = 255;
        m_logo_pixels[1 * logo_w + x] = 254;
        m_logo_pixels[(logo_h - 2) * logo_w + x] = 254;
        m_logo_pixels[(logo_h - 1) * logo_w + x] = 255;
    }
    for (int y = 0; y < logo_h; ++y) {
        m_logo_pixels[y * logo_w + 0] = 255;
        m_logo_pixels[y * logo_w + 1] = 254;
        m_logo_pixels[y * logo_w + (logo_w - 2)] = 254;
        m_logo_pixels[y * logo_w + (logo_w - 1)] = 255;
    }
    draw_logo_str("EFFECT NO. 4", 3, 5, 240);
    draw_logo_str("STRETCHER!", 11, 14, 250);
    draw_logo_str("BVG 1994", 19, 23, 230);
}

void effect4_stretcher::draw() {
    constexpr int h = screen_height;
    constexpr int start_x = 109;

    // Center the 102x32 logo horizontally, at y = 35..66
    constexpr int base_y = 35;
    for (int y = 0; y < logo_h; ++y) {
        for (int x = 0; x < logo_w; ++x) {
            const uint8_t col = m_logo_pixels[y * logo_w + x];
            if (col != 0) {
                canvas().draw_point(start_x + x, base_y + y, col);
            }
        }
    }

    // Dynamic accordion rubber-band scanline stretching (EFFECT4.PAS)
    // In EFFECT4.PAS: J ranges from 199 down to 150, stretching scanline J down to 199.
    const float bounce = 0.5f + 0.5f * std::sin(time() * 3.0f);
    const int stretch_j = static_cast<int>(base_y + logo_h - 1 - (bounce * 14.0f));
    const int target_bottom = static_cast<int>(130.0f + bounce * 55.0f);

    WITH_PIXELS(canvas(), pixels) {
        const auto source = pixels.row(stretch_j);
        for (int num = target_bottom; num >= stretch_j; --num) {
            if (num >= 0 && num < h) {
                const auto row = pixels.row(num);
                for (int x = 0; x < logo_w; ++x) {
                    const uint8_t col = source[static_cast<size_t>(start_x + x)];
                    if (col != 0) {
                        row[static_cast<size_t>(start_x + x)] = col;
                    }
                }
            }
        }
    }
}

} // namespace

std::unique_ptr <effect_base> make_effect4_stretcher() {
    return std::make_unique <effect4_stretcher>();
}

} // namespace demoscene
