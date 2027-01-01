#include "../gallery/canvas_effect.hh"
#include "../gallery/effects.hh"
#include "../gallery/keys.hh"
#include "../gallery/pixels.hh"
#include "../gallery/themes.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/random.hh>
#include <neutrino/video/canvas/canvas.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/with_blocks.hh>

#include <euler/math/basic.hh>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief A cellular automaton of snow: each frame every flake moves a cell down, to a side if it
 *        can, so the flakes pile up in slopes on a scene.
 *
 * At 70 frames a second, n flakes are planted at random places of the top row, where it is free.
 * Then each flake moves a row down: to the left or to the right below it, chosen at random, else
 * to the other side, else straight down, else it stays. The rows are walked from the second from
 * the bottom up to the top, so no flake moves twice in a frame, and each row the other way from the
 * one below it, so neither side gains. A cell is free when it holds neither a flake nor the scene,
 * and the screen's sides and bottom hold flakes in, so the snow lies on the scene's shapes and on
 * the ground in slopes of 45°. The scene is one of three, drawn once: a word over hills, ledges
 * and a funnel, or a village.
 *
 * After: the gallery's own, after the idea of Secret's snow.txt; not a translation. Space
 * changes the scene and melts the snow, + and - change n from 1 to 40, and R melts the snow.
 */
class snow_effect final : public canvas_effect {
public:
    snow_effect();

private:
    void step(float delta, const neutrino::input_snapshot& in) override;
    void draw() override;

    void set_scene();
    void melt();
    /// A frame, 70 a second: flakes planted, then every flake moved a row down where it can go
    void frame() override;
    [[nodiscard]] bool free(int x, int y) const noexcept;
    [[nodiscard]] std::uint8_t& cell(int x, int y) noexcept {
        return m_cells[static_cast <std::size_t>(y * m_size.width + x)];
    }

    // A cell's value: empty, a flake, or one of the scene's colours, drawn as they are
    static constexpr std::uint8_t empty = 0;
    static constexpr std::uint8_t flake = 255;
    static constexpr std::uint8_t ground = 100;
    static constexpr std::uint8_t letters = 101;
    static constexpr std::uint8_t wall = 102;
    static constexpr std::uint8_t roof = 103;
    static constexpr std::uint8_t tree = 104;
    static constexpr std::uint8_t ledge = 105;
    static constexpr std::uint8_t lit_window = 106;

    neutrino::random_generator m_random{62};
    neutrino::dim m_size;
    std::vector <std::uint8_t> m_cells;
    float m_flakes = 7.0f;                  // n, + and - moving it
    enum class scene { word_over_hills, ledges_and_funnel, village, count };
    scene m_scene = scene::word_over_hills;
    int m_frame = 0;
};

snow_effect::snow_effect()
    : canvas_effect(frame_rate{70}),
      m_size(canvas().size()),
      m_cells(static_cast <std::size_t>(m_size.width * m_size.height), empty) {
    // The sky: two rows an entry, from a night blue at the top to a dusky violet at the bottom
    set_palette_gradient(canvas(), {{0, {4, 6, 30}}, {99, {60, 40, 90}}});
    canvas().set_palette_color(ground, neutrino::color(40, 50, 60));
    canvas().set_palette_color(letters, neutrino::color(230, 150, 40));
    canvas().set_palette_color(wall, neutrino::color(120, 80, 50));
    canvas().set_palette_color(roof, neutrino::color(140, 30, 30));
    canvas().set_palette_color(tree, neutrino::color(20, 80, 40));
    canvas().set_palette_color(ledge, neutrino::color(90, 100, 130));
    canvas().set_palette_color(lit_window, neutrino::color(255, 220, 120));
    canvas().set_palette_color(flake, neutrino::color(255, 255, 255));
    set_scene();
}

