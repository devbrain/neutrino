//
// The RETRO library's OBJ loader and flat shading.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <geometry/retro_model.hh>
#include <runtime/glibc_random.hh>

#include <euler/matrix/matrix.hh>

TEST_SUITE("demoscene::lib::retro_model") {
    TEST_CASE("RETRO's OBJ loader reads vertices and faces of v/vt/vn corners, and skips the rest") {
        const demoscene::retro_model model = demoscene::retro_model::load(
            "o a cube\n# a comment, and a line the loader does not read\nvn 1 1 1\n"
            "v 1 2 3\nv -1.5 0.25 4\nv 0 0 -2\nv 7 8 9\n"
            "f 1/1/1 2/1/1 3/1/1 4/1/1\nf 4/1/1 3/1/1 2/1/1\nf 1/1/1 2//1 3/1/1\n");
        REQUIRE(model.vertices().size() == 4);
        CHECK(model.vertices()[1].position.x == -1.5f);
        CHECK(model.vertices()[1].position.y == 0.25f);
        CHECK(model.vertices()[3].position.z == 9.0f);
        REQUIRE(model.faces().size() == 3);
        CHECK(model.faces()[0].vertices == 4);
        CHECK(model.faces()[0].vertex[3] == 3);
        CHECK(model.faces()[1].vertices == 3);
        CHECK(model.faces()[1].vertex[0] == 3);
        CHECK(model.faces()[2].vertices == 1);  // a corner not v/vt/vn ends the face
        CHECK(model.faces()[0].c == 0);
    }

    TEST_CASE("a face's corners count what its arrays hold, and a count they do not hold throws") {
        demoscene::retro_model::face f;
        CHECK(f.corners() == 0u);
        f.vertices = 4;
        CHECK(f.corners() == 4u);
        f.vertices = 5;
        CHECK(f.corners() == 5u);
        f.vertices = 6;
        CHECK_THROWS_AS(static_cast <void>(f.corners()), std::logic_error);
        f.vertices = -1;
        CHECK_THROWS_AS(static_cast <void>(f.corners()), std::logic_error);
        // The loader's faces hold what it read
        const demoscene::retro_model model = demoscene::retro_model::load(
            "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\nf 1/1/1 2/1/1 3/1/1 4/1/1\nf 1/1/1 2/1/1 3/1/1\n");
        REQUIRE(model.faces().size() == 2);
        CHECK(model.faces()[0].corners() == 4u);
        CHECK(model.faces()[1].corners() == 3u);
    }

    TEST_CASE("RETRO's OBJ loader reads as the library's fscanf and fgets do, and throws on what it cannot use") {
        // What the library loads from this text: 3 vertices, faces [0 1] and [2 0 1 2]
        const demoscene::retro_model model = demoscene::retro_model::load(
            "f 1/ 1/ 2 2/1/1x 3/1/1\nf 3/1/1 1/1/1 2/1/1 3/1/1 1/1/1\nv +1 2 3\nv 4 5\n6\n#" +
            std::string(127, ' ') + "v 7 8 9\n#" + std::string(126, ' ') + "v 1 1 1\n");
        REQUIRE(model.vertices().size() == 3);
        CHECK(model.vertices()[0].position.x == 1.0f);  // a number may start with +
        CHECK(model.vertices()[1].position.z == 6.0f);  // a vertex's numbers may go on to the next line
        CHECK(model.vertices()[2].position.x == 7.0f);  // 127 characters of a line skipped, the rest read on
        REQUIRE(model.faces().size() == 2);
        CHECK(model.faces()[0].vertices == 2); // a corner's numbers may have space after a /
        CHECK(model.faces()[0].vertex[1] == 1);
        CHECK(model.faces()[1].vertices == 4); // four corners at most
        CHECK(model.faces()[1].vertex[0] == 2);
        CHECK(model.faces()[1].vertex[3] == 2);

        // What the library loads from this text: 4 vertices, faces [], [] and [0 1 2]: the numbers of
        // vt and vn lines read, not their lines skipped; a space before a / ends a face; a sign with
        // no number after it taken
        const demoscene::retro_model numbers = demoscene::retro_model::load(
            "vn\tv 1 2 3\nvt 0.5\nf 1 /2/3\nv 1 2 3\nf +v 4 5 6\nf 1/1/1 2/1/1 3/1/1\nvn 1 2 -v 7 8 9\n");
        REQUIRE(numbers.vertices().size() == 4);
        CHECK(numbers.vertices()[0].position.x == 1.0f);
        CHECK(numbers.vertices()[2].position.x == 4.0f);
        CHECK(numbers.vertices()[3].position.z == 9.0f);
        REQUIRE(numbers.faces().size() == 3);
        CHECK(numbers.faces()[0].vertices == 0);
        CHECK(numbers.faces()[1].vertices == 0);
        CHECK(numbers.faces()[2].vertices == 3);
        // A vt line's two numbers read, the rest of its line read on: the library loads vertex (3, 4, 5)
        const demoscene::retro_model after_vt = demoscene::retro_model::load("vt 1 2 v 3 4 5\n");
        REQUIRE(after_vt.vertices().size() == 1);
        CHECK(after_vt.vertices()[0].position.x == 3.0f);

        // A model with no faces draws nothing
        demoscene::retro_model bare = demoscene::retro_model::load("v 0 0 0\n");
        std::vector <std::uint8_t> screen(320 * 240, 0);
        demoscene::glibc_random random;
        bare.rotate({});
        bare.project(50, {160, 120});
        bare.render_fire_wireframe(screen, random);
        CHECK(std::all_of(screen.begin(), screen.end(), [](std::uint8_t c) { return c == 0; }));

        for (const std::string_view bad : {"v 1 x 3\n", "v 1 2\n", "v nan 0 0\n", "v 1e40 0 0\n", "v 1e 2 3\n",
                                           "v 1 2 3e\n", "v 1 2 0x10\n", "v 0 0 0\nf 2/1/1 1/1/1 1/1/1\n",
                                           "v 0 0 0\nf 0/1/1 1/1/1 1/1/1\n", "v 0 0 0\nf -1/1/1 1/1/1 1/1/1\n",
                                           "v 0 0 0\nf -2147483648/1/1\n", "v 0 0 0\nf 99999999999/1/1\n"}) {
            CAPTURE(bad);
            CHECK_THROWS_AS(static_cast <void>(demoscene::retro_model::load(bad)), std::invalid_argument);
        }
    }

    TEST_CASE("RETRO's flat shading lights a face by its cosine to a light of any length, above the model's c") {
        // What the library drew of this triangle with c 10, its own colour 5, cintensity 20 and the
        // light (0, 0, -2): 4344 pixels in CLAMP(15 + 20·0.873 - 10, 10, 35)
        demoscene::retro_model model =
            demoscene::retro_model::load("v -1 -1 0\nv 1 -1 1\nv 0 1 0\nf 1/1/1 3/1/1 2/1/1\n");
        model.c = 10;
        model.cintensity = 20;
        model.set_face_color(0, 5);
        model.set_light_source(0, 0, -2);
        model.rotate({});
        model.project(50, {160, 120});
        std::vector <std::uint8_t> screen(320 * 240, 0);
        model.render_flat_shaded(screen);
        CHECK(std::ranges::count(screen, std::uint8_t{22}) == 4344);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) == 320 * 240 - 4344);
    }

    TEST_CASE("RETRO's OBJ loader keeps the normals, or gives each vertex its own, and works out the faces'") {
        // A vn line short of a number has 0 for it
        const demoscene::retro_model model = demoscene::retro_model::load(
            "v 0 0 0\nv 2 0 0\nv 0 3 0\nvn 0 0 2\nvn 1 2\nf 1/1/1 2/1/2 3/1/1\n");
        REQUIRE(model.normals().size() == 2);
        CHECK(model.normals()[0].direction.z() == 2.0f);
        CHECK(model.normals()[0].length == 2.0f);
        CHECK(model.normals()[1].direction.y() == 2.0f);
        CHECK(model.normals()[1].direction.z() == 0.0f);
        CHECK(model.normals()[1].length == std::sqrt(5.0f));
        REQUIRE(model.faces().size() == 1);
        CHECK(model.faces()[0].normal == std::array <int, 5>{0, 1, 0, 0, 0});
        // (v0 - v1) × (v0 - v2)
        CHECK(model.faces()[0].facenormal.direction.x() == 0.0f);
        CHECK(model.faces()[0].facenormal.direction.y() == 0.0f);
        CHECK(model.faces()[0].facenormal.direction.z() == 6.0f);
        CHECK(model.faces()[0].facenormal.length == 6.0f);

        // No vn line: each vertex's own normal, from the origin, and the corners' vertices' normals,
        // whatever the face's lines name
        const demoscene::retro_model own = demoscene::retro_model::load(
            "v 3 4 0\nv 0 0 0\nv 1 0 0\nf 3/1/9 1/1/9 2/1/9\n");
        REQUIRE(own.normals().size() == 3);
        CHECK(own.normals()[0].direction.x() == 3.0f);
        CHECK(own.normals()[0].direction.y() == 4.0f);
        CHECK(own.normals()[0].length == 5.0f);
        CHECK(own.normals()[2].length == 1.0f);
        CHECK(own.faces()[0].normal == std::array <int, 5>{2, 0, 1, 0, 0});
        CHECK(own.faces()[0].facenormal.direction.z() == 4.0f);

        // A face short of corners has vertex 0 for them: (0, 1, 0), (0, 0, 1) and (1, 0, 0) here; or
        // zeros where there is no vertex
        const demoscene::retro_model short_face = demoscene::retro_model::load(
            "v 1 0 0\nv 0 1 0\nv 0 0 1\nf 2/1/1 3/1/1\n");
        CHECK(short_face.faces()[0].facenormal.direction.x() == 1.0f);
        CHECK(short_face.faces()[0].facenormal.direction.y() == 1.0f);
        CHECK(short_face.faces()[0].facenormal.direction.z() == 1.0f);
        CHECK(demoscene::retro_model::load("f\n").faces()[0].facenormal.length == 0.0f);

        // With no vn line the corners' normals are not used: 0 names none, and is no error
        const demoscene::retro_model unnamed = demoscene::retro_model::load("v 0 0 0\nv 1 0 0\nf 2/1/0 1/1/0\n");
        CHECK(unnamed.faces()[0].normal == std::array <int, 5>{1, 0, 0, 0, 0});

        for (const std::string_view bad : {"vn 0 0 1\nv 0 0 0\nf 1/1/2\n", "vn 0 0 1\nv 0 0 0\nf 1/1/0\n",
                                           "vn nan 0 0\n", "vn 1 inf 0\n", "vn 1 2 1e40\n",
                                           "v 0 0 0\nf 1/1/-2147483648\nvn 0 0 1\n"}) {
            CAPTURE(bad);
            CHECK_THROWS_AS(static_cast <void>(demoscene::retro_model::load(bad)), std::invalid_argument);
        }
    }

    TEST_CASE("RETRO's OBJ loader scales texture coordinates by the program's scale; dots and wireframes") {
        const demoscene::retro_model own = demoscene::retro_model::load("vt 0.5 2\n", 1);
        REQUIRE(own.uvs().size() == 1);
        CHECK(own.uvs()[0].x == 0.5f);
        CHECK(own.uvs()[0].y == 2.0f);
        const demoscene::retro_model scaled = demoscene::retro_model::load("vt 0.5 2\n");
        CHECK(scaled.uvs()[0].x == 128.0f);
        CHECK(scaled.uvs()[0].y == 512.0f);

        // a triangle facing away: drawn as a wireframe, which sorts all faces, but not as hidden
        // lines; its vertices as dots in colour c
        demoscene::retro_model model = demoscene::retro_model::load("v 0 0 0\nv 0 1 0\nv 1 0 0\nf 1/1/1 3/1/1 2/1/1\n");
        model.c = 7;
        model.rotate({});
        model.project(50, {160, 120}, 250);
        std::vector <std::uint8_t> screen(320 * 240, 0);
        model.render_hidden_lines(screen);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) == 0);
        model.render_wireframe(screen);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) > 100);
        std::ranges::fill(screen, std::uint8_t{0});
        model.render_dots(screen);
        CHECK(std::ranges::count(screen, std::uint8_t{7}) == 3);
        CHECK(screen[120 * 320 + 160] == 7);
        CHECK(screen[120 * 320 + 210] == 7);
        CHECK(screen[170 * 320 + 160] == 7);

        // a normal of no length: its environment coordinates are no number; the bump fill draws
        // 0 there, and the plain one throws where RETRO's reads outside its map
        demoscene::retro_model flat = demoscene::retro_model::load(
            "v 0 0 0\nv 0 1 0\nv 1 0 0\nvt 0 0\nvn 0 0 0\nf 1/1/1 2/1/1 3/1/1\n");
        flat.c = 128;
        flat.cintensity = 90;
        flat.rotate({});
        flat.project(50, {160, 120}, 250);
        const std::vector <std::uint8_t> map(256 * 256, 9);
        std::ranges::fill(screen, std::uint8_t{4});
        flat.render_environment(screen, map, map);
        CHECK(std::ranges::count(screen, std::uint8_t{0}) > 1000);
        CHECK(std::ranges::count(screen, std::uint8_t{9}) == 0);
        CHECK_THROWS_AS(flat.render_environment(screen, map, {}), std::out_of_range);

        // a face lit head-on, flat shaded: its shade, 128 exactly, is held to the last of 128
        demoscene::retro_model facing = demoscene::retro_model::load(
            "v 0 0 0\nv 0 1 0\nv 1 0 0\nvt 0 0\nvn 0 0 -1\nf 1/1/1 2/1/1 3/1/1\n");
        facing.c = 0;
        facing.set_light_source(0, 0, -1);
        facing.rotate({});
        facing.project(50, {160, 120}, 250);
        const std::vector <std::uint8_t> threes(256 * 256, 3);
        std::vector <std::uint8_t> shades(256 * 128);
        for (std::size_t i = 0; i < shades.size(); ++i) {
            shades[i] = static_cast <std::uint8_t>(i % 251);
        }
        std::ranges::fill(screen, std::uint8_t{0});
        facing.render_texture_flat_shaded(screen, threes, {}, shades);
        CHECK(std::ranges::count(screen, std::uint8_t{(3 * 128 + 127) % 251}) > 1000);
        CHECK(std::ranges::count(screen, std::uint8_t{(3 * 128 + 128) % 251}) == 0);

        // maps of other sizes are refused before anything is drawn, as for a model of no face
        demoscene::retro_model none = demoscene::retro_model::load("v 0 0 0\n");
        const std::vector <std::uint8_t> table(4096);
        const std::span <const std::uint8_t> part = std::span(map).first(100);
        CHECK_THROWS_AS(none.render_texture_table(screen, part, {}, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_texture_table(screen, map, part, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_texture_flat_shaded(screen, part, {}, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_texture_gouraud(screen, part, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_texture_environment(screen, map, map, part, table), std::invalid_argument);
        CHECK_THROWS_AS(none.render_environment(screen, {}, {}), std::invalid_argument);
        CHECK_THROWS_AS(none.render_environment(screen, map, part), std::invalid_argument);
        CHECK_NOTHROW(none.render_texture_environment(screen, map, {}, {}, table));
    }

    TEST_CASE("RETRO's OBJ loader reads texture coordinates 256 times over; the texture fill uses them") {
        const demoscene::retro_model model = demoscene::retro_model::load(
            "v 0 0 0\nv 2 0 0\nv 0 3 0\nvt 0.5 0.25\nvt 1\nvt\nf 1/1/1 2/2/1 3/3/1\n");
        REQUIRE(model.uvs().size() == 3);
        CHECK(model.uvs()[0].x == 128.0f);
        CHECK(model.uvs()[0].y == 64.0f);
        CHECK(model.uvs()[1].x == 256.0f);
        CHECK(model.uvs()[1].y == 0.0f);
        CHECK(model.uvs()[2].x == 0.0f);
        REQUIRE(model.faces().size() == 1);
        CHECK(model.faces()[0].uv == std::array <int, 5>{0, 1, 2, 0, 0});
        CHECK_THROWS_AS((void) demoscene::retro_model::load("vt nan 0\n"), std::invalid_argument);
        // a texture of the wrong size, whether or not a face is drawn
        demoscene::retro_model empty = demoscene::retro_model::load("");
        std::vector <std::uint8_t> screen(320 * 240, 0);
        const std::vector <std::uint8_t> texture(256 * 255, 1);
        CHECK_THROWS_AS(empty.render_texture(screen, texture), std::invalid_argument);
    }

    TEST_CASE("RETRO's angles turn on in double, and its vertex turn goes about x, then y, then z") {
        demoscene::retro_angles a{0.25f, -1, 3};
        a.advance(0.016);
        CHECK(a.x == static_cast <float>(static_cast <double>(0.25f) + 0.016 * 2));
        CHECK(a.y == static_cast <float>(-1.0 + 0.016 * 2));
        CHECK(a.z == static_cast <float>(3.0 + 0.016 * 2));
        a.advance(0.5, 1);
        CHECK(a.x == static_cast <float>(static_cast <double>(static_cast <float>(0.25 + 0.032)) + 0.5));
        // From here the sum in float would end a step away
        constexpr float start = -0.04741308465600014f;
        demoscene::retro_angles b{start, 0, 0};
        b.advance(0.016);
        CHECK(b.x == static_cast <float>(static_cast <double>(start) + 0.016 * 2));
        CHECK(b.x != start + static_cast <float>(0.016 * 2));

        // Each turn's matrix: about x, about y and about z, of the float cosines and sines
        const demoscene::retro_turn t = demoscene::retro_turn::of({0.5f, 1, 2});
        CHECK(t.about_x(1, 1) == std::cos(0.5f));
        CHECK(t.about_x(2, 1) == std::sin(0.5f));
        CHECK(t.about_x(1, 2) == -std::sin(0.5f));
        CHECK(t.about_y(0, 0) == std::cos(1.0f));
        CHECK(t.about_y(0, 2) == std::sin(1.0f));
        CHECK(t.about_y(2, 0) == -std::sin(1.0f));
        CHECK(t.about_z(0, 0) == std::cos(2.0f));
        CHECK(t.about_z(1, 0) == std::sin(2.0f));
        CHECK(t.about_z(0, 1) == -std::sin(2.0f));
        // An angle whose float cosine and sine are a step from the double ones rounded to float
        constexpr float odd = 0.501378357f;
        const demoscene::retro_turn u = demoscene::retro_turn::of({odd, odd, odd});
        CHECK(u.about_x(1, 1) == std::cos(odd));
        CHECK(u.about_y(0, 0) == std::cos(odd));
        CHECK(u.about_z(0, 0) == std::cos(odd));
        CHECK(u.about_x(2, 1) == std::sin(odd));
        CHECK(u.about_y(0, 2) == std::sin(odd));
        CHECK(u.about_z(1, 0) == std::sin(odd));
        // One cosine and one sine of a program's tables about each axis, a sine no angle's
        const demoscene::retro_turn each = demoscene::retro_turn::about_each(0.6f, 0.7f);
        CHECK(each.about_x == euler::matrix <float, 3, 3>{{1, 0, 0}, {0, 0.6f, -0.7f}, {0, 0.7f, 0.6f}});
        CHECK(each.about_y == euler::matrix <float, 3, 3>{{0.6f, 0, 0.7f}, {0, 1, 0}, {-0.7f, 0, 0.6f}});
        CHECK(each.about_z == euler::matrix <float, 3, 3>{{0.6f, -0.7f, 0}, {0.7f, 0.6f, 0}, {0, 0, 1}});

        const auto turned = [](const demoscene::retro_turn& by) {
            demoscene::retro_model::vertex v{.position = {1, 2, 3}};
            demoscene::rotate_vertex(v, by);
            return std::array <float, 3>{v.turned.x, v.turned.y, v.turned.z};
        };
        const demoscene::retro_turn quarter = demoscene::retro_turn::about_each(0, 1);
        CHECK(turned({}) == std::array <float, 3>{1, 2, 3});
        CHECK(turned({.about_x = quarter.about_x}) == std::array <float, 3>{1, -3, 2});
        CHECK(turned({.about_y = quarter.about_y}) == std::array <float, 3>{3, 2, -1});
        CHECK(turned({.about_z = quarter.about_z}) == std::array <float, 3>{-2, 1, 3});
        // x first, then y: (1, -3, 2), then about y to (2, -3, -1); then about z to (3, 2, -1)
        CHECK(turned({.about_x = quarter.about_x, .about_y = quarter.about_y}) == std::array <float, 3>{2, -3, -1});
        CHECK(turned(quarter) == std::array <float, 3>{3, 2, -1});
    }

    TEST_CASE("RETRO's model turn takes each angle about its own axis, back through z, y and x") {
        demoscene::retro_model model = demoscene::retro_model::load("v 1 2 3\n");
        model.rotate({0.3f, 0.5f, 0.7f});
        // The transpose of Rz·Ry·Rx: back about z, then about y, then about x
        const auto [cx, sx] = std::pair{std::cos(0.3), std::sin(0.3)};
        const auto [cy, sy] = std::pair{std::cos(0.5), std::sin(0.5)};
        const auto [cz, sz] = std::pair{std::cos(0.7), std::sin(0.7)};
        const double x1 = cz * 1 + sz * 2;
        const double y1 = -sz * 1 + cz * 2;
        const double z1 = 3;
        const double x2 = cy * x1 - sy * z1;
        const double z2 = sy * x1 + cy * z1;
        const double y3 = cx * y1 + sx * z2;
        const double z3 = -sx * y1 + cx * z2;
        const demoscene::retro_model::vertex& v = model.vertices()[0];
        CHECK(v.turned.x == doctest::Approx(x2).epsilon(1e-5));
        CHECK(v.turned.y == doctest::Approx(y3).epsilon(1e-5));
        CHECK(v.turned.z == doctest::Approx(z3).epsilon(1e-5));
    }

    TEST_CASE("RETRO's sort draws the far faces first, so a nearer one's edge is drawn over theirs") {
        // Two triangles sharing the edge from (0, 0, 0) to (1, 0, 0), the second's third corner
        // nearer the eye than the first's
        demoscene::retro_model model = demoscene::retro_model::load(
            "v 0 0 0\nv 1 0 0\nv 0 1 2\nv 0 -1 -2\nf 1/1/1 2/1/1 3/1/1\nf 1/1/1 2/1/1 4/1/1\n");
        model.set_face_color(0, 1);
        model.set_face_color(1, 2);
        model.rotate({});
        model.project(50, {160, 120}, 250);
        std::vector <std::uint8_t> screen(320 * 240, 0);
        model.render_wireframe(screen);
        CHECK(screen[120 * 320 + 185] == 2);
        model.set_face_color(0, 2);
        model.set_face_color(1, 1);
        model.render_wireframe(screen);
        CHECK(screen[120 * 320 + 185] == 1);
    }

    TEST_CASE("RETRO's vertex projection: the centre plus scale·eye·r / (scale·z + eye)") {
        demoscene::retro_model::vertex v{.turned = {10, -20, 50}};
        demoscene::project_vertex(v, 2, {160, 120}, 250);
        CHECK(v.screen.x == 160.0f + (2.0f * 10.0f * 250.0f) / (2.0f * 50.0f + 250.0f));
        CHECK(v.screen.y == 120.0f + (2.0f * -20.0f * 250.0f) / (2.0f * 50.0f + 250.0f));
        demoscene::retro_model::vertex near{.turned = {1, 1, -125}};
        demoscene::project_vertex(near, 2, {0, 0}, 250);
        CHECK(std::isinf(near.screen.x));               // by the eye's plane
    }
}
