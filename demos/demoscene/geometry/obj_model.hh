#pragma once

#include "../raster/polygon_fills.hh"
#include "../runtime/glibc_random.hh"

#include <neutrino/geometry_types.hh>

#include <euler/coordinates/point2.hh>
#include <euler/coordinates/point3.hh>
#include <euler/matrix/matrix.hh>
#include <euler/vector/vector.hh>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace demoscene {

/// The angles a RETRO program turns by, in radians, floats as the library keeps them.
struct radian_angles {
    float x = 0;
    float y = 0;
    float z = 0;

    /// Turns each angle on by @p deltatime · @p rate, added in double as the programs add.
    void advance(double deltatime, double rate = 2) noexcept;
};

/// The turns RETRO_RotateVertex makes, about x, then y, then z, from the floats' cosines and
/// sines it is given.
struct axis_turns {
    euler::matrix <float, 3, 3> about_x = euler::matrix <float, 3, 3>::identity();
    euler::matrix <float, 3, 3> about_y = euler::matrix <float, 3, 3>::identity();
    euler::matrix <float, 3, 3> about_z = euler::matrix <float, 3, 3>::identity();

    /// The turns by @p a's angles, their float cosines and sines as the library, which is C++,
    /// takes them.
    [[nodiscard]] static axis_turns of(const radian_angles& a);
    /// The turns a program makes about each axis from one @p cosine and one @p sine of its
    /// tables, which need not be an angle's.
    [[nodiscard]] static axis_turns about_each(float cosine, float sine);
};

/**
 * @brief The 3D model of Johan Gardhage's RETRO library (retro-demoeffects: Model3D in
 *        retromodel.h, its turning and projection in retromath.h, its drawing in
 *        retrorender.h), as far as the ported programs use it.
 *
 * Its arithmetic is the library's, in float and in the library's order, so the ports draw
 * the pixels the programs do: a face's depth, for one, is an int that each corner's depth is
 * added to and truncated. Texture coordinates come with the programs that map textures.
 */
class obj_model {
public:
    struct vertex {
        euler::point3f position{};          ///< as loaded
        euler::point3f turned{};            ///< turned by the model's rotation
        euler::point2f screen{};            ///< projected on the screen
    };
    /// Normal: a direction a face or a corner faces, for the shading.
    struct normal_vector {
        euler::vec3f direction{};           ///< as loaded or worked out
        float length = 0;                   ///< the direction's
        euler::vec3f turned{};              ///< the direction turned
    };
    struct face {
        int vertices = 0;                   ///< corners: the loader reads up to 4
        std::array <int, 5> vertex{};       ///< their vertices, from 0; 5 as the library's face holds
        std::array <int, 5> uv{};           ///< their texture coordinates, from 0
        std::array <int, 5> normal{};       ///< their normals, from 0
        int added_color = 0;                ///< colour added to the model's
        normal_vector face_normal;          ///< across its first three corners
        int z = 0;                          ///< the sum of the corners' depths, for the sort
        bool visible = false;               ///< whether it faced the screen at the last sort

        /// The number of its corners, as an index count into vertex, uv and normal.
        /// @throws std::logic_error for a count the arrays do not hold.
        [[nodiscard]] std::size_t corners() const {
            const auto n = static_cast <std::size_t>(vertices);
            if (vertices < 0 || n > vertex.size()) {
                throw std::logic_error("obj_model: a face of " + std::to_string(vertices) +
                                       " corners, where it holds " + std::to_string(vertex.size()));
            }
            return n;
        }
    };

