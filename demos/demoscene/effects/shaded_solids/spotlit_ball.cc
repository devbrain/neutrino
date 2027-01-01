#include "solids.hh"
#include "../../geometry/fixed_math.hh"
#include "../../geometry/xsharp_object.hh"
#include "../../raster/xsharp_polygons.hh"
#include "../../runtime/x86_conversion.hh"
#include "../../screen/display.hh"
#include "../../screen/screen_effect.hh"
#include "../../screen/xsharp_color.hh"

#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace demoscene {

namespace {

constexpr int page_pixels = xsharp_page.width * xsharp_page.height;     // a page's, the second's first

// The ball GENBALL made for the program, and its face drawn in yellow, unshaded
constexpr int radius = 25;
constexpr int bands = 6;
constexpr int flat_face = 46;

// INITBALL.C's bear, 20x20, and pattern, 9x6, in the palette's own indices
constexpr std::array <std::uint8_t, 400> bear_bits{{
    60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60,
    60, 60, 20, 20, 20, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 20, 20, 20, 60, 60,
    60, 20, 20, 20, 20, 20, 60, 60, 60, 60, 60, 60, 60, 60, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 60, 60, 20, 20, 20, 20, 60, 60, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 60, 20, 20, 20, 20, 20, 20, 60, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 60,
    60, 60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 60, 60,
    60, 60, 60, 20, 20, 20,  3,  3,  3, 20, 20,  3,  3,  3, 20, 20, 20, 60, 60, 60,
    60, 60, 20, 20, 20, 20,  3,  3,  3, 20, 20,  3,  3,  3, 20, 20, 20, 20, 60, 60,
    60, 60, 20, 20, 20, 20,  3,  3,  3, 20, 20,  3,  3,  3, 20, 20, 20, 20, 60, 60,
    60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 20, 20,  0,  0,  0,  0, 20, 20, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 20, 20,  0,  0,  0,  0, 20, 20, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 20, 20,  0,  0,  0,  0, 20, 20, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 20, 20,  0,  0,  0,  0, 20, 20, 20, 20, 20, 20, 20, 60,
    60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 60,
    60, 60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 60, 60,
    60, 60, 60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 60, 60, 60,
    60, 60, 60, 60, 60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 60, 60, 60, 60, 60,
}};

constexpr std::array <std::uint8_t, 54> pattern_bits{{
    12, 12, 12, 12, 12, 12, 12, 12, 12,
    12, 12,  3,  3,  3,  3, 12, 12, 12,
    12,  3, 12, 12, 12, 12,  3, 12, 12,
    12, 12,  3, 12, 12,  3, 12, 12, 12,
    12, 12, 12,  3,  3, 12, 12, 12, 12,
    12, 12, 12, 12, 12, 12, 12, 12, 12,
}};

// A face mapped with a texture, and the texture's corners for its corners
struct textured_face {
    int face;
    xsharp_texture texture;
    std::array <neutrino::point, 4> corners;
};

const std::array <textured_face, 3> textured_faces{{
    {39, {pattern_bits, 9}, {{{0, 0}, {4, 0}, {4, 5}, {0, 5}}}},
    {40, {pattern_bits, 9}, {{{4, 0}, {8, 0}, {8, 5}, {4, 5}}}},
    {47, {bear_bits, 20}, {{{0, 0}, {19, 0}, {19, 19}, {0, 19}}}},
}};

constexpr xsharp_color white{255, 255, 255};
constexpr xsharp_color yellow{255, 255, 0};

constexpr xsharp_intensity ambient_light{xsharp_fixed(0.0), xsharp_fixed(0.10), xsharp_fixed(0.0)};

// A spotlight: the way its rays run, not yet made length 1, and how strong it is
struct spotlight {
    fixed_vector rays;
    xsharp_intensity strength;
};

constexpr std::array <spotlight, 3> spotlights{{
    {{xsharp_fixed(-1), xsharp_fixed(-1), xsharp_fixed(-1)}, {xsharp_fixed(0), xsharp_fixed(0.75), xsharp_fixed(0)}},
    {{xsharp_fixed(1), xsharp_fixed(1), xsharp_fixed(-1)}, {xsharp_fixed(0.0), xsharp_fixed(0.4), xsharp_fixed(0.0)}},
    {{xsharp_fixed(1), xsharp_fixed(0), xsharp_fixed(0)}, {xsharp_fixed(0.0), xsharp_fixed(0.0), xsharp_fixed(0.6)}},
}};

// The ball's moves the keys ask for, BallEvent's flags
enum ball_event : unsigned {
    move_left = 0x01,
    move_right = 0x02,
    move_up = 0x04,
    move_down = 0x08,
    move_toward = 0x10,
    move_away = 0x20,
    flip_spin_axis = 0x40,
};

// What the keys toggle, a bit each: the spots, then the ambient light
constexpr unsigned ambient_toggle = 0x08;

// INITBALL.C's faces: all white, lit by the ambient light and the spots, but for face 46, yellow
// and unshaded, and the faces mapped with a texture
std::vector <xsharp_face_paint> ball_paints(std::size_t faces) {
    std::vector <xsharp_face_paint> paints(faces, xsharp_face_paint{.ambient = true, .diffuse = true, .color = white});
    paints.at(static_cast <std::size_t>(flat_face)) = {.color_index = xsharp_color_index(yellow), .color = yellow};
    for (const textured_face& t : textured_faces) {
        paints.at(static_cast <std::size_t>(t.face)) = {.textured = true, .texture = t.texture,
                                                        .texture_corners = t.corners};
    }
    return paints;
}

/**
 * @brief DEMO1 from Michael Abrash's X-Sharp 21 (1992): a white ball turning, shaded by a green
 *        ambient light and up to three spotlights, two of its faces patterned and one a bear.
 *
 * The ball is the one GENBALL made for the program, 25 across its radius in six bands round its
 * axis: 72 faces, the top and bottom twelve triangles, with the end of a unit normal stored for
 * each. It starts 300 away and turns a degree a pass about y. Each pass its transform is put
 * together again and its vertices transformed and projected, x · −320 / z from the screen's
 * centre, in X-Sharp's 16.16 with rounded products; the page not shown has the rectangle it was
 * drawn in two passes before erased, then the faces whose corners run clockwise on the screen
 * are filled and the page is shown. A face's light is the ambient light, green at 0.1, if it is
 * on, plus for each spotlight on its strength times the cosine between its direction and the
 * face's normal, where that is positive: spot 0 from the upper right, green at 0.75; spot 1 from
 * the lower left, green at 0.4; spot 2 from the left, blue at 0.6. The face's white times its
 * light is the colour, its index a pure primary's in 64 levels of each, or one of the 64 mixes
 * 2-2-2, all gamma-corrected for 2.3, so the blue spot with any other light shows coarse steps.
 * Faces 39 and 40 are mapped with a pattern of 9x6 texels and face 47 with a bear of 20x20,
 * unshaded, and face 46 is yellow, unshaded.
 *
 * 0, 1 and 2 toggle the spots and B the ambient light; the arrows move the ball 1 up, down, left
 * or right, up to 15000 from the middle, A 20 away, to 15000, and T 20 toward the viewer, to 80; S
 * spins it about z by 5 degrees a pass, then about x by 7.5, then about y by 10, and round again.
 * The keys pressed in a pass are read after it is shown, and a move pressed twice in a pass moves
 * once. The program listed its keys and waited for one; here it starts as after a key, showing
 * its blank first page for a retrace before the first pass, as it did. It showed each page at the
 * next retrace, so on a PC fast enough a pass took a retrace, as here. The program ran until Esc;
 * here it runs until the card is left, and a key held down acts once, where the BIOS repeated it.
 */
class spotlit_ball final : public screen_effect {
public:
    spotlit_ball();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 − 320·x/z, colour = white·(ambient + Σ spot·max(0, n·l)), 16.16 fixed point";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "DEMO1: a white ball turning, shaded by a green ambient light and three spotlights, two faces "
               "patterned and one a bear.";
    }

private:
    void keys(const neutrino::input_snapshot& in) override;
    void frame() override;
    void read_keys();
    void move();

