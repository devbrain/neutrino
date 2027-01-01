#include "sprites.hh"
#include "../../gallery/canvas_effect.hh"
#include "../../gallery/keys.hh"
#include "../../gallery/orbit.hh"
#include "../../gallery/pixels.hh"
#include "../../geometry/sine_table.hh"
#include "../../screen/display.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/coordinates/point2.hh>
#include <euler/math/basic.hh>
#include <euler/math/trigonometry.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Translucent sprites by palette bits: each sprite ORs its colour's bit into the screen,
 *        and the palette shows every mix of bits as the mix of their colours.
 *
 * An index's low three bits are a shade, 0 to 7, and bits 3, 4 and 5 are colours: in the first
 * colours entry shade | 8 is a red of 21 + 6·shade, shade | 16 a green, shade | 32 a blue,
 * shade | 8 | 16 a yellow, and so on to white for all three. Bit 7 is a grey backdrop: entries
 * 128 to 255 are those 128 below them at a third of their brightness, plus 14. Each frame the
 * backdrop is copied to the screen and the sprites, 8x8 balls of shades with one colour bit set,
 * are ORed into it, so the order they are drawn in does not matter: where sprites overlap their
 * colour bits combine, and over the backdrop they show through grey. The sprites move in one of
 * three formations: on sums of a sine and a cosine table, s₁(a) + s₂(b) - 30 across and 105 +
 * (s₂(a) - s₁(b))/2 down, a and b stepping by 1 and 2 an update; on ellipses of their own about
 * the centre, each 0.12 radians on from the one before; or spread across the screen on a wave.
 *
 * After: the gallery's own, after the idea of SPRITES2.PAS (Bas van Gaalen and David Dahl); not a
 * translation. F changes the formation, + and - the number of sprites, from 20 to 150, B the
 * backdrop (the right half grey under three lines of text, a checkerboard, or black), C the
 * colours, and R starts over.
 */
class multi_sprites final : public canvas_effect {
public:
    multi_sprites();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "P = P_bg | S_rgb; R|G=Yellow, R|B=Magenta, G|B=Cyan, R|G|B=White";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "The gallery's own SPRITES2: 100 translucent RGB sprites in moving formations, their colour bits "
               "ORed into the screen over a backdrop.";
    }

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void reset();
    void init_palette();
    void init_bobs();
    void init_background();
    void init_tables();

    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8); // the split screen's text

    using bob_template = std::array <std::uint8_t, 64>;
    std::array <bob_template, 3> m_bobs{};

    std::array <int, 256> m_wide_sine{};
    std::array <int, 256> m_narrow_cosine{};

    struct sprite_state {
        neutrino::point pos;
        std::uint8_t idx1;
        std::uint8_t idx2;
        std::uint8_t bob_type;
    };

    static constexpr std::size_t max_sprites = 150;
    std::vector <sprite_state> m_sprites;
    std::size_t m_active_sprites = 100;

    std::vector <std::uint8_t> m_background;

    int m_formation = 0;   // 0 = on the sine tables, 1 = on ellipses, 2 = on a wave
    int m_backdrop_mode = 0; // 0 = half grey under text, 1 = a checkerboard, 2 = black
    int m_palette_theme = 0; // 0 = red, green, blue, 1 = cyan, magenta, yellow, 2 = pink, aqua, purple
};

} // namespace

namespace {

constexpr std::array <std::uint8_t, 64> k_bob_template = {{
    0,0,0,7,6,0,0,0,
    0,7,7,3,3,5,4,0,
    0,7,3,3,3,3,3,0,
    7,3,3,3,3,3,3,2,
    6,3,3,3,3,3,3,1,
    0,5,3,3,3,3,1,0,
    0,4,3,3,3,1,1,0,
    0,0,0,2,1,0,0,0
}};

} // namespace

multi_sprites::multi_sprites()
    : m_background(screen_pixel_count, 0)
{
    init_tables();
    init_bobs();
    init_background();
    reset();
}

void multi_sprites::init_tables() {
    fill_sine_table(m_wide_sine, {.amplitude = 100, .offset = 100});
    fill_sine_table(m_narrow_cosine, {.amplitude = 50, .offset = 50, .shape = wave::cosine});
}

void multi_sprites::init_bobs() {
    constexpr std::array <std::uint8_t, 3> tbl = {8, 16, 32};
    for (std::size_t b = 0; b < 3; ++b) {
        for (std::size_t i = 0; i < 64; ++i) {
            const std::uint8_t val = k_bob_template[i];
            m_bobs[b][i] = (val > 0) ? (val | tbl[b]) : 0;
        }
    }
}

