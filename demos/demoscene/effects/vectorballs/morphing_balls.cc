#include "vectorballs.hh"
#include "../../raster/pictures.hh"
#include "../../runtime/turbo_pascal.hh"
#include "../../runtime/turbo_pascal_real.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"

#include "BALLS_PAL.hh"
#include "BLUEBALL_TAB.hh"
#include "ML_2BLOBS_BAL.hh"
#include "ML_BTM.hh"
#include "ML_CROSS_BAL.hh"
#include "ML_CUBE_BAL.hh"
#include "ML_INIT_BAL.hh"
#include "ML_JUPITER_BAL.hh"
#include "ML_PYRAM_BAL.hh"
#include "ML_SPHERE_BAL.hh"
#include "ML_TRIANGL_BAL.hh"
#include "REDBALL_TAB.hh"

#include <neutrino/input/keys.hh>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

constexpr int ball_count = 48;              // a form's balls
constexpr int form_count = 8;
constexpr int ball_sizes = 11;              // the sizes of a ball, small to large
constexpr int ball_side = 16;               // each size's bitmap, 16x16 with black about it
constexpr int last_ball_column = 303;       // the farthest right a ball's left edge is drawn
constexpr int page_rows = 200;              // a page of the four, 320x200
constexpr int page_count = 4;
constexpr int columns = 320;
constexpr int morph_passes = 350;           // a form's passes, the slide to it among them
constexpr int part_one_passes = 2600;       // fc's end, 2450 + 150
constexpr int part_two_passes = 1950;       // FCounter's end, 1650 + MaxH + MaxRadius + 50
constexpr int heights = 256;                // MaxHeights: the fountain's heights, half a sine
constexpr int max_height = 100;             // MaxH
constexpr int max_radius = 150;
constexpr int fade_steps = 64;
constexpr int fade_in_lines = 128;          // the horizontal retraces FadeIn waits a step
constexpr int shown_lines = 400;            // a frame's horizontal retraces, a scanline each
constexpr int zoom = 250;                   // ZoomFactor
constexpr int distance = 300;               // ObserverDist
constexpr int centre_x = 160;
constexpr int centre_y = 100;
constexpr int logo_x = 227;
constexpr int logo_y = 169;

/// A ball of a form: its place, the program's 16-bit integers.
struct ball {
    int x = 0;
    int y = 0;
    int z = 0;
};

using form = std::array <ball, ball_count>;

/// A ball turned and projected, CPoints: its bitmap's top left, the low 16 bits of the
/// projection, and its depth.
struct shown_ball {
    std::int16_t x = 0;
    std::int16_t y = 0;
    std::int32_t depth = 0;
};

/// The turns of each form, Angles: what the rotation and the tilt step by a pass.
struct form_turn {
    int rotation = 0;
    int tilt = 0;
};

constexpr std::array <form_turn, form_count> form_turns{{
    {2, 3}, {2, 3}, {-1, 3}, {2, 1}, {-2, 3}, {-3, 2}, {3, 1}, {-2, 1}}};

/// The little-endian 16-bit integer at @p at of @p data, read as the program's Integer.
int integer_at(std::span <const std::uint8_t> data, std::size_t at) {
    return static_cast <std::int16_t>(data[at] | data[at + 1] << 8);
}

/// A form file: its count of balls, 48 in each, then each ball's x, y and z.
form read_form(std::span <const std::uint8_t> file) {
    if (file.size() != 2 + 6 * ball_count || integer_at(file, 0) != ball_count) {
        throw std::runtime_error("morphing_balls: a form file is not 48 balls");
    }
    form f{};
    for (std::size_t i = 0; i < f.size(); ++i) {
        f[i] = {integer_at(file, 2 + 6 * i), integer_at(file, 4 + 6 * i), integer_at(file, 6 + 6 * i)};
    }
    return f;
}