    /**
     * RETRO_Load3DModel from an OBJ file's text, read as the library's fscanf and fgets read it:
     * its "v x y z" vertices, its "vt u v" texture coordinates, times @p scale, its "vn x y z"
     * normals, and its "f" faces of up to four v/vt/vn corners, counted from 1, as many as are
     * written whole. A vn line is a normal however many of its three numbers it has, and a vt
     * line a coordinate pair however many of its two, those they lack 0; a corner whose vt names
     * none of the model's has 0 and 0, where the library reads its allocation's zeros. Other
     * lines are skipped, 127 characters of each at most,
     * as the library's row holds; what follows on a longer line is read as words. The library
     * leaves what it does not read as its allocation left it, which is 0: each face's colour, the
     * model's base_color and shade_count, and the corners a face lacks, vertex 0's.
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
    [[nodiscard]] static obj_model load(std::string_view obj, int scale = 256);
    /// load() of the text of @p file, an OBJ file's bytes as the program embeds them.
    [[nodiscard]] static obj_model load(std::span <const std::uint8_t> file, int scale = 256);

    /// RETRO_RotateModel: turns the vertices, the normals and the faces' normals by -@p a.z about
    /// z, then -@p a.y about y, then -@p a.x about x, by the transpose of the matrix that turns
    /// by a.x about x, then a.y about y, then a.z about z.
    void rotate(const radian_angles& a);
    /// RETRO_ProjectModel: puts each turned vertex on the screen, @p scale times its size,
    /// around @p centre, seen from @p eye away.
    void project(float scale, neutrino::point centre, int eye = 250);
    /// RETRO_RenderModel(RETRO_POLY_WIREFRAME, RETRO_SHADE_WIREFIRE): sorts all faces far to
    /// near and draws each one's edges as fire lines in colour base_color + its own, intensity
    /// shade_count. A model with no faces draws nothing.
    void render_fire_wireframe(std::span <std::uint8_t> buffer, glibc_random& random);

    /// RETRO_RenderModel(RETRO_POLY_DOT): each vertex's pixel in colour base_color, drawn as
    /// draw_point_wrapped draws it, its screen coordinates truncated.
    void render_dots(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_WIREFRAME): sorts all faces far to near and draws each one's
    /// edges as lines in colour base_color + its own.
    void render_wireframe(std::span <std::uint8_t> buffer);

    /// RETRO_InitializeLightSource: the light the shading renders by, from the direction
    /// (@p x, @p y, @p z), turned by 0 about each axis as the library turns it once.
    void set_light_source(float x, float y, float z);

    /// RETRO_RenderModel(RETRO_POLY_HIDDENLINE): sorts the faces facing the screen far to near and
    /// draws each one's edges as lines in colour base_color + its own. A face faces the screen
    /// where its first three corners go round anticlockwise on it, y going down.
    void render_hidden_lines(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_FLAT): sorts the faces facing the screen far to near and
    /// fills each one in colour base_color + its own.
    void render_flat(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_FLAT, RETRO_SHADE_FLAT): render_flat, each face's colour its
    /// own plus shade_count times the cosine between its normal and the light, held to base_color
    /// .. base_color + its own + shade_count - 1.
    void render_flat_shaded(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_GOURAUD): sorts the faces facing the screen far to near and
    /// fills each one with its corners' colours blended across it, each corner's base_color + the
    /// face's own + shade_count times the cosine between its normal and the light, held to
    /// base_color .. base_color + the face's own + shade_count - 1.
    void render_gouraud(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_PHONG): sorts the faces facing the screen far to near and fills
    /// each one with its corners' normals blended across it, each pixel base_color + shade_count
    /// times the cosine between its normal and the light, held to base_color .. base_color +
    /// shade_count - 1.
    void render_phong(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_GLENZ): sorts all faces far to near and adds each one's colour,
    /// base_color + its own, to the pixels it covers, round 256.
    void render_glenz(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_GLENZ, RETRO_SHADE_FLAT): sorts all faces far to near and
    /// adds each one's colour to the pixels it covers: its own plus shade_count times the cosine
    /// between its normal and the light, half that cosine for a face turned away from the
    /// screen, held to base_color .. base_color + its own + shade_count - 1.
    void render_glenz_shaded(std::span <std::uint8_t> buffer);
    /// RETRO_RenderModel(RETRO_POLY_TEXTURE): sorts the faces facing the screen far to near and
    /// fills each one from the 256x256 texture @p texture, its corners' texture coordinates
    /// stepped across it.
    /// @throws std::invalid_argument for a texture of other than 256 times 256 pixels.
    void render_texture(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture);

    // RETRO_RenderModel(RETRO_POLY_TEXTURE) with a shading, and RETRO_POLY_ENVIRONMENT: each sorts
    // the faces facing the screen far to near and fills each one through the shade table
    // @p shade_table from the 256x256 texture @p texture, or from the 256x256 environment map
    // @p environment_map alone, as the polygon fills do. A corner's environment coordinates are
    // base_color + shade_count times its normal's turned x, and y, over the normal's length: where it
    // faces on the screen. An empty @p bump_map is none, and so is an empty @p environment_map for the
    // texture renders. Each throws std::invalid_argument for a map of another size before it
    // draws, and what the polygon fills throw: std::out_of_range for a texel and a shade
    // outside the shade table, or a map coordinate of no number, as a normal of no length gives.

    /// RETRO_SHADE_TABLE: the face's shade base_color + its own, or @p environment_map's at each pixel.
    void render_texture_table(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture,
                              std::span <const std::uint8_t> environment_map,
                              std::span <const std::uint8_t> shade_table);
    /// RETRO_SHADE_FLAT: the face's shade base_color + its own + 128 times the cosine between its
    /// normal and the light, held to 0 .. 127, or @p environment_map's at each pixel.
    void render_texture_flat_shaded(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture,
                                    std::span <const std::uint8_t> environment_map,
                                    std::span <const std::uint8_t> shade_table);
    /// RETRO_SHADE_GOURAUD: each corner's shade base_color + the face's own + 128 times the cosine
    /// between its normal and the light, held to 0 .. 127, blended across the face.
    void render_texture_gouraud(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture,
                                std::span <const std::uint8_t> shade_table);
    /// RETRO_SHADE_ENVIRONMENT: each pixel's shade @p environment_map's at the environment coordinates,
    /// moved by @p bump_map's slope where there is one; 0 where @p environment_map is empty.
    void render_texture_environment(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> texture,
                                    std::span <const std::uint8_t> environment_map,
                                    std::span <const std::uint8_t> bump_map,
                                    std::span <const std::uint8_t> shade_table);
    /// RETRO_POLY_ENVIRONMENT: each pixel @p environment_map's at the environment coordinates, moved by
    /// @p bump_map's slope where there is one.
    void render_environment(std::span <std::uint8_t> buffer, std::span <const std::uint8_t> environment_map,
                            std::span <const std::uint8_t> bump_map);

    [[nodiscard]] const std::vector <vertex>& vertices() const noexcept { return m_vertices; }
    [[nodiscard]] const std::vector <normal_vector>& normals() const noexcept { return m_normals; }
    /// The texture coordinate pairs (u, v), the file's times the loader's scale.
    [[nodiscard]] const std::vector <euler::point2f>& uvs() const noexcept { return m_uvs; }
    [[nodiscard]] const std::vector <face>& faces() const noexcept { return m_faces; }
    /// Face @p index's colour, added to the model's, as a program sets model->face[index].c.
    void set_face_color(std::size_t index, int color) { m_faces.at(index).added_color = color; }

    int base_color = 0;                     ///< the colour each face's own is added to
    int shade_count = 0;                    ///< how many colours the shading spans above it

private:
    /// Face @p f's corner @p k, as the library reads it for every face: one the face lacks is
    /// vertex 0, or the allocation's zeros where the model has no vertex.
    [[nodiscard]] const vertex& corner(const face& f, std::size_t k) const noexcept;
    /// Face @p f's corner @p k's texture coordinates: (0, 0) where it names none of the model's,
    /// where the library reads its allocation's zeros.
    [[nodiscard]] euler::point2f corner_uv(const face& f, std::size_t k) const noexcept;
    /// RETRO_SortVisibleFaces: the faces facing the screen, or @p all of them, far to near.
    void sort_faces(bool all);
    /// sort_faces(@p all), then `draw(f)` for each face in that order, far to near, so that a
    /// nearer face is drawn over a farther one, as a painter paints.
    template <typename F>
    void for_each_face_far_to_near(bool all, F&& draw);
    /// The edges of the faces sort_faces(@p all) keeps, as lines in the model's colour plus each
    /// face's own: render_wireframe() draws all of them, render_hidden_lines() the front ones.
    void draw_face_edges(std::span <std::uint8_t> buffer, bool all);
    /// RETRO_DotProduct of @p n and the light: the cosine between them.
    [[nodiscard]] float lit(const normal_vector& n) const noexcept;
    /// The points of face @p f as the texture and environment modes set them: on the screen, the
    /// texture coordinates and the environment ones.
    [[nodiscard]] std::array <polygon_fills::polygon_point, 5> mapped_points(const face& f) const;

    std::vector <vertex> m_vertices;
    std::vector <normal_vector> m_normals;
    std::vector <euler::point2f> m_uvs;
    std::vector <face> m_faces;
    normal_vector m_light;
    std::vector <int> m_visible;            ///< the faces in drawing order
};

/// RETRO_RotateVertex: turns @p v's position by @p t about x, then y, then z, into its turned one.
void rotate_vertex(obj_model::vertex& v, const axis_turns& t) noexcept;

/// RETRO_ProjectVertex: puts @p v's turned position on the screen, @p scale times its size,
/// around @p centre, seen from @p eye away.
void project_vertex(obj_model::vertex& v, float scale, neutrino::point centre, int eye) noexcept;

} // namespace demoscene
