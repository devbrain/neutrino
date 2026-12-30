#include "palette_fades.hh"
#include "../../pictures/bas_pictures.hh"
#include "../../runtime/bas_program.hh"

#include <cstddef>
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
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "fade: c·k / 64, k = 1..64; to white: c + (63 - c)·k / 64; between: c₁ + (c₀ - c₁)·k / 64";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PALTEST: BOTS.PCX faded up, to a blue scale cycled until Enter, to white, back and down.";
    }

private:
    retrace_task run() override;

    palette m_picture = dac_palette(bots_picture().palette);
};

retrace_task paltest::run() {
    palette pal = m_picture;
    const palette original = pal;
    set_mode_13h();
    clear_palette();
    draw_image(0, 0, bots_picture());                   // in black
    co_await fade_in(pal);
    co_await wait_key(1);
    for (std::size_t i = 0; i < pal.size(); ++i) {      // a blue scale
        const auto v = static_cast <int>(i);
        pal[i] = dac_color(v >> 4, v >> 3, v >> 2);
    }
    co_await fade_to(pal);
    co_await wait_key(1);
    do {
        co_await wait_retrace();
        cycle_palette(0, 255, -1);
    } while (!key_pressed());
    clear_keys();
    co_await fade_to_white();
    co_await wait_key(1);
    co_await fade_to(original);
    co_await fade_out();
}

} // namespace

std::unique_ptr <effect_base> make_paltest() {
    return std::make_unique <paltest>();
}

} // namespace demoscene