/// A ball file: its 11 sizes, each XMODE's bitmap of 16x16, its width and height, then its
/// pixels, in records of 260 bytes.
std::vector <std::uint8_t> read_balls(std::span <const std::uint8_t> file) {
    constexpr std::size_t record = 4 + 256;
    if (file.size() != record * ball_sizes) {
        throw std::runtime_error("morphing_balls: a ball file is not 11 bitmaps");
    }
    std::vector <std::uint8_t> pixels;
    for (std::size_t s = 0; s < ball_sizes; ++s) {
        const std::size_t at = s * record;
        if (integer_at(file, at) != ball_side || integer_at(file, at + 2) != ball_side) {
            throw std::runtime_error("morphing_balls: a ball's bitmap is not 16x16");
        }
        pixels.insert(pixels.end(), file.begin() + static_cast <std::ptrdiff_t>(at + 4),
                      file.begin() + static_cast <std::ptrdiff_t>(at + record));
    }
    return pixels;
}

/// IncrAngle: @p angle moved by @p step, brought back once into 0 to 359.
int turned(int angle, int step) {
    const int a = angle + step;
    if (a < 0) {
        return a + 360;
    }
    return a > 359 ? a - 360 : a;
}

/// One step of @p value toward @p target.
int toward(int value, int target) {
    if (value < target) {
        return value + 1;
    }
    return value > target ? value - 1 : value;
}

/**
 * @brief VECTBALL by Maple Leaf (1996-97): 48 balls of eleven sizes morphing through eight
 *        shapes, then rising and falling in a fountain.
 *
 * The program shows 320x200 in mode 13h unchained, each row on two scanlines, its memory four pages
 * that it draws in turn while the VGA shows the page drawn the pass before, the start address
 * latched at the next retrace. Each pass it clears its page, draws Maple Leaf's logo at (227, 169)
 * -- XMODE's bitmaps are drawn in whole groups of four columns, so 92 of its 93 -- and the balls
 * far to near, an exchange sort putting each place's farthest first. Its 3D engine turns a ball by
 * the rotation θ about z and the tilt φ about x, the turned y the depth and z the height, from
 * tables of 256 times the sine and cosine of each degree, worked out in Turbo Pascal's software
 * Reals and truncated, so the cosine of 0° and the sine of 90° are 255 and the sine of 150° is 128,
 * where doubles give 256, 256 and 127. Each product is integer and each sum shifted down 8 bits,
 * floored; the depth is 300 more, and 1 where it comes to 0. The ball shows at (160 + 250x/z, 100 −
 * ⌊14q/16⌋), q = 250y/z, the quotients rounded toward 0: the engine's shifts make 14/16 of the
 * height, where its comment says 13/16. A ball's size is (depth − 270)/16, floored, held to 0 to
 * 10. A ball left of the screen, above it or with its left edge past column 303 is not drawn, and
 * one below it falls in the next page, which is cleared before it is shown; past the last page,
 * where the VGA's memory wrapped, it is left out here.
 *
 * Part one starts from the first form, every ball at the centre, 30 passes before the first change
 * of form. A form lasts 350 passes: on the first the next form's balls become the targets and the
 * turn's steps its own, and on each of the others each coordinate of each ball moves 1 toward its
 * target. After 2600 passes it fades to white, a palette step a scanline, clears all four pages,
 * draws the logo on each and fades in from white, a step every 128 scanlines, 64 of them. Part two
 * sets the rotation to 0 and the tilt to 110°, raises the viewer 40, turns the balls blue and gives
 * each a radius of 40 to 149, an angle, and a place and a speed of 1 to 4 in a table of 256
 * heights, Trunc(100 · Sin(πk/256)): each pass a ball moves its speed on in the table, back to 0
 * past 255. After 300 passes the balls go round at 1 to 4 degrees a pass; from pass 900 the heights
 * fall by 1 a pass for 100 passes and the viewer by 1 for 40, from 1150 the scene turns a degree a
 * pass and from 1750 the radii shrink to 0. Its count, which skips from 300 to 301, ends it at
 * 1950: it fades out, clears the screen and fades in on black, and ends, writing its credits in
 * text mode; here it starts again. The original's timer moved the balls 70 times a second, out of
 * step with the VGA's 70.086 retraces; here each retrace's pass moves them once, as a timer in step
 * would. Its Randomize takes the gallery's time of day, 12:00:00.00.
 *
 * The fades wait for horizontal retraces: on a VGA a frame showed FadeOut's 64 steps down its top,
 * a scanline each, or FadeIn's in bands of 128 scanlines; here a frame shows the step its first
 * scanline showed. The original asked at its start whether to show the logo, slowing the program;
 * here it is shown, as it is Maple Leaf's signature. A key ended either part after a pass, the BIOS
 * holding the keys pressed during the fades; Enter, pressed for a pass, ends the part after it, and
 * a key held down acts once, where the BIOS repeated it. Each part reads one key at its end, and
 * the keys left when the program ends are dropped as it starts again, so how many the BIOS held
 * shows nowhere: a key waits or none does. The program's own work takes no time here: FadeOut
 * starts at a frame's first scanline, FadeIn as FadeOut ends, and part two's set-up ends before the
 * next retrace, as they did in the reference run.
 */
