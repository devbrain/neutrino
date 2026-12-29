#include "plasmas.hh"
#include "table_plasma.hh"
#include "../../retrace_clock.hh"

#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <string_view>
#include <algorithm>

namespace demoscene {

namespace {

/**
 * @brief PLASMAT by Bas van Gaalen: the table plasma in Mode Q, the VGA chained at 256x256, its
 *        cells 2x2 pixels in 128 rows from row 70, under a palette of three sines.
 *
 * The 256x256 screen fills the display, as the mode's timing spreads it. The palette's sines are
 * the program's Reals', which fall a hair short of 1 and -1 at their peaks. The program ran until
 * a key; Enter ends it, and it starts again.
 */
class mode_q_plasma final : public effect_base {
public:
    mode_q_plasma();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "c(x, y) = stab1[(x + stab1[y + i]) mod 256] + stab2[(y + stab2[j]) mod 256], i -= 2, j += 1";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PLASMAT: the table plasma in Mode Q, 256x256, under a palette of three sines.";
    }

private:
    static constexpr int size = 256;

    // the probe's tables, as the program builds them
    struct tables : table_plasma {
        using table_plasma::stab1;
        using table_plasma::stab2;
    };

    void start();
    void plasma();

    std::array <std::uint8_t, size * size> m_memory{};
    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create({size, size});
    retrace_clock m_clock;
    std::uint8_t m_i1 = 0;
    std::uint8_t m_j1 = 0;
};

mode_q_plasma::mode_q_plasma() {
    for (int x = 0; x < 256; ++x) {
        const double a = x * std::numbers::pi;
        // Turbo Pascal's software sine and cosine stop a hair short of 1 and -1, so 31 times one at
        // a peak truncates to 30
        const auto component = [](double v) {
            const int t = std::abs(v) == 1.0 ? (v > 0 ? 30 : -30) : static_cast <int>(std::trunc(31 * v));
            return static_cast <std::uint8_t>(32 + t);
        };
        m_canvas.set_palette_color(x, neutrino::from_vga6(component(std::sin(a / 128)),
                                                          component(std::sin(a * 2 / 128)),
                                                          component(std::cos(a * 3 / 128))));
    }
    start();
}

void mode_q_plasma::start() {
    m_memory.fill(0);
    m_i1 = 0;
    m_j1 = 0;
}

void mode_q_plasma::plasma() {
    const auto& stab1 = tables::stab1;
    const auto& stab2 = tables::stab2;
    m_i1 = static_cast <std::uint8_t>(m_i1 + 254);
    m_j1 = static_cast <std::uint8_t>(m_j1 + 1);
    std::size_t di = 70 * 256;
    std::uint8_t cl = 0;
    do {
        const std::uint8_t dl = stab1[static_cast <std::uint8_t>(cl + m_i1)];
        const std::uint8_t dh = stab2[m_j1];
        std::uint8_t ch = 0;
        do {
            const auto c = static_cast <std::uint8_t>(stab1[static_cast <std::uint8_t>(ch + dl)] +
                                                      stab2[static_cast <std::uint8_t>(cl + dh)]);
            for (const std::size_t at : {di, di + 1, di + 256, di + 257}) {
                m_memory[at] = c;
            }
            di += 2;
            ch = static_cast <std::uint8_t>(ch + 2);
        } while (ch != 0);
        di += 256;
        cl = static_cast <std::uint8_t>(cl + 4);
    } while (cl != 0);
}

void mode_q_plasma::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        plasma();
    }
    if (in.pressed(neutrino::key::return_key)) {
        start();
    }
}

void mode_q_plasma::render(const neutrino::rect& viewport) {
    WITH_PIXELS(m_canvas, px) {
        for (int y = 0; y < size; ++y) {
            const auto row = px.row(y);
            std::copy_n(m_memory.begin() + y * size, size, row.begin());
        }
    }
    m_canvas.present(viewport);
}

} // namespace

std::unique_ptr <effect_base> make_mode_q_plasma() {
    return std::make_unique <mode_q_plasma>();
}

} // namespace demoscene
