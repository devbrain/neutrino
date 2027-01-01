#pragma once

#include "pixels.hh"

#include <neutrino/geometry_types.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point_ops.hh>
#include <euler/math/basic.hh>
#include <euler/vector/vector.hh>
#include <euler/vector/vector_ops.hh>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

/**
 * The effects' surfaces: a sphere shaded by its normals, Blinn-Phong lighting of a surface seen
 * from the front and a ball lit by it, a floor in perspective below a horizon, a map of heights
 * that repeats, and a hash of a pixel's place for a texture's grain.
 */
namespace demoscene {

/// A hash of the place (@p x, @p y), every bit of it mixed: a texture's grain, its tiles, or
/// stars scattered over a screen (`coordinate_hash(x, y) % 1000 < 4`: about one pixel in 250).
[[nodiscard]] constexpr std::uint32_t coordinate_hash(int x, int y) noexcept {
    std::uint32_t h = static_cast <std::uint32_t>(x) * 73856093u ^ static_cast <std::uint32_t>(y) * 19349663u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

/// Each pixel of @p area on @p grid inside the ellipse of @p radii about @p centre takes
/// `colour_of(n)`, in shade_pixels()' order; the other pixels are left as they are. n's x and y are
/// ((x, y) - centre) / radii, its z sqrt(1 - their squared length): the unit normal of a sphere
/// (an ellipsoid for unequal radii) seen from the front, z toward the viewer.
template <pixel_grid G, typename F>
    requires std::same_as <std::invoke_result_t <F&, const euler::vec3 <float>&>, std::uint8_t>
void shade_sphere(const G& grid, const neutrino::rect& area, euler::point2 <float> centre, euler::vec2 <float> radii,
                  F&& colour_of) {
    shade_pixels(grid, area, [&](int x, int y) -> std::optional <std::uint8_t> {
        const euler::point2 <float> p{static_cast <float>(x), static_cast <float>(y)};
        const euler::vec2 <float> d = (p - centre) / radii;
        const float r2 = euler::length_squared(d);
        if (r2 > 1.0f) {
            return std::nullopt;
        }
        return colour_of(euler::vec3 <float>{d.x(), d.y(), euler::sqrt(1.0f - r2)});
    });
}

/// The lighting of a surface seen from the front, the viewer on +z.
struct blinn_phong_params {
    euler::vec3 <float> light{0.0f, 0.0f, 1.0f};  ///< toward the light, used as given: not normalised
    float ambient = 0.0f;
    float diffuse = 1.0f;
    float specular = 0.0f;
    float exponent = 1.0f;
};

/// saturate(ambient + diffuse * max(0, n·L) + specular * max(0, n·H / |H|)^exponent), with L the
/// light and the half vector H = L + (0, 0, 1), summed in that order.
[[nodiscard]] float blinn_phong(const euler::vec3 <float>& n, const blinn_phong_params& params) noexcept;

/// A lit ball on @p grid, the ellipse of @p radii about @p centre: each pixel inside is
/// @p base + blinn_phong(n, @p light) · @p entries, the product cut toward 0, n the sphere's
/// normal there (shade_sphere()). Nothing is drawn for a radius below 1.
template <pixel_grid G>
void shade_ball(const G& grid, euler::point2 <int> centre, euler::vec2 <float> radii, const blinn_phong_params& light,
                std::uint8_t base, float entries) {
    const auto across = static_cast <int>(radii.x());
    const auto down = static_cast <int>(radii.y());
    if (across <= 0 || down <= 0) {
        return;
    }
    const euler::point2 <float> middle{static_cast <float>(centre.x), static_cast <float>(centre.y)};
    shade_sphere(grid, neutrino::rect{centre.x - across, centre.y - down, 2 * across + 1, 2 * down + 1}, middle,
                 radii, [&light, base, entries](const euler::vec3 <float>& n) {
        return static_cast <std::uint8_t>(base + static_cast <int>(blinn_phong(n, light) * entries));
    });
}

/// A floor below a horizon, seen in perspective: row y lies at depth / (y - horizon + 1).
struct floor_params {
    int horizon = 100;                         ///< the floor's first row, the horizon itself
    int centre_x = 160;                        ///< the vanishing point's column
    float depth = 160.0f;                      ///< the depth of the floor's first row
    euler::vec2 <float> scale{0.08f, 0.25f};   ///< u = (x - centre_x) · z · scale.x, v = z · scale.y
};

/// A pixel's place on a floor: its texture coordinates and the depth z of its row.
struct floor_point {
    euler::vec2 <float> uv;
    float depth;
};

/// The floor under pixel (@p x, @p y), on the horizon's row or below it.
[[nodiscard]] floor_point floor_uv(int x, int y, const floor_params& params) noexcept;

/// Heights on a square of size by size cells that repeats in both directions, all 0 at first.
class height_map {
public:
    static constexpr int size = 256;

    height_map();

    /// The cell (@p x & 255, @p y & 255): any cell of the plane, in the square's repeats.
    [[nodiscard]] std::uint8_t& at(int x, int y) noexcept { return m_cells[index(x, y)]; }
    [[nodiscard]] std::uint8_t at(int x, int y) const noexcept { return m_cells[index(x, y)]; }
    /// The cells row after row, size a row.
    [[nodiscard]] std::span <std::uint8_t> cells() noexcept { return m_cells; }

    /// The height of the cell under @p p: at(floor(p.x), floor(p.y)).
    [[nodiscard]] std::uint8_t nearest(euler::point2 <float> p) const noexcept;
    /// Bilinear between the four cells from the one under @p p, its coordinates wrapped into the
    /// square by euler::mod: the rows mixed along x first, then the two rows along y.
    [[nodiscard]] float bilinear(euler::point2 <float> p) const noexcept;

private:
    [[nodiscard]] static std::size_t index(int x, int y) noexcept {
        return static_cast <std::size_t>((y & (size - 1)) * size + (x & (size - 1)));
    }

    std::vector <std::uint8_t> m_cells;
};

/// Fills @p map by midpoint displacement in diamond and square steps, its cells wrapping round
/// the square's edges: cell (0, 0) is @p corner; then for steps of size, size / 2, ..., 2 cells,
/// the middle of each square of the step, and then the middle of each of their edges, becomes
/// the mean of the four cells half a step away plus (random() - 0.5) times the step's roughness,
/// kept within 0 to 255 and truncated. The first step's roughness is @p roughness, each next
/// one @p decay times the one before. @p random gives a value from 0 to 1 at each call, made
/// cell by cell, row by row, the squares' middles before the edges'.
void fill_fractal(height_map& map, std::uint8_t corner, float roughness, float decay,
                  const std::function <float()>& random);

} // namespace demoscene
