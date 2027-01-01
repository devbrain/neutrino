#pragma once

#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <span>

/**
 * The meshes several of the ported programs share, Bas van Gaalen's and Jeroen Bouwens's on Bas's
 * units, their corners counted from 0 where the programs count from 1, and the shape of a mesh:
 * its points, and its faces by their points; and the solids the gallery's own effects share, in
 * floats.
 */
namespace demoscene {

/// A mesh's point: integer x, y and z.
using mesh_point = euler::vec3i;

/// A face: its corners' indices into the mesh's points.
template <std::size_t Corners>
using mesh_face = std::array <std::size_t, Corners>;

/// A mesh: its points, and its faces by their points.
template <std::size_t Corners>
struct mesh {
    std::span <const mesh_point> points;
    std::span <const mesh_face <Corners>> faces;
};

using quad_mesh = mesh <4>;
using triangle_mesh = mesh <3>;

/// The cube of 3DCUBE, 3DCUBESH and 3D_13H: 60 units a side, about the origin.
inline constexpr std::array <mesh_point, 8> cube_60_points{{
    {-30, -30, -30}, {-30, -30, 30}, {30, -30, 30}, {30, -30, -30}, {-30, 30, -30}, {-30, 30, 30},
    {30, 30, 30}, {30, 30, -30}}};
/// Its six faces, which 3D_FCUBE's smaller cube and 3D_13H's bar and triangle share.
inline constexpr std::array <mesh_face <4>, 6> cube_faces{{
    {0, 4, 5, 1}, {0, 3, 7, 4}, {0, 1, 2, 3}, {4, 5, 6, 7}, {7, 6, 2, 3}, {1, 2, 6, 5}}};
inline constexpr quad_mesh cube_60{cube_60_points, cube_faces};
/// 3D_FCUBE's smaller cube: cube_60's corners at ±20.
inline constexpr std::array <mesh_point, 8> cube_40_points{{
    {-20, -20, -20}, {-20, -20, 20}, {20, -20, 20}, {20, -20, -20}, {-20, 20, -20}, {-20, 20, 20},
    {20, 20, 20}, {20, 20, -20}}};

/// The hexagonal ring of 3DHEXASH, 3DHOLESH and 3D_13H's deca: twelve points.
inline constexpr std::array <mesh_point, 12> hexagon_ring_points{{
    {-20, -20, 30}, {20, -20, 30}, {40, -40, 0}, {20, -20, -30}, {-20, -20, -30}, {-40, -40, 0},
    {-20, 20, 30}, {20, 20, 30}, {40, 40, 0}, {20, 20, -30}, {-20, 20, -30}, {-40, 40, 0}}};
/// Its eight faces, those of 3DHOLESH and 3D_13H; 3DHEXASH closes it with ten of its own.
inline constexpr std::array <mesh_face <4>, 8> hexagon_ring_faces{{
    {1, 2, 8, 7}, {9, 8, 2, 3}, {10, 4, 5, 11}, {6, 11, 5, 0}, {0, 1, 2, 5}, {5, 2, 3, 4},
    {6, 7, 8, 11}, {11, 8, 9, 10}}};
inline constexpr quad_mesh hexagon_ring{hexagon_ring_points, hexagon_ring_faces};

/// The letters L, 4 and A of 3DL4A and 3D_13H, flat on z = 0.
inline constexpr std::array <mesh_point, 28> letters_l4a_points{{
    {-50, -25, 0}, {-20, -25, 0}, {-20, -15, 0}, {-40, -15, 0}, {-40, 25, 0}, {-50, 25, 0},
    {-10, -25, 0}, {0, -25, 0}, {0, 25, 0}, {-10, 25, 0}, {-8, 5, 0}, {-20, 5, 0}, {-20, 25, 0},
    {-30, 25, 0}, {-30, -5, 0}, {-8, -5, 0}, {10, -25, 0}, {20, -25, 0}, {18, -5, 0}, {32, -5, 0},
    {30, -25, 0}, {40, -25, 0}, {40, 25, 0}, {10, 25, 0}, {18, 5, 0}, {32, 5, 0}, {30, 15, 0},
    {20, 15, 0}}};
/// Their nine faces.
inline constexpr std::array <mesh_face <4>, 9> letters_l4a_faces{{
    {0, 1, 2, 3}, {0, 3, 4, 5}, {6, 7, 8, 9}, {14, 15, 10, 11}, {14, 11, 12, 13}, {16, 17, 27, 23},
    {27, 26, 22, 23}, {20, 21, 22, 26}, {18, 19, 25, 24}}};
inline constexpr quad_mesh letters_l4a{letters_l4a_points, letters_l4a_faces};

/// The cube of Jeroen Bouwens's 3D_TMAP1 and 3D_TMAP3: 20 units a side, about the origin.
inline constexpr std::array <mesh_point, 8> triangulated_cube_20_points{{
    {10, 10, 10}, {-10, 10, 10}, {-10, -10, 10}, {10, -10, 10}, {10, 10, -10}, {-10, 10, -10},
    {-10, -10, -10}, {10, -10, -10}}};
/// Two triangles a face.
inline constexpr std::array <mesh_face <3>, 12> triangulated_cube_20_faces{{
    {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7},
    {2, 1, 0}, {2, 0, 3}, {4, 5, 6}, {4, 6, 7}}};
inline constexpr triangle_mesh triangulated_cube_20{triangulated_cube_20_points, triangulated_cube_20_faces};

// The gallery's own solids, about the origin

/// A cube 90 units a side.
inline constexpr std::array <euler::vec3 <float>, 8> cube_90_points{{
    {-45, -45, -45}, {45, -45, -45}, {45, 45, -45}, {-45, 45, -45},
    {-45, -45, 45}, {45, -45, 45}, {45, 45, 45}, {-45, 45, 45}}};
/// Its six faces: z = -45, z = 45, x = -45, x = 45, y = -45 and y = 45.
inline constexpr std::array <mesh_face <4>, 6> cube_90_faces{{
    {0, 1, 2, 3}, {5, 4, 7, 6}, {4, 0, 3, 7}, {1, 5, 6, 2}, {4, 5, 1, 0}, {3, 2, 6, 7}}};

/// An octahedron, its corners 65 from the middle on each axis.
inline constexpr std::array <euler::vec3 <float>, 6> octahedron_65_points{{
    {0, -65, 0}, {65, 0, 0}, {0, 0, 65}, {-65, 0, 0}, {0, 0, -65}, {0, 65, 0}}};
/// Its eight faces, the four round the corner at y = -65, then the four round y = 65.
inline constexpr std::array <mesh_face <3>, 8> octahedron_65_faces{{
    {0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 1}, {5, 2, 1}, {5, 3, 2}, {5, 4, 3}, {5, 1, 4}}};

/// 3D_HOLE's hexagonal ring at the gallery's size, 50 from the middle across: hexagon_ring_points
/// with x and y 1.25 times as far and z 7/6.
inline constexpr std::array <euler::vec3 <float>, 12> hexagon_ring_50_points{{
    {-25, -25, 35}, {25, -25, 35}, {50, -50, 0}, {25, -25, -35}, {-25, -25, -35}, {-50, -50, 0},
    {-25, 25, 35}, {25, 25, 35}, {50, 50, 0}, {25, 25, -35}, {-25, 25, -35}, {-50, 50, 0}}};
/// Its six sides, two triangles each; the caps are each effect's own.
inline constexpr std::array <mesh_face <3>, 12> hexagon_ring_50_sides{{
    {0, 1, 7}, {0, 7, 6}, {1, 2, 8}, {1, 8, 7}, {2, 3, 9}, {2, 9, 8}, {3, 4, 10}, {3, 10, 9},
    {4, 5, 11}, {4, 11, 10}, {5, 0, 6}, {5, 6, 11}}};

} // namespace demoscene