    xsharp_object m_ball;
    std::vector <xsharp_face_paint> m_paints;
    xsharp_lights m_lights;
    std::array <int, 3> m_spin{0, 10, 0};           // tenths of a degree a pass about x, y and z
    unsigned m_events = 0;                          // BallEvent
    unsigned m_pending_events = 0;                  // the keys' since the last pass was read
    unsigned m_pending_toggles = 0;
    std::array <xsharp_rect, 2> m_erase{};          // each page's drawn rectangle
    int m_shown = 0;                                // the page shown
    bool m_started = false;
    int m_passes = 0;
};

spotlit_ball::spotlit_ball()
    : screen_effect(mode_x) {
    screen().set_palette(0, xsharp_palette());
    m_ball.mesh = xsharp_ball(radius, bands);
    m_ball.to_world[2][3] = -300 * 65536;
    m_paints = ball_paints(m_ball.mesh.faces.size());
    m_lights.ambient_on = true;
    m_lights.ambient = ambient_light;
    for (std::size_t s = 0; s < spotlights.size(); ++s) {
        m_lights.spots[s].towards = xsharp_spot_direction(spotlights[s].rays, xsharp_identity);
        m_lights.spots[s].strength = spotlights[s].strength;
    }
}

void spotlit_ball::keys(const neutrino::input_snapshot& in) {
    using neutrino::key;
    for (const auto& [k, toggle] : {std::pair{key::num_0, 0x01u}, std::pair{key::num_1, 0x02u},
                                    std::pair{key::num_2, 0x04u}, std::pair{key::b, ambient_toggle}}) {
        if (in.pressed(k)) {
            m_pending_toggles ^= toggle;
        }
    }
    for (const auto& [k, event] : {std::pair{key::a, move_away}, std::pair{key::s, flip_spin_axis},
                                   std::pair{key::t, move_toward}, std::pair{key::left, move_left},
                                   std::pair{key::right, move_right}, std::pair{key::up, move_up},
                                   std::pair{key::down, move_down}}) {
        if (in.pressed(k)) {
            m_pending_events |= event;
        }
    }
}