class morphing_balls final : public screen_effect {
public:
    morphing_balls();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "X = 160 + 250x/z, Y = 100 − 14·(250y/z)/16, (x, y, z) turned by θ about z and φ about x, "
               "256·sin and 256·cos per degree; each ball steps 1 a pass to the next form";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "VECTBALL: 48 balls of eleven sizes morphing through eight shapes, then rising and falling in a "
               "fountain.";
    }

private:
    enum class part : std::uint8_t {
        one,                                // the forms
        fading_to_two,                      // FadeIn, before part two
        two,                                // the fountain
        fading_to_end,                      // FadeIn on the cleared screen, then the end
        ended                               // it starts again
    };

    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;

    // The program from its start: the screen cleared, its palette set, the engine's turn and
    // viewer reset, part one set up
    void start();
    void start_part_two();
    void pass_one();
    void pass_two();
    // KeyPressed, and the key read if there is one
    bool key_read();
    // FadeOut's 64 steps, a scanline each from the frame's first: every entry 63
    void fade_out();
    // FadeIn begun as FadeOut ends, its first steps in the scanlines left of the frame
    void begin_fade_in();
    // FadeIn for @p lines more scanlines: true once all its steps are done
    bool fade_in(int lines);
    void update_form_one();
    void update_form_two();
    [[nodiscard]] shown_ball map(const ball& b) const;
    void draw_form();
    void draw_logo(int page);

    std::array <std::int32_t, 360> m_cos{};     // CosTab, 256 times each degree's
    std::array <std::int32_t, 360> m_sin{};     // SinTab
    std::array <form, form_count> m_forms{};
    std::vector <std::uint8_t> m_logo;          // the 92 columns drawn of ML.BTM's 93
    int m_logo_width = 0;
    int m_logo_height = 0;
    std::array <std::vector <std::uint8_t>, 2> m_balls;     // red, blue: 11 bitmaps each
    std::array <dac_color, 256> m_original{};   // origpal, BALLS.PAL
    std::array <dac_color, 256> m_pal{};        // the palette the fades step
    turbo_pascal::random_generator m_random;

    part m_part = part::one;
    form m_form{};                              // CForm: the balls as drawn
    form m_target{};                            // CFormModel
    int m_form_number = 0;
    int m_counter = 0;                          // FCounter
    int m_passes = 0;                           // fc
    int m_rotation = 0;                         // θ, RotAngle
    int m_tilt = 0;                             // φ, TiltAngle
    int m_rotation_step = 0;
    int m_tilt_step = 0;
    int m_viewer_y = 0;                         // ObserverY, the negated height
    int m_colour = 0;                           // cball: 0 red, 1 blue
    int m_draw_page = 0;                        // capag
    int m_show_page = 0;                        // cvpag
    int m_address = 0;                          // the start the last pass set, latched at the retrace
    int m_fade_lines = 0;                       // the scanlines since FadeIn began
    std::array <int, heights> m_heights{};      // Y_Val
    std::array <int, ball_count> m_height_index{};
    std::array <int, ball_count> m_height_speed{};
    std::array <int, ball_count> m_radius{};
    std::array <int, ball_count> m_radius_speed{};
    std::array <int, ball_count> m_angle{};
    std::array <int, ball_count> m_angle_speed{};
    bool m_key = false;                         // a key waiting in the BIOS's buffer
};

