#pragma once

#include "fixed16.hh"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace demoscene {

/// A corner of an object of Daniel Vollmer's 3D engine (TEX, TEX3 and their 3D version), its
/// Point record.
struct fixed_point_corner {
    fixed_vector position;              ///< OrgPoints: where it is made
    fixed_vector normal;                ///< PNormals: its faces' normals averaged, made length 1
    fixed_vector turned;                ///< Temp: the position turned
    fixed_vector turned_normal;         ///< PointNormals: the normal turned
    std::uint16_t environment_x = 0;    ///< EnvCos: where the turned normal reads the environment
    std::uint16_t environment_y = 0;
    std::int16_t x = 0;                 ///< Coords: where it shows, and its depth
    std::int16_t y = 0;
    std::int16_t z = 0;
};

/// A face of an object, its Poly record.
struct fixed_point_face {
    int corners = 0;                            ///< NumEdg: 3 or 4
    std::array <std::uint16_t, 4> corner{};     ///< Data: its points, counted from 0, in order
    fixed_vector normal;                        ///< OriginNormal: made length 1
    fixed_vector turned_normal;                 ///< Normal: the normal turned
};

/// An object: its points and its faces, which name them.
struct fixed_point_object {
    std::vector <fixed_point_corner> points;
    std::vector <fixed_point_face> faces;
};

/// The view TransPunkte projects through: the object's record's offsets.
struct fixed_point_view {
    std::int16_t x = 160;                       ///< XOffs, YOffs: the screen's centre
    std::int16_t y = 100;
    std::int32_t x_3d = 0;                      ///< XOffs3D, YOffs3D, ZOffs3D: the object's place
    std::int32_t y_3d = 0;
    std::int32_t z_3d = 40 * 65536;
    std::int32_t distance = 128;                ///< Dist
};

/**
 * @brief An object from a .666 file, as ReadObj reads it, its normals worked out.
 *
 * The file holds the number of points and of faces, two words, a check word, the two's exclusive
 * or with its bytes swapped, then each point's x, y and z, three 16.16 LongInts, and each face's
 * number of corners, a byte, then four words, its points counted from 1.
 *
 * @throws std::invalid_argument for a file too short, a check word that does not match, a face
 *         with other than 3 or 4 corners or with a point the file does not have, and for a point
 *         in no face or in more than 15, where InitArrays fails.
 * @throws std::domain_error where the 386's division traps in making a normal length 1
 *         (fixed_divide(), fixed_sqrt()), as for one whose squares' sum wraps to a small
 *         negative number; the shipped files' never do.
 */
[[nodiscard]] fixed_point_object read_666_object(std::span <const std::uint8_t> file);

/// MakeCube: the cube the programs make for their C answer, 24 across, its normals worked out.
[[nodiscard]] fixed_point_object fixed_point_cube();

/// sint and cost: 65535 times the sine and the cosine of @p a 512ths of a turn, −511 to 511, as
/// the programs work them out at their start in Turbo Pascal's software Reals, rounded.
/// @throws std::out_of_range for @p a outside −511 to 511.
[[nodiscard]] fixed_angle sine_cosine_512ths(int a);

/// SetMatrix: fixed_turn() by @p a, @p b and @p c 512ths of a turn, through sine_cosine_512ths().
/// @throws as sine_cosine_512ths().
[[nodiscard]] fixed_matrix turn_by_512ths(int a, int b, int c);

/// RotierePunkte, three times: each point's position and normal and each face's normal turned
/// by @p by (fixed_rotate()).
void rotate_fixed_point_object(fixed_point_object& object, const fixed_matrix& by);

/**
 * @brief TEX3's wobble, and 3D/TEX's Wobble answer: each turned point moved and its turned normal
 *        bent by sines of the pass and of its number.
 *
 * For the point counted from 1 as c, on the program's @p pass counted from 0, with sin and cos
 * sine_cosine_512ths()'s, the angles in 512ths of a turn taken modulo 512: x gains sin(64·pass +
 * 128c), y cos(32·pass + 64c) and z 2·sin(64·pass + 128c), wrapping in 32 bits; the normal's x
 * gains u = sin(8·pass + 128c)/4, rounded toward 0, and its y loses it, each then held to −65535
 * to 65535.
 */
void wobble_fixed_point_object(fixed_point_object& object, std::uint32_t pass);

/**
 * @brief TransPunkte and CalcEnvCos: where each turned point shows, its depth, and where its
 *        normal reads the environment.
 *
 * x shows at (x + x_3d) · distance / (z + z_3d) plus @p view's x, in 16 bits: the product's low
 * 32 bits, as IMUL keeps them, under the sign of x + x_3d, the quotient rounded toward 0; y
 * likewise. The depth is the turned z shifted down 6 bits, unsigned, in 16 bits. The
 * environment's x and y are the turned normal's plus 65535, shifted down 2 bits, unsigned.
 *
 * @throws std::domain_error where the 386's division traps (fixed_quotient()).
 */
void project_fixed_point_object(fixed_point_object& object, const fixed_point_view& view);

} // namespace demoscene