void multi_sprites::init_palette() {
    // 0: black
    canvas().set_palette_color(0, neutrino::from_vga6(0, 0, 0));

    struct rgb6 { std::uint8_t r, g, b; };
    std::array <rgb6, 256> pal6{};

    if (m_palette_theme == 0) { // red, green and blue
        for (int i = 0; i <= 7; ++i) {
            const std::uint8_t c = static_cast <std::uint8_t>(21 + i * 6); // 21..63

            pal6[i | 8] = {c, 0, 0};                 // Red
            pal6[i | 16] = {0, c, 0};                // Green
            pal6[i | 32] = {0, 0, c};                // Blue

            pal6[i | 8 | 16] = {c, c, 0};            // Red + Green = Yellow
            pal6[i | 8 | 32] = {c, 0, c};            // Red + Blue = Magenta
            pal6[i | 16 | 32] = {0, c, c};           // Green + Blue = Cyan
            pal6[i | 8 | 16 | 32] = {c, c, c};       // Red + Green + Blue = White
        }
    } else if (m_palette_theme == 1) { // cyan, magenta and yellow
        for (int i = 0; i <= 7; ++i) {
            const std::uint8_t c = static_cast <std::uint8_t>(18 + i * 6);
            pal6[i | 8] = {0, c, c};                 // Cyan
            pal6[i | 16] = {c, 0, c};                // Magenta
            pal6[i | 32] = {c, c, 0};                // Yellow

            pal6[i | 8 | 16] = {c, c, static_cast <std::uint8_t>(c / 2)};
            pal6[i | 8 | 32] = {static_cast <std::uint8_t>(c / 2), c, c};
            pal6[i | 16 | 32] = {c, static_cast <std::uint8_t>(c / 2), c};
            pal6[i | 8 | 16 | 32] = {c, c, c};
        }
    } else { // pink, aqua and purple
        for (int i = 0; i <= 7; ++i) {
            const std::uint8_t c = static_cast <std::uint8_t>(20 + i * 6);
            pal6[i | 8] = {c, 0, static_cast <std::uint8_t>(c / 2)};     // pink
            pal6[i | 16] = {0, c, static_cast <std::uint8_t>(c * 3 / 4)};// aqua
            pal6[i | 32] = {static_cast <std::uint8_t>(c / 2), 0, c};    // purple

            pal6[i | 8 | 16] = {static_cast <std::uint8_t>(c / 2), c, c};
            pal6[i | 8 | 32] = {c, static_cast <std::uint8_t>(c / 3), c};
            pal6[i | 16 | 32] = {0, c, c};
            pal6[i | 8 | 16 | 32] = {c, c, c};
        }
    }

    // Bit 7, the backdrop: each colour below at a third, over a grey
    for (int i = 128; i < 256; ++i) {
        pal6[i].r = static_cast <std::uint8_t>((pal6[i - 128].r / 3) + 14);
        pal6[i].g = static_cast <std::uint8_t>((pal6[i - 128].g / 3) + 14);
        pal6[i].b = static_cast <std::uint8_t>((pal6[i - 128].b / 3) + 14);
    }

    for (int i = 0; i < 256; ++i) {
        canvas().set_palette_color(static_cast <std::uint8_t>(i), neutrino::from_vga6(pal6[i].r, pal6[i].g, pal6[i].b));
    }

    // 255: the backdrop's text, white
    canvas().set_palette_color(255, neutrino::from_vga6(63, 63, 63));
}

void multi_sprites::init_background() {
    std::fill(m_background.begin(), m_background.end(), 0);

    if (m_backdrop_mode == 0) { // the right half grey, under three lines of text
        for (int y = 0; y < 200; ++y) {
            for (int x = 160; x < 320; ++x) {
                m_background[y * 320 + x] = 128;
            }
        }

        auto write_text = [this](std::string_view txt, int px, int py, std::uint8_t col) {
            const auto text = neutrino::text_mask(txt, m_font);
            for (int y = 0; y < text.height(); ++y) {
                for (int x = 0; x < text.width(); ++x) {
                    const int tx = px + x;
                    const int ty = py + y;
                    if (text.get(x, y) && tx >= 0 && tx < 320 && ty >= 0 && ty < 200) {
                        m_background[ty * 320 + tx] = col;
                    }
                }
            }
        };

        write_text("Apparently", 175, 80, 255);
        write_text("this is", 185, 100, 255);
        write_text("possible", 182, 120, 255);
    } else if (m_backdrop_mode == 1) { // a checkerboard of grey
        shade_pixels(pixel_rows(m_background, screen_width), [](int x, int y) -> std::optional <std::uint8_t> {
            if (checker(x, y, 32, 25)) {
                return std::uint8_t{128};
            }
            return std::nullopt;
        });
    }
}