morphing_balls::morphing_balls()
    : screen_effect(unchained_320x800) {
    namespace tp = turbo_pascal;
    const double pi = tp::software_real(std::numbers::pi);
    for (int k = 0; k < 360; ++k) {
        const double angle = tp::software_ratio(tp::software_product(k, pi), 180);
        const auto i = static_cast <std::size_t>(k);
        m_cos[i] = static_cast <std::int32_t>(std::trunc(tp::software_product(tp::software_cos(angle), 256)));
        m_sin[i] = static_cast <std::int32_t>(std::trunc(tp::software_product(tp::software_sin(angle), 256)));
    }
    const std::array <std::span <const std::uint8_t>, form_count> forms{
        assets::ML_INIT_BAL_data(), assets::ML_SPHERE_BAL_data(), assets::ML_CUBE_BAL_data(),
        assets::ML_JUPITER_BAL_data(), assets::ML_2BLOBS_BAL_data(), assets::ML_TRIANGL_BAL_data(),
        assets::ML_PYRAM_BAL_data(), assets::ML_CROSS_BAL_data()};
    for (std::size_t f = 0; f < forms.size(); ++f) {
        m_forms[f] = read_form(forms[f]);
    }
    m_balls = {read_balls(assets::REDBALL_TAB_data()), read_balls(assets::BLUEBALL_TAB_data())};
    const std::span <const std::uint8_t> logo = assets::ML_BTM_data();
    if (logo.size() < 4) {
        throw std::runtime_error("morphing_balls: ML.BTM has no size");
    }
    const int logo_width = integer_at(logo, 0);
    const int logo_height = integer_at(logo, 2);
    if (logo_width < 4 || logo_height < 1 || logo.size() != 4 + static_cast <std::size_t>(logo_width * logo_height)) {
        throw std::runtime_error("morphing_balls: ML.BTM's pixels are not its size");
    }
    m_logo_width = logo_width / 4 * 4;
    m_logo_height = logo_height;
    for (int y = 0; y < logo_height; ++y) {
        const auto row = logo.begin() + 4 + y * logo_width;
        m_logo.insert(m_logo.end(), row, row + m_logo_width);
    }
    const std::span <const std::uint8_t> pal = assets::BALLS_PAL_data();
    if (pal.size() != 3 * m_original.size()) {
        throw std::runtime_error("morphing_balls: BALLS.PAL is not 256 colours");
    }
    for (std::size_t i = 0; i < m_original.size(); ++i) {
        m_original[i] = dac_color(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2]);
    }
    start();
}

void morphing_balls::start() {
    new_screen();
    m_pal = m_original;
    screen().set_palette(0, m_pal);
    m_rotation = 0;
    m_tilt = 0;
    m_viewer_y = 0;
    m_draw_page = 0;
    m_show_page = page_count - 1;
    m_address = 0;
    m_rotation_step = form_turns[0].rotation;
    m_tilt_step = form_turns[0].tilt;
    m_form_number = 0;
    // FCounter's start: the first form's place taken by the second after 30 passes
    m_counter = morph_passes - 30;
    m_passes = 0;
    m_colour = 0;
    m_target = m_forms[0];
    m_form = m_forms[0];
    m_height_speed.fill(0);
    m_radius_speed.fill(0);
    m_angle_speed.fill(0);
    m_key = false;
    m_part = part::one;
}

void morphing_balls::keys(const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::return_key)) {
        m_key = true;
    }
}

bool morphing_balls::key_read() {
    return std::exchange(m_key, false);
}

void morphing_balls::frame() {
    switch (m_part) {
        case part::ended:
            start();
            return;
        case part::one:
            pass_one();
            if (key_read() || m_passes >= part_one_passes) {
                fade_out();
                screen().clear();
                for (int page = 0; page < page_count; ++page) {
                    draw_logo(page);
                }
                begin_fade_in();
                m_part = part::fading_to_two;
            }
            break;
        case part::fading_to_two:
            if (fade_in(shown_lines)) {
                start_part_two();
                m_part = part::two;
            }
            break;
        case part::two:
            pass_two();
            if (key_read() || m_counter >= part_two_passes) {
                fade_out();
                screen().clear();
                begin_fade_in();
                m_part = part::fading_to_end;
            }
            break;
        case part::fading_to_end:
            if (fade_in(shown_lines)) {
                m_part = part::ended;
            }
            break;
    }
    screen().set_start_address(m_address);
}

