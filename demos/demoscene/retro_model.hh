#pragma once

#include "retro_random.hh"

#include <array>
#include <cstddef>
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
 * added to and truncated. Texture coordinates come with the programs that map textures.
 */
class retro_model {
public:
    struct vertex {
        float x = 0, y = 0, z = 0;          ///< as loaded
        float rx = 0, ry = 0, rz = 0;       ///< turned
        float sx = 0, sy = 0;               ///< on the screen
    };
    /// Normal: a direction a face or a corner faces, for the shading.
    struct normal_vector {
        float nx = 0, ny = 0, nz = 0;       ///< as loaded or worked out
        float nn = 0;                       ///< its length
        float rnx = 0, rny = 0, rnz = 0;    ///< turned
    };
    /// UV: a texture coordinate pair, the file's times 256.
    struct uv_point {
        float u = 0;
        float v = 0;
    };
    struct face {
        int vertices = 0;                   ///< corners: the loader reads up to 4
        std::array <int, 5> vertex{};       ///< their vertices, from 0; 5 as the library's face holds
        std::array <int, 5> uv{};           ///< their texture coordinates, from 0
        std::array <int, 5> normal{};       ///< their normals, from 0
        int c = 0;                          ///< colour added to the model's
        normal_vector facenormal;           ///< across its first three corners
        int z = 0;                          ///< the sum of the corners' depths, for the sort
        bool visible = false;               ///< whether it faced the screen at the last sort
    };

    /**
     * RETRO_Load3DModel from an OBJ file's text, read as the library's fscanf and fgets read it:
     * its "v x y z" vertices, its "vt u v" texture coordinates, times 256, its "vn x y z"
     * normals, and its "f" faces of up to four v/vt/vn corners, counted from 1, as many as are
     * written whole. A vn line is a normal however many of its three numbers it has, and a vt
     * line a coordinate pair however many of its two, those they lack 0; a corner whose vt names
     * none of the model's has 0 and 0, where the library reads its allocation's zeros. Other
     * lines are skipped, 127 characters of each at most,
     * as the library's row holds; what follows on a longer line is read as words. The library
     * leaves what it does not read as its allocation left it, which is 0: each face's colour, the
     * model's c and cintensity, and the corners a face lacks, vertex 0's.
     *
     * A model with no vn line gets a normal for each vertex, from the model's origin to it, and
     * each face's corners have their vertices' normals, whatever normals they name. Each face's
     * normal is the cross product of the edges from its first corner to its second and third.
     *
     * Numbers are read as decimal. On text no OBJ writer writes -- a number broken off after its
     * start, such as a lone point -- glibc's scanf can take a character or two more before it
     * fails than this does.
     *
     * @throws std::invalid_argument where a vertex has not three numbers, or one that is no
     *         finite float; where a normal or a texture coordinate pair has a number that is no
     *         finite float; where glibc
     *         would read a number on past its decimal part (a hexadecimal one, an exponent with no
     *         digits); where a number is out of range; where a corner names no vertex of the
     *         model; and, in a model with vn lines, where a corner names none of its normals.
     */
    [[nodiscard]] static retro_model load(std::string_view obj);

    /// RETRO_RotateModel: turns the vertices, the normals and the faces' normals by -@p az about
    /// z, then -@p ay about y, then -@p ax about x, in radians, by the transpose of the matrix
    /// that turns by @p ax about x, then @p ay about y, then @p az about z.
    void rotate(float ax, float ay, float az);
    /// RETRO_ProjectModel: puts each turned vertex on the screen, @p scale times its size,
    /// around (@p x, @p y), seen from @p eye away.
    void project(float scale = 50, int x = 160, int y = 120, int eye = 250);
    /// RETRO_RenderModel(RETRO_POLY_WIREFRAME, RETRO_SHADE_WIREFIRE): sorts all faces far to
    /// near and draws each one's edges as fire lines in colour c + its own, intensity
    /// cintensity. A model with no faces draws nothing.
    void render_fire_wireframe(std::span <std::uint8_t> buffer, retro_random& random);