void multi_sprites::reset() {
    init_palette();
    init_background();

    m_sprites.resize(max_sprites);
    for (std::size_t i = 0; i < max_sprites; ++i) {
        m_sprites[i] = sprite_state{
            .pos = {0, 0},
            .idx1 = static_cast <std::uint8_t>((20 + i * 3) & 255),
            .idx2 = static_cast <std::uint8_t>((50 - i * 5) & 255),
            .bob_type = static_cast <std::uint8_t>(i % 3)
        };
    }
    m_active_sprites = 100;
}

void multi_sprites::step(float, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::f)) {
        m_formation = cycle(m_formation, 3);
    }

    if (in.pressed(neutrino::key::b)) {
        m_backdrop_mode = cycle(m_backdrop_mode, 3);
        init_background();
    }

    if (in.pressed(neutrino::key::c)) {
        m_palette_theme = cycle(m_palette_theme, 3);
        init_palette();
    }

    if (in.pressed(neutrino::key::r)) {
        reset();
    }

    if (in.pressed(neutrino::key::equals) || in.pressed(neutrino::key::kp_plus)) {
        m_active_sprites = euler::min(max_sprites, m_active_sprites + 10);
    }
    if (in.pressed(neutrino::key::minus) || in.pressed(neutrino::key::kp_minus)) {
        m_active_sprites = euler::max(std::size_t{20}, m_active_sprites - 10);
    }

    for (std::size_t i = 0; i < m_active_sprites; ++i) {
        auto& s = m_sprites[i];

        if (m_formation == 0) { // on sums of the sine and cosine tables
            s.pos = neutrino::point{m_wide_sine[s.idx1] + m_narrow_cosine[s.idx2] - 30,
                                    105 + ((m_narrow_cosine[s.idx1] - m_wide_sine[s.idx2]) >> 1)};

            s.idx1 = static_cast <std::uint8_t>((s.idx1 + 1) & 255);
            s.idx2 = static_cast <std::uint8_t>((s.idx2 + 2) & 255);
        } else if (m_formation == 1) { // on ellipses
            // Each sprite 0.12 radians ahead of the one before, on an ellipse of its own
            const float phase = static_cast <float>(i) * 0.12f;
            const float r = 30.0f + static_cast <float>(i % 40) * 2.5f;
            const orbit_params path{
                .x = {.centre = 160.0f, .amplitude = r, .rate = 2.0f, .phase = phase, .shape = wave::cosine},
                .y = {.centre = 100.0f, .amplitude = r * 0.65f, .rate = 2.0f, .phase = phase}};
            const euler::point2 <int> at = euler::floor(orbit(time(), path));
            s.pos = neutrino::point{at.x, at.y};
        } else { // spread across the screen on a wave
            const float phase = time() * 3.0f + static_cast <float>(i) * 0.15f;
            const float swing = euler::sin(phase) * 55.0f + euler::cos(phase * 1.5f) * 25.0f;
            s.pos = neutrino::point{static_cast <int>((i * 320) / m_active_sprites),
                                    static_cast <int>(euler::floor(100.0f + swing))};
        }
    }
}

void multi_sprites::draw() {
    WITH_PIXELS(canvas(), pixels) {
        // The backdrop, then the sprites ORed into it
        copy_rows(pixels, m_background);

        for (std::size_t i = 0; i < m_active_sprites; ++i) {
            const auto& s = m_sprites[i];
            const footprint bob{8, 8, {0, 0}, m_bobs[s.bob_type]};

            // The sprite's bits join those below: its colour bit, 8, 16 or 32, and its shade
            stamp(pixels, s.pos, bob, [](std::uint8_t pixel, std::uint8_t sprite) {
                return static_cast <std::uint8_t>(pixel | sprite);
            });
        }
    }
}

std::unique_ptr <effect_base> make_multi_sprites() {
    return std::make_unique <multi_sprites>();
}

} // namespace demoscene
