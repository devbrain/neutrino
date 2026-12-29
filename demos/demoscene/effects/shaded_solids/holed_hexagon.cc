#include "solids.hh"
#include "../../geometry/depth_sort.hh"
#include "../../geometry/meshes.hh"
#include "../../geometry/u3d.hh"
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
 * @brief 3DHOLESH by Bas van Gaalen: 3DHEXASH's solid with two opposite sides left open,
 *        turning over a background of rings, every face filled far to near.
 *
 * The background is a page of its own, (x² + y²) mod 104 over DAC entries 151 to 254, a ramp of
 * teal; the squares are summed in Pascal's 16-bit words, so they wrap past 65535 and the rings
 * jump. Each frame the program copies the page to its screen, turns the solid's corners (its cosine
 * is its sine table read 192 entries on, modulo 255, not 256), moves them with the first angle (by
 * 64·sin across and by -43·cos in depth), projects them through an eye 200 units away, sorts the
 * eight faces by the mean depth of their corners and fills them all, far to near, in colour
 * depth + 75 (DAC entries 1 to 150 a ramp of brown); through the open sides the far faces show. The
 * fill is quad_filler's unclipped one, the sort u_3d's quicksort, both copied into the program.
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

    static constexpr int dist = 200;

    std::array <std::uint8_t, screen_pixel_count> m_page{};
    quad_filler m_polygon = quad_filler::unclipped();
    std::uint8_t m_phix = 0;
    std::uint8_t m_phiy = 0;
    std::uint8_t m_phiz = 40;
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
    const u3d_tables& tables = wrapped_cos_tables();
    std::array <int, 12> xp{};
    std::array <int, 12> yp{};
    std::array <int, 12> z{};
    for (std::size_t n = 0; n < bas_hexagon_points.size(); ++n) {
        const auto& [px, py, pz] = bas_hexagon_points[n];
        const euler::vec3i r = u3d_rotate({px, py, pz}, {m_phix, m_phiy, m_phiz}, tables);
        z[n] = r.z() + tables.cosine[m_phix] / 3;
        const neutrino::point s = u3d_project({r.x(), r.y(), z[n]}, dist);
        xp[n] = 160 + tables.sine[m_phix] / 2 - s.x;
        yp[n] = 100 - s.y;
    }
    for (const face_depth& f : sort_faces(bas_hexagon_faces, z)) {
        const auto& p = bas_hexagon_faces[f.face];
        m_polygon.fill(screen().pixels(), {xp[p[0]], xp[p[1]], xp[p[2]], xp[p[3]]},
                       {yp[p[0]], yp[p[1]], yp[p[2]], yp[p[3]]}, static_cast <std::uint8_t>(f.depth + 75));
    }
    m_phix = static_cast <std::uint8_t>(m_phix + 2);
    m_phiy = static_cast <std::uint8_t>(m_phiy + 3);
    m_phiz = static_cast <std::uint8_t>(m_phiz - 4);
}

} // namespace

std::unique_ptr <effect_base> make_holed_hexagon() {
    return std::make_unique <holed_hexagon>();
}

} // namespace demoscene
