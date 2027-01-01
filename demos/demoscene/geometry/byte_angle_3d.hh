#pragma once

#include <neutrino/geometry_types.hh>

#include <euler/vector/vector.hh>

#include <array>
#include <cstdint>

/**
 * Bas van Gaalen's integer 3D: his u_3d unit, his THREEDEE unit, and the turns and projections
 * his programs carry in their own code. A turn is 256 steps of a byte, the tables' 1 is 128, and
 * every division truncates, as Pascal's div does; the products of the programs' coordinates and
 * the tables stay far inside Pascal's 16 bits, so they are ints here.
 */
namespace demoscene {

inline constexpr int trig_table_one = 128;  ///< the tables' 1: u_3d's divd
inline constexpr int eye_distance = 200;    ///< u_3d's dist, the eye's distance from the screen

/// A table of a byte angle's sine or cosine, in 128ths.
using trig_table = std::array <int, 256>;

/// round(sin(i·π/128)·128), halves away from 0, as Pascal's round.
[[nodiscard]] const trig_table& sine_table_128();

/// round(cos(i·π/128)·128), halves away from 0.
[[nodiscard]] const trig_table& cosine_table_128();

/// @p table with each entry negated.
[[nodiscard]] trig_table negated(const trig_table& table) noexcept;

/// The cosine many of Bas's programs read off their sine table, three quarters of a turn on,
/// which is the cosine negated: @p sine[(i + 192) mod 255]. The table has 256 entries and the
/// read wraps at 255, so from step 63 on it gives the entry a step later than the turn's.
[[nodiscard]] int wrapped_cosine(const trig_table& sine, std::uint8_t i) noexcept;

/// The sine and cosine a program turns its points by.
struct trig_tables {
    trig_table sine;
    trig_table cosine;
};

/// u_3d's tables, its stab and ctab: the sine and the cosine both negated.
[[nodiscard]] const trig_tables& negated_trig_tables();

/// THREEDEE's tables, which 3DCUBE and 3DL4A carry too: the sine, and the cosine negated.
[[nodiscard]] const trig_tables& negated_cosine_tables();

/// The tables of 3DCUBESH, 3DHOLESH and ROT2: the sine, and wrapped_cosine of it.
[[nodiscard]] const trig_tables& wrapped_cosine_tables();

/// Byte angles about the three axes.
struct byte_angles {
    std::uint8_t x = 0;
    std::uint8_t y = 0;
    std::uint8_t z = 0;

    /// Each angle moved on by its step, round 256, as the programs' byte angles wrap.
    constexpr void advance(int dx, int dy, int dz) noexcept {
        x = static_cast <std::uint8_t>(x + dx);
        y = static_cast <std::uint8_t>(y + dy);
        z = static_cast <std::uint8_t>(z + dz);
    }
};

/// u_3d's rotate: turns @p p by a.y about the y axis, then by a.z about z, then by a.x about x,
/// dividing by 128 at each stage. With negated_trig_tables() the tables' signs cancel in pairs, so
/// angle 0 leaves the point where it is.
[[nodiscard]] euler::vec3i rotate_by_tables(const euler::vec3i& p, byte_angles a, const trig_tables& tables) noexcept;

/// u_3d's rrotate: rotate's turns in reals, by the unit's tables of the cosine and the sine over
/// 255 steps of a turn, neither negated nor scaled, so with no division. The tables hold 256
/// entries: step 255 is a whole turn, as step 0 is. The unit's reals are Pascal's 6-byte ones;
/// in double, 3D_TMAP1's corners round to the same pixels as in them.
[[nodiscard]] euler::vec3d rotate_in_reals(const euler::vec3d& p, byte_angles a) noexcept;

/// A corner of the cubes of 3D_TMAP1 and 3D_TMAP3 on the screen, and its shade.
struct shaded_corner {
    neutrino::point screen{};
    int shade = 0;
};

/// The projection 3D_TMAP1 and 3D_TMAP3 carry in their own code, of a corner @p r turned by
/// rotate_in_reals: the shade is 15 + round(z / 1.2), and the corner lands at @p centre +
/// (round(x·depth / (z + 60)), round(y·depth·0.8333 / (z + 60))), its y squeezed by 0.8333, the
/// programs' number, not 5/6. Pascal's round takes halves away from 0.
[[nodiscard]] shaded_corner project_shaded_corner(const euler::vec3d& r, int depth, neutrino::point centre) noexcept;

/// u_3d's conv3dto2d, moved to @p centre: projects @p p through an eye @p distance away,
/// x·distance / (z - distance) and y likewise, so a point with a larger z is nearer and the
/// screen's axes come out mirrored; (-1, -1) where z is the distance. The programs that carry
/// the projection in their own code take their centre less this, which is their
/// (-x·distance) / (z - distance): Pascal's div truncates, so the two agree.
[[nodiscard]] neutrino::point perspective_project(const euler::vec3i& p, int distance = eye_distance,
                                                  neutrino::point centre = {}) noexcept;

/// Whether the triangle @p a, @p b, @p c faces the viewer: u_3d's checkfront is false,
/// (c.x - a.x)·(b.y - a.y) - (b.x - a.x)·(c.y - a.y), in Pascal's 16 bits, not above 0.
[[nodiscard]] bool faces_front(neutrino::point a, neutrino::point b, neutrino::point c) noexcept;

} // namespace demoscene