void snow_effect::set_scene() {
    neutrino::indexed_canvas& c = canvas();
    c.clear(empty);
    const int w = m_size.width;
    const int h = m_size.height;
    switch (m_scene) {
        case scene::ledges_and_funnel: {
            // Ledges sloping either way down the screen, and a funnel with a gap above the ground
            for (int k = 0; k < 4; ++k) {
                const int y = 40 + k * 32;
                const int x = (k % 2 == 0) ? 20 : 150;
                c.draw_line_thick(x, y, x + 150, y + (k % 2 == 0 ? 12 : -12), 3.0f, ledge);
            }
            c.fill_polygon(std::array <neutrino::point, 4>{{{90, 150}, {150, 182}, {150, 186}, {86, 154}}}, ledge);
            c.fill_polygon(std::array <neutrino::point, 4>{{{230, 150}, {170, 182}, {170, 186}, {234, 154}}}, ledge);
            c.draw_rect_fill(0, h - 6, w - 1, h - 1, ground);
            break;
        }
        case scene::village: {
            // A village: three houses with lit windows, two trees, on rolling ground
            c.fill_polygon(std::array <neutrino::point, 5>{{{0, 175}, {110, 168}, {220, 178}, {w - 1, 170},
                                                            {w - 1, h - 1}}}, ground);
            c.draw_rect_fill(0, h - 10, w - 1, h - 1, ground);
            for (const int x : {30, 130, 230}) {
                const int top = 130 + (x / 10) % 3 * 6;
                c.draw_rect_fill(x, top, x + 50, 176, wall);
                c.draw_triangle_fill(x - 8, top, x + 58, top, x + 25, top - 28, roof);
                c.draw_rect_fill(x + 8, top + 12, x + 18, top + 22, lit_window);
                c.draw_rect_fill(x + 32, top + 12, x + 42, top + 22, lit_window);
            }
            for (const int x : {100, 205}) {
                c.draw_triangle_fill(x - 14, 172, x + 14, 172, x, 120, tree);
                c.draw_triangle_fill(x - 11, 150, x + 11, 150, x, 108, tree);
            }
            break;
        }
        case scene::word_over_hills:
        default: {
            // A word over hills
            constexpr int scale = 4;
            constexpr std::string_view word = "SNOW";
            const int width = static_cast <int>(word.size()) * 8 * scale;
            c.draw_text((w - width) / 2, 60, word, letters, scale);
            c.fill_polygon(std::array <neutrino::point, 6>{{{0, 160}, {80, 140}, {170, 165}, {250, 135},
                                                            {w - 1, 155}, {w - 1, h - 1}}}, ground);
            c.draw_rect_fill(0, 160, w - 1, h - 1, ground);
            break;
        }
    }
    WITH_PIXELS(c, px) {
        for (int y = 0; y < h; ++y) {
            const auto row = px.row(y);
            std::copy(row.begin(), row.end(), m_cells.begin() + static_cast <std::ptrdiff_t>(y * w));
        }
    }
}

void snow_effect::melt() {
    std::ranges::replace(m_cells, flake, empty);
}

bool snow_effect::free(int x, int y) const noexcept {
    return x >= 0 && x < m_size.width && y < m_size.height &&
           m_cells[static_cast <std::size_t>(y * m_size.width + x)] == empty;
}

void snow_effect::frame() {
    for (int k = static_cast <int>(m_flakes); k > 0; --k) {
        std::uint8_t& top = cell(m_random.between(0, m_size.width - 1), 0);
        if (top == empty) {
            top = flake;
        }
    }
    for (int y = m_size.height - 2; y >= 0; --y) {
        const bool rightwards = (y + m_frame) % 2 == 0;
        for (int i = 0; i < m_size.width; ++i) {
            const int x = rightwards ? i : m_size.width - 1 - i;
            if (cell(x, y) != flake) {
                continue;
            }
            const int side = m_random.chance(0.5f) ? 1 : -1;
            for (const int dx : {side, -side, 0}) {
                if (free(x + dx, y + 1)) {
                    cell(x, y) = empty;
                    cell(x + dx, y + 1) = flake;
                    break;
                }
            }
        }
    }
    ++m_frame;
}

void snow_effect::step(float delta, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_scene = cycle(m_scene, scene::count);
        set_scene();
    }
    if (in.pressed(neutrino::key::r)) {
        melt();
    }
    m_flakes = euler::clamp(m_flakes + 12.0f * delta * held_plus_minus(in), 1.0f, 40.0f);
}

void snow_effect::draw() {
    WITH_PIXELS(canvas(), px) {
        shade_pixels(px, [this](int x, int y) -> std::uint8_t {
            const std::uint8_t v = m_cells[static_cast <std::size_t>(y * m_size.width + x)];
            return v == empty ? static_cast <std::uint8_t>(y / 2) : v;
        });
    }
}

const registration card{{
    .number = 62,
    .name = "Snow",
    .summary = "Snow falling and piling up on a scene",
    .original_file = "the gallery's own, after Secret's snow.txt",
    .author = "the gallery, after Secret",
    .math_formula = "each flake: down-left or down-right at random, else the other, else down, else stay",
    .description = "Snow falling in a zigzag from the top of the screen and piling up on a scene in slopes.",
    .controls_hint = "Space: Scene | +/-: Snowfall | R: Melt",
    .make_effect = []() -> std::unique_ptr <effect_base> {
        return std::make_unique <snow_effect>();
    }}};

} // namespace

} // namespace demoscene
