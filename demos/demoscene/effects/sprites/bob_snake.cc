#include "sprites.hh"
#include "../../oldskewlish_gfx.hh"
#include "../../oldskewlish_program.hh"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <numbers>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief bobs by Pierre-Jean Turpeau (oldskewlish): a snake of shaded 32x32 bobs on the sum of
 *        two sines in x and two in y, two on the 52nd frame and one more each frame after, until
 *        1025 and 1024 alternate, drawn opaque over a teal background; R starts the count again
 *        with new steps.
 *
 * The sample's Space is the card's here, so R starts again.
 */
class bob_snake final : public oldskewlish_program {
public:
    bob_snake();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "bob k at (sx(a·n + 57k) + sx(22n + 38k), sy(b·n + 29k) + sy(38n + 43k)), s(i) = c + c·sin(2πi/4096)";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "bobs: a snake of shaded bobs on two sines in each axis, one more each frame up to about 1024.";
    }

private:
    static constexpr int nmax = 4096;
    static constexpr int w4 = width / 4 - 8;
    static constexpr int h4 = height / 4 - 8;

    void frame() override;
    void init_bobs();

    oldskewlish_gfx::image m_ball = oldskewlish_gfx::quadratic_sprite(32, 32, 128, 3, 3);
    std::array <int, nmax> m_sine_x{};
    std::array <int, nmax> m_sine_y{};
    int m_var = 0;
    int m_count = 1;
    int m_x1inc = 0;
    int m_y1inc = 0;
};

bob_snake::bob_snake() {
    set_color(0, 0x008e8e);
    const auto colors = oldskewlish_gfx::lighting_gradient(1, 128, {0.3f, 0.1f, 0.1f}, {1.f, 0, 0},
                                                           {1.f, 0.9f, 0.9f}, 10);
    for (std::size_t i = 0; i < colors.size(); ++i) {
        set_color(static_cast <int>(1 + i), colors[i]);
    }
    // ConfigureIntSineLUT: bias + amplitude·sin, the angle in double, the result truncated
    for (int i = 0; i < nmax; ++i) {
        const double s = std::sin(static_cast <float>(i) * (2 * std::numbers::pi) / static_cast <float>(nmax));
        m_sine_x[static_cast <std::size_t>(i)] = static_cast <int>(w4 + w4 * s);
        m_sine_y[static_cast <std::size_t>(i)] = static_cast <int>(h4 + h4 * s);
    }
    init_bobs();
}

void bob_snake::init_bobs() {
    m_x1inc = int_random(16, 32);
    m_y1inc = int_random(16, 32);
    m_count = 1;
}

void bob_snake::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::r)) {
        init_bobs();
    }
    oldskewlish_program::update(dt, in);
}

void bob_snake::frame() {
    const auto video = backbuffer();
    std::memset(video.data(), 0, video.size());
    // a wait before the first bob
    if (m_var++ > 50) {
        if (m_count++ > 1024) {
            m_count = 1024;
        }
        int x1 = m_var * m_x1inc;
        int y1 = m_var * m_y1inc;
        int x2 = m_var * 22;
        int y2 = m_var * 38;
        for (int i = 0; i < m_count; ++i) {
            const auto at = [](int n) { return static_cast <std::size_t>(n % nmax); };
            const int sx = m_sine_x[at(x1)] + m_sine_x[at(x2)];
            const int sy = m_sine_y[at(y1)] + m_sine_y[at(y2)];
            oldskewlish_gfx::draw_sprite(video, m_ball, sx, sy);
            x1 += 57;
            y1 += 29;
            y2 += 43;
            x2 += 38;
        }
    } else {
        m_count = 1;
    }
}

} // namespace

std::unique_ptr <effect_base> make_bob_snake() {
    return std::make_unique <bob_snake>();
}

} // namespace demoscene
