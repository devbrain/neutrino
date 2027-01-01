#pragma once

#include "fixed16.hh"
#include "../runtime/x86_conversion.hh"

#include <neutrino/geometry_types.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace demoscene::xsharp {

/// Xform in Michael Abrash's X-Sharp: three rows of a turn in 16.16 and, last in each, the
/// translation.
using transform = std::array <std::array <std::int32_t, 4>, 3>;

/// The transform that leaves a point where it is.
inline constexpr transform identity{{{65536, 0, 0, 0}, {0, 65536, 0, 0}, {0, 0, 65536, 0}}};

/// DOUBLE_TO_FIXED: @p x · 65536 + 0.5 converted to 32 bits as x86 converts it (x86_int()): toward
/// 0, so a negative @p x is not rounded but truncated up, −1 being −65535; no number, or one past
/// 32 bits, is the lowest. to_fixed16() (geometry/fixed16.hh) converts a float without the 0.5.
[[nodiscard]] constexpr std::int32_t to_fixed(double x) noexcept {
    return x86_int(x * 65536.0 + 0.5);
}

/**
 * @brief CosSin: the cosine and the sine of @p tenths tenths of a degree, in 16.16.
 *
 * The angle, in 16 bits, is taken into 0 to 3600 by whole turns; each quadrant reads COSTABLE's
 * 901 cosines of 0 to 90 degrees, the sine as the cosine of 90 degrees less the angle. The table
 * is worked out as GENCOS worked it out at 10 steps a degree: the angle summed up a step at a
 * time, pi/1800 in doubles, each cosine to_fixed().
 */
[[nodiscard]] fixed_angle cos_sin(int tenths);

/// XformVec: @p v transformed by @p m, each product fixed_multiply_rounded(), the row's sum and
/// the translation wrapping in 32 bits.
[[nodiscard]] fixed_vector transform_point(const transform& m, const fixed_vector& v) noexcept;

/// ConcatXforms: @p first times @p second, as XformVec works out each row: @p second applied
/// first.
[[nodiscard]] transform concat(const transform& first, const transform& second) noexcept;

/// SetSpotDirection: the way back to a spotlight whose rays run along @p rays, in view space:
/// @p rays made length 1 in doubles, each coordinate to_fixed(), transformed by
/// @p world_to_view (transform_point()) and negated, in 32 bits.
/// @throws std::invalid_argument for rays of no length.
[[nodiscard]] fixed_vector spot_direction(const fixed_vector& rays, const transform& world_to_view);

/// AppendRotationX: @p m turned by @p tenths tenths of a degree about x, its rows y and z worked
/// out again from cos_sin(), each product fixed_multiply_rounded(), the negated sine
/// negated before its products; the translation stays.
void rotate_x(transform& m, int tenths);
/// AppendRotationY: as rotate_x(), about y, its rows x and z.
void rotate_y(transform& m, int tenths);
/// AppendRotationZ: as rotate_x(), about z, its rows x and y.
void rotate_z(transform& m, int tenths);

/// A face of an X-Sharp object: its vertices, and the end of its unit normal, which starts at
/// its first vertex.
struct face {
    int normal_end = 0;                 ///< the vertex the face's unit normal ends at
    int corners = 0;                    ///< 3 or 4
    std::array <int, 4> corner{};       ///< its vertices, in order round it
};

/// An object's vertices, the unit normals' ends last, and its faces.
struct mesh {
    std::vector <fixed_vector> vertices;
    std::size_t real_vertices = 0;      ///< how many vertices, from the first, are projected
    std::vector <face> faces;
};

/**
 * @brief The ball GENBALL makes for @p radius and @p bands, as DEMO1's BALVERT0.INC holds it
 *        for 25 and 6: 2·bands² faces round the y axis, those at the poles triangles.
 *
 * The top vertex is (0, radius, 0); each band's vertices are the band before's first turned
 * pi/bands about z, then each turned on by pi/bands about y, 2·bands of them; the bottom vertex is
 * (0, −radius, 0). Each face's unit normal ends at its first vertex v plus v less the cross
 * product of its edges from v to its second vertex and to its last, made length 1, the normals
 * of the top band's faces first, then each band's down to the bottom. All of it is worked out in
 * doubles, as GENBALL turned its 4x4 matrices, then each coordinate to_fixed(). GENBALL counts
 * two vertices more as projected than the ball has, so the first two normals' ends are projected
 * too.
 *
 * @throws std::invalid_argument for a radius of 0, whose faces have no normals, or fewer than 2
 *         bands.
 */
[[nodiscard]] mesh ball(int radius, int bands);

/// An X-Sharp object (PObject): its mesh, where it is, and its vertices as last transformed.
struct object {
    xsharp::mesh mesh;
    transform to_world = identity;                  ///< XformToWorld
    transform to_view = identity;                   ///< XformToView
    std::vector <fixed_vector> in_view;             ///< XformedVertexList: every vertex
    std::vector <neutrino::point> on_screen;        ///< ScreenVertexList: the projected vertices
};

/**
 * @brief XformAndProjectPObject: the object's vertices transformed into view space, and those
 *        projected shown on the 320x240 screen.
 *
 * The object's to_view is @p world_to_view times its to_world (concat()); every vertex is
 * transformed by it, and each projected one shows at x · −320 / z, worked out as
 * fixed_multiply_rounded(fixed_divide(x, z), to_fixed(−320)), its 0.5 added and floored,
 * taken to 16 bits, plus 160, and at y likewise, negated, plus 120, in 16 bits.
 *
 * @throws std::invalid_argument for a mesh with more vertices projected than it has.
 * @throws std::domain_error where the 386's division traps (fixed_divide()), for a vertex at z 0
 *         or one more than 32767 times as far across as it is deep.
 */
void transform_and_project(object& object, const transform& world_to_view);

} // namespace demoscene::xsharp
