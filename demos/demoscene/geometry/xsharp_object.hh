#pragma once

#include "fixed_math.hh"
#include "../runtime/x86_conversion.hh"

#include <neutrino/geometry_types.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace demoscene {

/// Xform in Michael Abrash's X-Sharp: three rows of a turn in 16.16 and, last in each, the
/// translation.
using xsharp_transform = std::array <std::array <std::int32_t, 4>, 3>;

/// The transform that leaves a point where it is.
inline constexpr xsharp_transform xsharp_identity{{{65536, 0, 0, 0}, {0, 65536, 0, 0}, {0, 0, 65536, 0}}};

/// DOUBLE_TO_FIXED: @p x · 65536 + 0.5 converted to 32 bits as x86 converts it (x86_int()): toward
/// 0, so a negative @p x is not rounded but truncated up, −1 being −65535; no number, or one past
/// 32 bits, is the lowest.
[[nodiscard]] constexpr std::int32_t xsharp_fixed(double x) noexcept {
    return x86_int(x * 65536.0 + 0.5);
}

/**
 * @brief CosSin: the cosine and the sine of @p tenths tenths of a degree, in 16.16.
 *
 * The angle, in 16 bits, is taken into 0 to 3600 by whole turns; each quadrant reads COSTABLE's
 * 901 cosines of 0 to 90 degrees, the sine as the cosine of 90 degrees less the angle. The table
 * is worked out as GENCOS worked it out at 10 steps a degree: the angle summed up a step at a
 * time, pi/1800 in doubles, each cosine xsharp_fixed().
 */
[[nodiscard]] fixed_angle xsharp_cos_sin(int tenths);

/// XformVec: @p v transformed by @p m, each product fixed_multiply_rounded(), the row's sum and
/// the translation wrapping in 32 bits.
[[nodiscard]] fixed_vector xsharp_transform_point(const xsharp_transform& m, const fixed_vector& v) noexcept;

/// ConcatXforms: @p first times @p second, as XformVec works out each row: @p second applied
/// first.
[[nodiscard]] xsharp_transform xsharp_concat(const xsharp_transform& first, const xsharp_transform& second) noexcept;

/// SetSpotDirection: the way back to a spotlight whose rays run along @p rays, in view space:
/// @p rays made length 1 in doubles, each coordinate xsharp_fixed(), transformed by
/// @p world_to_view (xsharp_transform_point()) and negated, in 32 bits.
/// @throws std::invalid_argument for rays of no length.
[[nodiscard]] fixed_vector xsharp_spot_direction(const fixed_vector& rays, const xsharp_transform& world_to_view);

/// AppendRotationX: @p m turned by @p tenths tenths of a degree about x, its rows y and z worked
/// out again from xsharp_cos_sin(), each product fixed_multiply_rounded(), the negated sine
/// negated before its products; the translation stays.
void xsharp_rotate_x(xsharp_transform& m, int tenths);
/// AppendRotationY: as xsharp_rotate_x(), about y, its rows x and z.
void xsharp_rotate_y(xsharp_transform& m, int tenths);
/// AppendRotationZ: as xsharp_rotate_x(), about z, its rows x and y.
void xsharp_rotate_z(xsharp_transform& m, int tenths);

/// A face of an X-Sharp object: its vertices, and the end of its unit normal, which starts at
/// its first vertex.
struct xsharp_face {
    int normal_end = 0;                 ///< the vertex the face's unit normal ends at
    int corners = 0;                    ///< 3 or 4
    std::array <int, 4> corner{};       ///< its vertices, in order round it
};

/// An object's vertices, the unit normals' ends last, and its faces.
struct xsharp_mesh {
    std::vector <fixed_vector> vertices;
    std::size_t real_vertices = 0;      ///< how many vertices, from the first, are projected
    std::vector <xsharp_face> faces;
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
 * doubles, as GENBALL turned its 4x4 matrices, then each coordinate xsharp_fixed(). GENBALL counts
 * two vertices more as projected than the ball has, so the first two normals' ends are projected
 * too.
 *
 * @throws std::invalid_argument for a radius of 0, whose faces have no normals, or fewer than 2
 *         bands.
 */
[[nodiscard]] xsharp_mesh xsharp_ball(int radius, int bands);

/// An X-Sharp object (PObject): its mesh, where it is, and its vertices as last transformed.
struct xsharp_object {
    xsharp_mesh mesh;
    xsharp_transform to_world = xsharp_identity;    ///< XformToWorld
    xsharp_transform to_view = xsharp_identity;     ///< XformToView
    std::vector <fixed_vector> in_view;             ///< XformedVertexList: every vertex
    std::vector <neutrino::point> on_screen;        ///< ScreenVertexList: the projected vertices
};

/**
 * @brief XformAndProjectPObject: the object's vertices transformed into view space, and those
 *        projected shown on the 320x240 screen.
 *
 * The object's to_view is @p world_to_view times its to_world (xsharp_concat()); every vertex is
 * transformed by it, and each projected one shows at x · −320 / z, worked out as
 * fixed_multiply_rounded(fixed_divide(x, z), xsharp_fixed(−320)), its 0.5 added and floored,
 * taken to 16 bits, plus 160, and at y likewise, negated, plus 120, in 16 bits.
 *
 * @throws std::invalid_argument for a mesh with more vertices projected than it has.
 * @throws std::domain_error where the 386's division traps (fixed_divide()), for a vertex at z 0
 *         or one more than 32767 times as far across as it is deep.
 */
void transform_and_project_xsharp_object(xsharp_object& object, const xsharp_transform& world_to_view);

} // namespace demoscene