void spotlit_ball::read_keys() {
    for (std::size_t s = 0; s < m_lights.spots.size(); ++s) {
        if ((m_pending_toggles & (1u << s)) != 0) {
            m_lights.spots[s].on = !m_lights.spots[s].on;
        }
    }
    if ((m_pending_toggles & ambient_toggle) != 0) {
        m_lights.ambient_on = !m_lights.ambient_on;
    }
    m_events |= m_pending_events;
    m_pending_toggles = 0;
    m_pending_events = 0;
}

// RotateAndMoveBall
void spotlit_ball::move() {
    if ((m_events & flip_spin_axis) != 0) {
        if (m_spin[0] != 0) {
            m_spin = {0, 100, 0};
        } else if (m_spin[1] != 0) {
            m_spin = {0, 0, 50};
        } else {
            m_spin = {75, 0, 0};
        }
    }
    if (m_spin[0] != 0) {
        xsharp_rotate_x(m_ball.to_world, m_spin[0]);
    }
    if (m_spin[1] != 0) {
        xsharp_rotate_y(m_ball.to_world, m_spin[1]);
    }
    if (m_spin[2] != 0) {
        xsharp_rotate_z(m_ball.to_world, m_spin[2]);
    }
    std::int32_t& x = m_ball.to_world[0][3];
    std::int32_t& y = m_ball.to_world[1][3];
    std::int32_t& z = m_ball.to_world[2][3];
    constexpr std::int32_t farthest = xsharp_fixed(-15000.0);
    constexpr std::int32_t widest = xsharp_fixed(15000.0);
    constexpr std::int32_t across = xsharp_fixed(1.0);
    constexpr std::int32_t deeper = xsharp_fixed(20.0);
    if ((m_events & move_left) != 0 && x > farthest) {
        x = x86_difference(x, across);
    }
    if ((m_events & move_right) != 0 && x < widest) {
        x = x86_sum(x, across);
    }
    if ((m_events & move_up) != 0 && y < widest) {
        y = x86_sum(y, across);
    }
    if ((m_events & move_down) != 0 && y > farthest) {
        y = x86_difference(y, across);
    }
    if ((m_events & move_toward) != 0 && z < xsharp_fixed(-100.0)) {
        z = x86_sum(z, deeper);
    }
    if ((m_events & move_away) != 0 && z > farthest) {
        z = x86_difference(z, deeper);
    }
    m_events = 0;
}

void spotlit_ball::frame() {
    if (!m_started) {
        // the program showed page 0, cleared with the mode, before its first pass
        m_started = true;
        screen().set_start_address(0);
        return;
    }
    if (m_passes > 0) {
        read_keys();
        move();
    }
    transform_and_project_xsharp_object(m_ball, xsharp_identity);
    const int page = m_shown ^ 1;
    const std::span <std::uint8_t> pixels =
        screen().pixels().subspan(static_cast <std::size_t>(page * page_pixels), page_pixels);
    xsharp_rect& erase = m_erase[static_cast <std::size_t>(page)];
    fill_xsharp_rectangle(pixels, erase, 0);
    erase = {};
    draw_xsharp_object(pixels, m_ball, m_paints, m_lights, erase);
    m_shown = page;
    screen().set_start_address(page * page_pixels);
    ++m_passes;
}

} // namespace

std::unique_ptr <effect_base> make_spotlit_ball() {
    return std::make_unique <spotlit_ball>();
}

} // namespace demoscene
