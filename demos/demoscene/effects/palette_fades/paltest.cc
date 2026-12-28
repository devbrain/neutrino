#include "palette_fades.hh"
#include "../../bas_pictures.hh"
#include "../../bas_program.hh"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief PALTEST by Bas van Gaalen: the routines of his palette unit, u_pal, shown on BOTS.PCX.
 *
 * The picture fades up from black to its colours, waits a second or two, fades to a scale of
 * blues -- entry i at (i/16, i/8, i/4) -- waits, and turns that scale round by an entry a
 * retrace until a key (Enter); then it fades to white, waits, fades back through the picture's
 * colours, and down to black, where the program ends and starts again. The picture's palette is
 * its file's bytes over 4, as Bas's PCX loader read it.
 */
class paltest final : public bas_program {
public:
    paltest();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "fade: c·k / 64, k = 1..64; to white: c + (63 - c)·k / 64; between: c₁ + (c₀ - c₁)·k / 64";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PALTEST: BOTS.PCX faded up, to a blue scale cycled until Enter, to white, back and down.";
    }

private:
    retrace_task run() override;

    pal_type m_picture{};
};

paltest::paltest() {
    const indexed_picture& bots = bots_picture();
    for (std::size_t i = 0; i < m_picture.size(); ++i) {
        const neutrino::color& c = bots.palette[i];
        m_picture[i] = {static_cast <std::uint8_t>(c.r >> 2), static_cast <std::uint8_t>(c.g >> 2),
                        static_cast <std::uint8_t>(c.b >> 2)};
    }
}

retrace_task paltest::run() {
    pal_type pal = m_picture;
    const pal_type pal2 = pal;                          // the original palette
    setvideo();
    clearpal();
    displaypic(0, 0, bots_picture().pixels, 320, 200);  // in black
    co_await fadeup(pal);
    co_await waitkey(1);
    for (std::size_t i = 0; i < pal.size(); ++i) {      // a blue scale
        pal[i] = {static_cast <std::uint8_t>(i >> 4), static_cast <std::uint8_t>(i >> 3),
                  static_cast <std::uint8_t>(i >> 2)};
    }
    co_await fadepal(pal);
    co_await waitkey(1);
    do {
        co_await vretrace();
        cyclepal(0, 255, -1);
    } while (!keypressed());
    clearkeybuf();
    co_await fademax();
    co_await waitkey(1);
    co_await fadepal(pal2);
    co_await fadedown();
}

} // namespace

std::unique_ptr <effect_base> make_paltest() {
    return std::make_unique <paltest>();
}

} // namespace demoscene
