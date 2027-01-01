#include "solids.hh"
#include "../../geometry/byte_angle_3d.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
#include "../../raster/quad_filler.hh"
#include "../../screen/screen_effect.hh"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace demoscene {

namespace {

/**
 * @brief The painter's algorithm: every face of an open solid filled far to near, so the near
 *        faces cover the far ones, over a background of rings.
 *
 * The background is a page of its own, (x² + y²) mod 104 over DAC entries 151 to 254, a ramp of
 * teal; the squares are summed in 16 bits, so they wrap past 65535 and the rings jump. Each frame
 * the page is copied to the screen and the hexagonal solid's corners are turned, moved with the
 * first angle (by 64·sin across and -43·cos in depth) and projected through an eye 200 units away;
 * its eight faces, two opposite sides left open, are sorted by the mean depth of their corners and
 * all filled, far to near, in colour depth + 75 (DAC entries 1 to 150, a ramp of brown), so
 * through the open sides the far faces show.
 *
 * Port notes: 3DHOLESH by Bas van Gaalen; the fill and the sort are copies of his units'. Its
 * cosine is its sine table read 192 entries on, modulo 255, not 256.
 */
class holed_hexagon final : public screen_effect {
public:
    holed_hexagon();

    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 64·sin φ + 200·x / (200 - z), over rings (x² + y²) mod 104";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "3DHOLESH: a hexagonal solid open on two sides, turning over rings, all its faces filled "
               "far to near.";
    }

private:
    void frame() override;


    std::array <std::uint8_t, screen_pixel_count> m_page{};
    quad_filler m_polygon = quad_filler::unclipped();
    byte_angles m_angles{0, 0, 40};
};

holed_hexagon::holed_hexagon()
    : screen_effect(mode_13h, frame_start::keep) {
    for (int i = 1; i <= 150; ++i) {
        screen().set_palette_color(i, dac_color(30 + i / 6, 20 + i / 7, 10 + i / 7));
    }
    for (int i = 1; i <= 104; ++i) {
        screen().set_palette_color(150 + i, dac_color(0, 20 + i / 4, 30 + i / 5));
    }
    for (std::size_t y = 0; y < screen_height; ++y) {
        for (std::size_t x = 0; x < screen_width; ++x) {
            const auto squares = static_cast <std::uint16_t>(x * x + y * y);
            m_page[y * screen_width + x] = static_cast <std::uint8_t>(151 + squares % 104);
        }
    }
}

void holed_hexagon::frame() {
    std::ranges::copy(m_page, screen().pixels().begin());
    const trig_tables& tables = wrapped_cosine_tables();
    std::array <int, 12> screen_x{};
    std::array <int, 12> screen_y{};
    std::array <int, 12> z{};
    const neutrino::point centre = screen().centre();
    for (std::size_t n = 0; n < hexagon_ring_points.size(); ++n) {
        const euler::vec3i r = rotate_by_tables(hexagon_ring_points[n], m_angles, tables);
        z[n] = r.z() + tables.cosine[m_angles.x] / 3;
        const neutrino::point s = perspective_project({r.x(), r.y(), z[n]}, eye_distance);
        screen_x[n] = centre.x + tables.sine[m_angles.x] / 2 - s.x;
        screen_y[n] = centre.y - s.y;
    }
    for (const face_depth& f : sort_faces(hexagon_ring_faces, z)) {
        const auto& p = hexagon_ring_faces[f.face];
        m_polygon.fill(screen().pixels(), {screen_x[p[0]], screen_x[p[1]], screen_x[p[2]], screen_x[p[3]]},
                       {screen_y[p[0]], screen_y[p[1]], screen_y[p[2]], screen_y[p[3]]},
                       static_cast <std::uint8_t>(f.depth + 75));
    }
    m_angles.advance(2, 3, -4);
}

} // namespace

std::unique_ptr <effect_base> make_holed_hexagon() {
    return std::make_unique <holed_hexagon>();
}

} // namespace demoscene
