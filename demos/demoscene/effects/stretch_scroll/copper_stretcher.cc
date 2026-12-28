#include "copper_stretcher.hh"

#include <neutrino/video/image/bitmask.hh>
#include <neutrino/video/text/draw_text.hh>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <numbers>

namespace demoscene {

copper_stretcher::copper_stretcher() {
    // 0: Deep space black
    m_canvas.set_palette_color(0, neutrino::color(0, 0, 0));

    // 1..31: Background copper / dark navy
    for (int i = 1; i < 32; ++i) {
        const float t = static_cast<float>(i) / 31.0f;
        const uint8_t r = static_cast<uint8_t>(t * 40.0f);
        const uint8_t g = static_cast<uint8_t>(t * 20.0f);
        const uint8_t b = static_cast<uint8_t>(t * 80.0f);
        m_canvas.set_palette_color(static_cast<uint8_t>(i), neutrino::color(r, g, b));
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
        m_canvas.set_palette_color(static_cast<uint8_t>(32 + i), neutrino::color(r, g, b));
    }

    // 96..191: Cyan to Magenta Neon Gradient (96 colors)
    for (int i = 0; i < 96; ++i) {
        const float t = static_cast<float>(i) / 95.0f;
        const uint8_t r = static_cast<uint8_t>(std::sin(t * std::numbers::pi_v<float>) * 255.0f);
        const uint8_t g = static_cast<uint8_t>((1.0f - t) * 230.0f);
        const uint8_t b = static_cast<uint8_t>(100.0f + t * 155.0f);
        m_canvas.set_palette_color(static_cast<uint8_t>(96 + i), neutrino::color(r, g, b));
    }

    // 192..255: Metallic Chrome & Gold Ramp (64 colors)
    for (int i = 0; i < 64; ++i) {
        const float t = static_cast<float>(i) / 63.0f;
        const uint8_t r = static_cast<uint8_t>(std::min(255.0f, t * 290.0f));
        const uint8_t g = static_cast<uint8_t>(std::min(255.0f, t * 240.0f));
        const uint8_t b = static_cast<uint8_t>(t * 160.0f);
        m_canvas.set_palette_color(static_cast<uint8_t>(192 + i), neutrino::color(r, g, b));
    }
}

void copper_stretcher::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    const float delta = std::chrono::duration<float>(dt).count();
    m_time += delta;
    if (in.pressed(neutrino::key::b)) {
        m_show_backdrop = !m_show_backdrop;
    }
    step(delta, in);
}

void copper_stretcher::draw_backdrop() {
    constexpr int w = screen_width;
    constexpr int h = screen_height;

    WITH_PIXELS(m_canvas, pixels) {
        for (int y = 0; y < h; ++y) {
            const float fy = static_cast<float>(y);
            const float copper1 = std::sin(fy * 0.04f + m_time * 2.0f);
            const float copper2 = std::cos(fy * 0.07f - m_time * 1.5f);
            const float val = 0.5f + 0.5f * (copper1 * 0.6f + copper2 * 0.4f);

            const uint8_t bg_col = static_cast<uint8_t>(1 + static_cast<int>(val * 28.0f));
            std::memset(pixels.row(y).data(), bg_col, w);
        }
    }
}

void copper_stretcher::render(const neutrino::rect& viewport) {
    if (m_show_backdrop) {
        draw_backdrop();
    } else {
        m_canvas.clear(0);
    }
    draw();

    const auto text = neutrino::text_mask(status(), m_font);
    for (int y = 0; y < text.height(); ++y) {
        for (int x = 0; x < text.width(); ++x) {
            if (text.get(x, y)) {
                m_canvas.draw_point(4 + x, 188 + y, 255);
            }
        }
    }

    m_canvas.present(viewport);
}

} // namespace demoscene