void morphing_balls::fade_out() {
    // each step adds 1 to each entry, up to 63, which the entries are all done in 64
    m_pal.fill(dac_color(63, 63, 63));
}

void morphing_balls::begin_fade_in() {
    m_fade_lines = 0;
    (void) fade_in(shown_lines - fade_steps);
}

bool morphing_balls::fade_in(int lines) {
    const int before = std::min(m_fade_lines / fade_in_lines, fade_steps);
    m_fade_lines += lines;
    const int after = std::min(m_fade_lines / fade_in_lines, fade_steps);
    for (int step = before; step < after; ++step) {
        for (std::size_t i = 0; i < m_pal.size(); ++i) {
            const dac_color o = m_original[i];
            dac_color& c = m_pal[i];
            c = dac_color(toward(c.r, o.r), toward(c.g, o.g), toward(c.b, o.b));
        }
    }
    screen().set_palette(0, m_pal);
    return after == fade_steps;
}

void morphing_balls::start_part_two() {
    namespace tp = turbo_pascal;
    m_draw_page = 0;
    m_show_page = page_count - 1;
    m_rotation = 0;
    m_tilt = 110;
    m_viewer_y = -40;
    m_height_index.fill(0);
    m_angle.fill(0);
    m_radius.fill(0);
    const double pi = tp::software_real(std::numbers::pi);
    for (int k = 0; k < heights; ++k) {
        const double angle = tp::software_ratio(tp::software_product(pi, k), heights);
        m_heights[static_cast <std::size_t>(k)] =
            static_cast <int>(std::trunc(tp::software_product(max_height, tp::software_sin(angle))));
    }
    m_random.set_seed(tp::randomize_seed(tp::time_of_day_after(0)));
    for (std::size_t k = 0; k < ball_count; ++k) {
        do {
            m_height_speed[k] = m_random.random(5);
        } while (m_height_speed[k] <= 0);
        m_radius[k] = m_random.random(max_radius - 40) + 40;
        m_height_index[k] = m_random.random(heights);
        m_angle[k] = m_random.random(360);
    }
    m_colour = 1;
    m_counter = 0;
    m_rotation_step = 0;
    m_tilt_step = 0;
}

void morphing_balls::pass_one() {
    m_rotation = turned(m_rotation, m_rotation_step);
    m_tilt = turned(m_tilt, m_tilt_step);
    update_form_one();
    ++m_passes;
    draw_form();
}

void morphing_balls::pass_two() {
    update_form_two();
    m_rotation = turned(m_rotation, m_rotation_step);
    m_tilt = turned(m_tilt, m_tilt_step);
    ++m_counter;
    if (m_counter == 300) {
        for (int& speed : m_angle_speed) {
            do {
                speed = m_random.random(5);
            } while (speed == 0);
        }
        m_counter = 301;
    }
    if (m_counter >= 900 && m_counter < 900 + max_height) {
        for (int& h : m_heights) {
            if (h > 0) {
                --h;
            }
        }
        if (m_viewer_y < 0) {
            ++m_viewer_y;
        }
    }
    if (m_counter == 1050 + max_height) {
        m_rotation_step = 1;
    }
    if (m_counter == 1650 + max_height) {
        m_radius_speed.fill(-1);
    }
    draw_form();
}

void morphing_balls::update_form_one() {
    if (++m_counter >= morph_passes) {
        m_form_number = (m_form_number + 1) % form_count;
        const form_turn& t = form_turns[static_cast <std::size_t>(m_form_number)];
        m_rotation_step = t.rotation;
        m_tilt_step = t.tilt;
        m_colour = 0;                       // BallCol, red for every form
        m_target = m_forms[static_cast <std::size_t>(m_form_number)];
        m_counter = 0;
        return;
    }
    for (std::size_t i = 0; i < m_form.size(); ++i) {
        m_form[i] = {toward(m_form[i].x, m_target[i].x), toward(m_form[i].y, m_target[i].y),
                     toward(m_form[i].z, m_target[i].z)};
    }
}