    /// RETRO_InitializeLightSource: the light the shading renders by, from the direction
    /// (@p x, @p y, @p z), turned by 0 about each axis as the library turns it once.
    void set_light_source(float x, float y, float z);

    /// RETRO_RenderModel(RETRO_POLY_HIDDENLINE): sorts the faces facing the screen far to near
    /// and draws each one's edges as lines in colour c + its own. A face faces the screen where
    /// its first three corners go round anticlockwise on it, y going down.
    void render_hidden_lines(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_FLAT): sorts the faces facing the screen far to near and
    /// fills each one in colour c + its own.
    void render_flat(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_FLAT, RETRO_SHADE_FLAT): render_flat, each face's colour its
    /// own plus cintensity times the cosine between its normal and the light, held to c .. c +
    /// its own + cintensity - 1.
    void render_flat_shaded(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_GOURAUD): sorts the faces facing the screen far to near and
    /// fills each one with its corners' colours blended across it, each corner's c + the face's
    /// own + cintensity times the cosine between its normal and the light, held to c .. c + the
    /// face's own + cintensity - 1.
    void render_gouraud(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_PHONG): sorts the faces facing the screen far to near and
    /// fills each one with its corners' normals blended across it, each pixel c + cintensity
    /// times the cosine between its normal and the light, held to c .. c + cintensity - 1.
    void render_phong(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_GLENZ): sorts all faces far to near and adds each one's colour,
    /// c + its own, to the pixels it covers, round 256.
    void render_glenz(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_GLENZ, RETRO_SHADE_FLAT): sorts all faces far to near and
    /// adds each one's colour to the pixels it covers: its own plus cintensity times the cosine
    /// between its normal and the light, half that cosine for a face turned away from the
    /// screen, held to c .. c + its own + cintensity - 1.
    void render_glenz_shaded(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_TEXTURE): sorts the faces facing the screen far to near and
    /// fills each one from the 256x256 texture @p texmap, its corners' texture coordinates
    /// stepped across it.
    /// @throws std::invalid_argument for a texture of other than 256 times 256 pixels.
    void render_texture(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texmap);

    [[nodiscard]] const std::vector <vertex>& vertices() const noexcept { return m_vertices; }
    [[nodiscard]] const std::vector <normal_vector>& normals() const noexcept { return m_normals; }
    [[nodiscard]] const std::vector <uv_point>& uvs() const noexcept { return m_uvs; }
    [[nodiscard]] const std::vector <face>& faces() const noexcept { return m_faces; }
    /// Face @p index's colour, added to the model's, as a program sets model->face[index].c.
    void set_face_color(std::size_t index, int color) { m_faces.at(index).c = color; }

    int c = 0;                              ///< base colour
    int cintensity = 0;                     ///< colour intensity

private:
    /// Face @p f's corner @p k, as the library reads it for every face: one the face lacks is
    /// vertex 0, or the allocation's zeros where the model has no vertex.
    [[nodiscard]] const vertex& corner(const face& f, std::size_t k) const noexcept;
    /// RETRO_SortVisibleFaces: the faces facing the screen, or @p all of them, far to near.
    void sort_faces(bool all);
    void quicksort(int lo, int hi);
    /// RETRO_DotProduct of @p n and the light: the cosine between them.
    [[nodiscard]] float lit(const normal_vector& n) const noexcept;

    std::vector <vertex> m_vertices;
    std::vector <normal_vector> m_normals;
    std::vector <uv_point> m_uvs;
    std::vector <face> m_faces;
    normal_vector m_light;
    std::vector <int> m_visible;            ///< the faces in drawing order
    std::array <std::array <float, 3>, 3> m_matrix{};
};

} // namespace demoscene
