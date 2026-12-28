#pragma once

#include "retro_random.hh"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace demoscene {

/**
 * @brief The 3D model of Johan Gardhage's RETRO library (retro-demoeffects: Model3D in
 *        retromodel.h, its turning and projection in retromath.h, its drawing in
 *        retrorender.h), as far as the ported programs use it.
 *
 * Its arithmetic is the library's, in float and in the library's order, so the ports draw
 * the pixels the programs do: a face's depth, for one, is an int that each corner's depth is
 * added to and truncated. Normals and texture coordinates come with the programs that shade.
 */
class retro_model {
public:
    struct vertex {
        float x = 0, y = 0, z = 0;          ///< as loaded
        float rx = 0, ry = 0, rz = 0;       ///< turned
        float sx = 0, sy = 0;               ///< on the screen
    };
    struct face {
        int vertices = 0;                   ///< corners: the loader reads up to 4
        std::array <int, 5> vertex{};       ///< their vertices, from 0; 5 as the library's face holds
        int c = 0;                          ///< colour added to the model's
        int z = 0;                          ///< the sum of the corners' depths, for the sort
    };

    /**
     * RETRO_Load3DModel from an OBJ file's text, read as the library's fscanf and fgets read it:
     * its "v x y z" vertices, and its "f" faces of up to four v/vt/vn corners, counted from 1, as
     * many as are written whole. The numbers of its vt and vn lines are read past as the library
     * reads them, and not kept: they come with the programs that shade. Other lines are skipped,
     * 127 characters of each at most, as the library's row holds; what follows on a longer line is
     * read as words. The library leaves each face's colour as its allocation left it, which is 0.
     *
     * Numbers are read as decimal. On text no OBJ writer writes -- a number broken off after its
     * start, such as a lone point -- glibc's scanf can take a character or two more before it
     * fails than this does.
     *
     * @throws std::invalid_argument where a vertex has not three numbers, or one that is no
     *         finite float; where glibc would read a number on past its decimal part (a
     *         hexadecimal one, an exponent with no digits); where a number is out of range; and
     *         where a corner names no vertex of the model.
     */
    [[nodiscard]] static retro_model load(std::string_view obj);

    /// RETRO_RotateModel for the vertices: turns them by -@p az about z, then -@p ay about y,
    /// then -@p ax about x, in radians, by the transpose of the matrix that turns by @p ax about x,
    /// then @p ay about y, then @p az about z.
    void rotate(float ax, float ay, float az);
    /// RETRO_ProjectModel: puts each turned vertex on the screen, @p scale times its size,
    /// around (@p x, @p y), seen from @p eye away.
    void project(float scale = 50, int x = 160, int y = 120, int eye = 250);
    /// RETRO_RenderModel(RETRO_POLY_WIREFRAME, RETRO_SHADE_WIREFIRE): sorts all faces far to
    /// near and draws each one's edges as fire lines in colour c + its own, intensity
    /// cintensity. A model with no faces draws nothing.
    void render_fire_wireframe(std::span <std::uint8_t> buffer, retro_random& random);

    [[nodiscard]] const std::vector <vertex>& vertices() const noexcept { return m_vertices; }
    [[nodiscard]] const std::vector <face>& faces() const noexcept { return m_faces; }

    int c = 0;                              ///< base colour
    int cintensity = 0;                     ///< colour intensity

private:
    void sort_all_faces();
    void quicksort(int lo, int hi);

    std::vector <vertex> m_vertices;
    std::vector <face> m_faces;
    std::vector <int> m_visible;            ///< the faces in drawing order
    std::array <std::array <float, 3>, 3> m_matrix{};
};

} // namespace demoscene