void morphing_balls::update_form_two() {
    for (std::size_t i = 0; i < m_form.size(); ++i) {
        int index = m_height_index[i] + m_height_speed[i];
        if (index > heights - 1) {
            index = 0;
        }
        m_height_index[i] = index;
        m_form[i].y = m_heights[static_cast <std::size_t>(index)];
        m_radius[i] = std::max(m_radius[i] + m_radius_speed[i], 0);
        m_angle[i] = turned(m_angle[i], m_angle_speed[i]);
        const auto a = static_cast <std::size_t>(m_angle[i]);
        m_form[i].x = static_cast <std::int16_t>(m_radius[i] * m_cos[a] >> 8);
        m_form[i].z = static_cast <std::int16_t>(m_radius[i] * m_sin[a] >> 8);
    }
}

shown_ball morphing_balls::map(const ball& b) const {
    const auto rotation = static_cast <std::size_t>(m_rotation);
    const auto tilt = static_cast <std::size_t>(m_tilt);
    const std::int32_t xt = (b.x * m_cos[rotation] - b.y * m_sin[rotation]) >> 8;
    const std::int32_t across = (b.x * m_sin[rotation] + b.y * m_cos[rotation]) >> 8;
    const std::int32_t yt = (across * m_sin[tilt] + b.z * m_cos[tilt] + m_viewer_y * 256) >> 8;
    std::int32_t zt = (across * m_cos[tilt] - b.z * m_sin[tilt] + distance * 256) >> 8;
    if (zt == 0) {
        zt = 1;
    }
    const auto x = static_cast <std::int32_t>(centre_x + static_cast <std::int64_t>(xt) * zoom / zt);
    const auto up = static_cast <std::int32_t>(static_cast <std::int64_t>(yt) * zoom / zt);
    const std::int32_t y = centre_y - (up * 14 >> 4);
    return {static_cast <std::int16_t>(x), static_cast <std::int16_t>(y), zt};
}

void morphing_balls::draw_form() {
    m_address = m_show_page * page_rows * columns;
    const auto memory = screen().pixels();
    const auto page = memory.subspan(static_cast <std::size_t>(m_draw_page * page_rows * columns),
                                     static_cast <std::size_t>(page_rows * columns));
    std::ranges::fill(page, std::uint8_t{0});
    std::array <shown_ball, ball_count> shown{};
    for (std::size_t i = 0; i < shown.size(); ++i) {
        shown[i] = map(m_form[i]);
    }
    for (std::size_t i = 0; i + 1 < shown.size(); ++i) {
        for (std::size_t j = i + 1; j < shown.size(); ++j) {
            if (shown[j].depth > shown[i].depth) {
                std::swap(shown[i], shown[j]);
            }
        }
    }
    draw_logo(m_draw_page);
    const auto& bitmaps = m_balls[static_cast <std::size_t>(m_colour)];
    constexpr std::size_t bitmap_size = ball_side * ball_side;
    for (const shown_ball& s : shown) {
        // the depth's low 16 bits, as the program's word arithmetic takes them
        const auto from_front = static_cast <std::int16_t>(static_cast <std::uint16_t>(s.depth) - 270u);
        const int size = std::clamp(from_front >> 4, 0, ball_sizes - 1);
        if (s.x < 0 || s.y < 0 || s.x > last_ball_column) {
            continue;
        }
        const auto pixels = std::span(bitmaps).subspan(static_cast <std::size_t>(size) * bitmap_size, bitmap_size);
        const picture_view bitmap{ball_side, ball_side, pixels};
        draw_picture(memory, columns, s.x, m_draw_page * page_rows + s.y, bitmap, {.op = picture_op::keyed});
    }
    m_draw_page = (m_draw_page + 1) % page_count;
    m_show_page = (m_show_page + 1) % page_count;
}

void morphing_balls::draw_logo(int page) {
    draw_picture(screen().pixels(), columns, logo_x, page * page_rows + logo_y,
                 {m_logo_width, m_logo_height, m_logo});
}

} // namespace

std::unique_ptr <effect_base> make_morphing_balls() {
    return std::make_unique <morphing_balls>();
}

} // namespace demoscene
