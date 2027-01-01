#include "palette_fades.hh"
#include "../../pictures/gfx_fx2_pictures.hh"
#include "../../runtime/pascal_program.hh"

#include <cstddef>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief Palette fades and cycling: the picture's pixels stay, and only the DAC's 256 colours
 *        move, a step a retrace.
 *
 * A fade takes 64 retraces; at step k each colour component is c·k/64 coming up from black,
 * c + (63 - c)·k/64 going to white, or c₁ + (c₀ - c₁)·k/64 between two palettes. Cycling turns
 * the palette round by one entry a retrace, so a scale of colours flows over the picture.
 * BOTS.PCX, drawn while every colour is black, fades up to its colours, then to a scale of blues
 * (entry i at (i/16, i/8, i/4)), which cycles until a key; then it fades to white, back through
 * the picture's colours, and down to black, a second or two apart, and starts again.
 *
 * Port notes: PALTEST by Bas van Gaalen, on the routines of his palette unit, u_pal. The
 * picture's palette is its file's bytes over 4, as Bas's PCX loader read it. Enter is the key.
 */
class fade_and_cycle final : public pascal_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "fade: c·k / 64, k = 1..64; to white: c + (63 - c)·k / 64; between: c₁ + (c₀ - c₁)·k / 64";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "PALTEST: BOTS.PCX faded up, to a blue scale cycled until Enter, to white, back and down.";
    }

private:
    retrace_task run() override;

    palette m_picture = to_dac_colors(bots_picture().palette);
};

retrace_task fade_and_cycle::run() {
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

std::unique_ptr <effect_base> make_fade_and_cycle() {
    return std::make_unique <fade_and_cycle>();
}

} // namespace demoscene
