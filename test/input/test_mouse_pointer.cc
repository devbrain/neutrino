//
// The mouse pointer (input/mouse_pointer.hh): shown or hidden, a picture or a sprite, scaled to
// the window by the window coordinates one render pixel spans, made again when that changes, and
// the system's arrow again on reset or when the application quits. The SDL cursor is the
// window system's; what the engine made it from is read from its state (mouse_pointer_state.hh).
//
// Durations are whole binary fractions of a second, so their milliseconds are exact. Where SDL's
// clock matters, the state is driven with explicit times (mouse_pointer_state::set / refresh).
//

#include <doctest/doctest.h>

#include <neutrino/input/mouse_pointer.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/image/image_bank.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/sprite/sprite.hh>
#include <sdlpp/input/mouse.hh>

#include <SDL3/SDL.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <failsafe/logger/backend/capture_backend.hh>

#include "test_application.hh"
#include "input/mouse_pointer_state.hh"
#include "video/window_access.hh"

using namespace neutrino;

namespace {
    constexpr sim_duration quarter{0.25f};
    constexpr sim_duration half{0.5f};

    const doctest::Contains not_running("needs a running application");

    // A 4x4 picture of one colour but for its top-left pixel, which says which one it is.
    [[nodiscard]] image picture(color fill, color corner, dim size = {4, 4}) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, x == 0 && y == 0 ? corner : fill);
            }
        }
        return std::move(b).build();
    }

    const color red{220, 30, 30, 255};
    const color green{30, 200, 60, 255};
    const color blue{40, 60, 230, 255};
    const color white{255, 255, 255, 255};

    // A picture of a sheet: as picture() makes it, held by @p pivot.
    struct sheet_picture {
        color fill;
        color corner;
        anchor pivot;
        dim size{4, 4};
    };

    // An uploaded sheet of @p pictures.
    [[nodiscard]] atlas sheet(const std::vector <sheet_picture>& pictures) {
        image_bank bank;
        std::uint32_t id = 0;
        for (const auto& p : pictures) {
            bank.entries.push_back({picture(p.fill, p.corner, p.size), id++, p.pivot});
        }
        return atlas::create(build_atlas(bank), atlas_texture_format::rgba, texture_filter::nearest);
    }

    // The window @p scale times the logical size: the pointer is made at that scale.
    [[nodiscard]] application_config presented(int scale) {
        application_config cfg;
        cfg.title = "mouse pointer";
        cfg.width = 32 * scale;
        cfg.height = 32 * scale;
        cfg.flags = window_flags::none;
        cfg.logical_size = dim{32, 32};
        cfg.scale = scale_mode::integer_scale;
        return cfg;
    }

    [[nodiscard]] color pixel(const image& img, int x, int y) {
        return img.get_pixel(x, y).value();
    }

    [[nodiscard]] detail::mouse_pointer_state& state() {
        auto* s = detail::maybe_mouse_pointer();
        REQUIRE(s != nullptr);
        return *s;
    }

    // The pointer SDL shows is the one the engine made.
    void check_shown(const detail::mouse_pointer_state& s) {
        REQUIRE(s.cursor().is_valid());
        CHECK(sdlpp::get_cursor() == s.cursor().get());
    }

    // One cycle's event handling: every queued event through the real dispatch, but those of
    // type @p dropped; how many of that type were dropped.
    int handle_events(test::test_application& h, std::uint32_t dropped = 0) {
        int count = 0;
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (dropped != 0 && ev.type == dropped) {
                ++count;
                continue;
            }
            h.feed(ev);
        }
        return count;
    }

    // Resizes the window to @p side x @p side with no event reaching the application: the
    // renderer's view follows (its event watch), the pointer does not until refresh().
    void resize_unseen(int side) {
        REQUIRE(SDL_SetWindowSize(get_window().get(), side, side));
        SDL_PumpEvents();
        SDL_FlushEvents(SDL_EVENT_WINDOW_FIRST, SDL_EVENT_WINDOW_LAST);
    }

    // Frames of picture(red, corner) for each of @p corners, lasting @p durations.
    [[nodiscard]] std::vector <detail::mouse_pointer_state::frame> frames_of(
        const std::vector <color>& corners, const std::vector <std::uint32_t>& durations) {
        std::vector <detail::mouse_pointer_state::frame> out;
        for (std::size_t i = 0; i < corners.size(); ++i) {
            out.push_back({picture(red, corners[i]), durations[i]});
        }
        return out;
    }

    // The corner colour of each picture the cursor was made from: which frames, in which order.
    [[nodiscard]] std::vector <color> made_corners(const detail::mouse_pointer_state& s) {
        std::vector <color> out;
        for (const auto& p : s.made_pictures()) {
            out.push_back(pixel(p, 0, 0));
        }
        return out;
    }
}

TEST_SUITE("neutrino::mouse_pointer") {
    TEST_CASE("every call needs a running application") {
        CHECK_THROWS_WITH_AS(set_mouse_pointer_visible(false), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(static_cast <void>(is_mouse_pointer_visible()), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(set_mouse_pointer(picture(red, red)), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(set_mouse_pointer(atlas_address(atlas_id{}, 0)), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(set_mouse_pointer(sprite_id{}), not_running, std::runtime_error);
        CHECK_THROWS_WITH_AS(reset_mouse_pointer(), not_running, std::runtime_error);
    }

    TEST_CASE("the pointer is shown until the game hides it") {
        test::test_application h("mouse pointer visibility");
        CHECK(is_mouse_pointer_visible());
        set_mouse_pointer_visible(false);
        CHECK_FALSE(is_mouse_pointer_visible());
        set_mouse_pointer_visible(true);
        CHECK(is_mouse_pointer_visible());
    }

    TEST_CASE("a picture points at scale 1 when a render pixel spans one window coordinate") {
        test::test_application h("mouse pointer picture");
        set_mouse_pointer(picture(red, blue), anchor::centre);
        const auto& s = state();
        check_shown(s);
        CHECK(s.scale() == 1);
        REQUIRE(s.frames().size() == 1);
        CHECK(s.frames()[0].duration_ms == 0);
        CHECK(pixel(s.frames()[0].picture, 0, 0) == blue);
        CHECK(pixel(s.frames()[0].picture, 3, 3) == red);
        CHECK(s.hotspot().x == 2.0f);
        CHECK(s.hotspot().y == 2.0f);
        REQUIRE(s.made_pictures().size() == 1);
        CHECK(s.made_pictures()[0].width() == 4);
        CHECK(s.made_hotspot() == point{2, 2});
    }

    TEST_CASE("the hotspot is measured as a pivot is; one on or past the far edge is kept inside") {
        test::test_application h("mouse pointer hotspot");
        set_mouse_pointer(picture(red, blue), anchor::pixel(1, 3));
        CHECK(state().hotspot().x == 1.0f);
        CHECK(state().hotspot().y == 3.0f);

        // At (4, 4) the hotspot lies past the last pixel: SDL refuses that, so the engine holds
        // the pointer by its last pixel instead, and the pointer is made.
        set_mouse_pointer(picture(green, white), anchor::bottom_right);
        const auto& s = state();
        check_shown(s);
        CHECK(pixel(s.frames()[0].picture, 0, 0) == white);
        CHECK(s.made_hotspot() == point{3, 3});
    }

    TEST_CASE("a picture refuses to be empty, and the hotspot to be infinite") {
        test::test_application h("mouse pointer refusals");
        CHECK_THROWS_WITH_AS(set_mouse_pointer(image{}), doctest::Contains("holds no pixels"), std::runtime_error);
        CHECK_THROWS_WITH_AS(set_mouse_pointer(picture(red, red), anchor::pixel(INFINITY, 0)),
                             doctest::Contains("not finite"), std::runtime_error);
        CHECK(detail::maybe_mouse_pointer() == nullptr);
    }

    TEST_CASE("under a 3x presentation the pointer is made at scale 3, its hotspot with it") {
        test::test_application h(presented(3));
        CHECK(detail::mouse_pointer_scale() == 3);
        set_mouse_pointer(picture(red, blue), anchor::pixel(1, 2));
        const auto& s = state();
        check_shown(s);
        CHECK(s.scale() == 3);
        REQUIRE(s.made_pictures().size() == 1);
        const image& made = s.made_pictures()[0];
        REQUIRE(made.width() == 12);
        REQUIRE(made.height() == 12);
        CHECK(pixel(made, 2, 2) == blue);   // the corner pixel, a 3x3 block
        CHECK(pixel(made, 3, 0) == red);
        CHECK(pixel(made, 0, 3) == red);
        CHECK(s.made_hotspot() == point{3, 6});
        CHECK(s.hotspot().x == 1.0f);       // kept at one to one
    }

    TEST_CASE("a resize that changes the scale makes the pointer again") {
        // Either event makes it again: a window system may send only one of them.
        test::test_application h(presented(3));
        set_mouse_pointer(picture(red, blue));
        REQUIRE(state().scale() == 3);
        REQUIRE(SDL_SetWindowSize(get_window().get(), 64, 64));

        SUBCASE("the window resized") {
            CHECK(handle_events(h, SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) > 0);
        }
        SUBCASE("its pixel size changed") {
            CHECK(handle_events(h, SDL_EVENT_WINDOW_RESIZED) > 0);
        }
        CHECK(state().scale() == 2);
        check_shown(state());
        CHECK(pixel(state().frames()[0].picture, 0, 0) == blue);  // kept at one to one
        REQUIRE(state().made_pictures().size() == 1);
        CHECK(state().made_pictures()[0].width() == 8);
    }

    TEST_CASE("scale_nearest makes each pixel a block, its alpha as it is") {
        test::test_application h("scale_nearest");
        auto b = rgba_image_builder(dim{2, 2});
        const color half_green{30, 200, 60, 128};
        const color clear_blue{40, 60, 230, 0};
        b.set(0, 0, red);
        b.set(1, 0, half_green);
        b.set(0, 1, clear_blue);
        b.set(1, 1, white);
        const image source = std::move(b).build();

        const auto one = detail::scale_nearest(source, 1);
        REQUIRE(one.has_value());
        CHECK(one->width() == 2);
        CHECK(pixel(*one, 1, 0) == half_green);

        const auto scaled = detail::scale_nearest(source, 3);
        REQUIRE(scaled.has_value());
        REQUIRE(scaled->width() == 6);
        REQUIRE(scaled->height() == 6);
        for (int y = 0; y < 6; ++y) {
            for (int x = 0; x < 6; ++x) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(pixel(*scaled, x, y) == pixel(source, x / 3, y / 3));
            }
        }
    }

    TEST_CASE("scale_nearest takes the pixels only: no modulation, no surface properties") {
        test::test_application h("scale_nearest pixels only");
        image source = picture(red, blue);
        REQUIRE(SDL_SetSurfaceAlphaMod(source.get(), 64));
        REQUIRE(SDL_SetSurfaceColorMod(source.get(), 0, 0, 0));
        // SDL's cursors take a hotspot from these over the one they are given.
        const SDL_PropertiesID props = SDL_GetSurfaceProperties(source.get());
        REQUIRE(SDL_SetNumberProperty(props, SDL_PROP_SURFACE_HOTSPOT_X_NUMBER, 3));
        REQUIRE(SDL_SetNumberProperty(props, SDL_PROP_SURFACE_HOTSPOT_Y_NUMBER, 3));

        for (const int factor : {1, 2}) {
            CAPTURE(factor);
            const auto scaled = detail::scale_nearest(source, factor);
            REQUIRE(scaled.has_value());
            CHECK(pixel(*scaled, 0, 0) == blue);
            CHECK(pixel(*scaled, 3 * factor, 3 * factor) == red);
            const SDL_PropertiesID out = SDL_GetSurfaceProperties(scaled->get());
            CHECK_FALSE(SDL_HasProperty(out, SDL_PROP_SURFACE_HOTSPOT_X_NUMBER));
            CHECK_FALSE(SDL_HasProperty(out, SDL_PROP_SURFACE_HOTSPOT_Y_NUMBER));
        }

        set_mouse_pointer(source, anchor::top_left);
        check_shown(state());
        CHECK(pixel(state().frames()[0].picture, 0, 0) == blue);
        CHECK(pixel(state().made_pictures()[0], 3, 3) == red);
        CHECK(state().made_hotspot() == point{0, 0});
        CHECK_FALSE(SDL_HasProperty(SDL_GetSurfaceProperties(state().made_pictures()[0].get()),
                                    SDL_PROP_SURFACE_HOTSPOT_X_NUMBER));
    }

    TEST_CASE("a sprite points with its frames, read from the atlas, and their durations") {
        test::test_application h("mouse pointer sprite");
        auto pictures = sheet({{red, blue, anchor::pixel(1, 2)}, {green, white, anchor::pixel(1, 2)}});
        sprite_builder b;
        b.frame(pictures.address(0), quarter).frame(pictures.address(1), half);
        const sprite walk = std::move(b).build();

        set_mouse_pointer(walk);
        const auto& s = state();
        check_shown(s);
        REQUIRE(s.frames().size() == 2);
        CHECK(pixel(s.frames()[0].picture, 0, 0) == blue);
        CHECK(pixel(s.frames()[0].picture, 2, 2) == red);
        CHECK(pixel(s.frames()[1].picture, 0, 0) == white);
        CHECK(pixel(s.frames()[1].picture, 3, 1) == green);
        CHECK(s.frames()[0].duration_ms == 250);
        CHECK(s.frames()[1].duration_ms == 500);
        CHECK(s.hotspot().x == 1.0f);
        CHECK(s.hotspot().y == 2.0f);
    }

    TEST_CASE("an animated sprite is scaled frame by frame") {
        test::test_application h(presented(2));
        auto pictures = sheet({{red, blue, anchor::pixel(1, 2)}, {green, white, anchor::pixel(1, 2)}});
        sprite_builder b;
        b.frame(pictures.address(0), quarter).frame(pictures.address(1), half);
        const sprite walk = std::move(b).build();

        set_mouse_pointer(walk);
        const auto& s = state();
        check_shown(s);
        CHECK(s.scale() == 2);
        REQUIRE(s.made_pictures().size() == 2);
        CHECK(s.made_pictures()[1].width() == 8);
        CHECK(pixel(s.made_pictures()[0], 1, 1) == blue);
        CHECK(pixel(s.made_pictures()[1], 1, 1) == white);
        CHECK(pixel(s.made_pictures()[1], 2, 0) == green);
        CHECK(s.made_durations() == std::vector <std::uint32_t>{250, 500});
        CHECK(s.made_hotspot() == point{2, 4});
    }

    TEST_CASE("a sprite or an atlas picture points with no scene current, as in ready()") {
        test::test_application h("mouse pointer outside scenes");
        auto pictures = sheet({{red, blue, anchor::top_left}, {green, white, anchor::top_left}});
        const sprite still = sprite::create(pictures.address(0));
        h.leave_scene();
        set_mouse_pointer(still);
        check_shown(state());
        CHECK(pixel(state().frames()[0].picture, 0, 0) == blue);
        set_mouse_pointer(pictures.address(1));
        check_shown(state());
        CHECK(pixel(state().frames()[0].picture, 0, 0) == white);
    }

    TEST_CASE("an atlas picture points held by its pivot, and the atlas can go") {
        test::test_application h(presented(2));
        std::optional <atlas_address> gone;
        {
            auto pictures = sheet({{red, blue, anchor::pixel(1, 2)}});
            set_mouse_pointer(pictures.address(0));
            gone = pictures.address(0);
        }
        const auto& s = state();
        check_shown(s);
        REQUIRE(s.frames().size() == 1);
        CHECK(s.frames()[0].duration_ms == 0);
        CHECK(pixel(s.frames()[0].picture, 0, 0) == blue);
        CHECK(pixel(s.frames()[0].picture, 3, 3) == red);
        CHECK(s.hotspot().x == 1.0f);
        CHECK(s.hotspot().y == 2.0f);
        CHECK(s.made_hotspot() == point{2, 4});

        CHECK_THROWS_AS(set_mouse_pointer(*gone), std::runtime_error);
        check_shown(state());   // the pointer before stays
    }

    TEST_CASE("a sprite played once stays on its last frame; a still is a fixed pointer") {
        test::test_application h("mouse pointer once");
        auto pictures = sheet({{red, blue, anchor::top_left}, {green, white, anchor::top_left}});
        sprite_builder b;
        b.frame(pictures.address(0), quarter).frame(pictures.address(1), half).loop(sprite_loop::once);
        const sprite once = std::move(b).build();
        set_mouse_pointer(once);
        REQUIRE(state().frames().size() == 2);
        CHECK(state().frames()[0].duration_ms == 250);
        CHECK(state().frames()[1].duration_ms == 0);

        const sprite still = sprite::create(pictures.address(1));
        set_mouse_pointer(still);
        check_shown(state());
        REQUIRE(state().frames().size() == 1);
        CHECK(state().frames()[0].duration_ms == 0);
        CHECK(pixel(state().frames()[0].picture, 0, 0) == white);
    }

    TEST_CASE("the frames are read with the painter's defaults, not the current scene's state") {
        test::test_application h("mouse pointer painter state");
        auto pictures = sheet({{red, blue, anchor::top_left}});
        // Added onto the transparent target, the frame would keep the target's alpha 0.
        set_draw_blend_mode(blend_mode::add);
        set_draw_color(green);
        const sprite still = sprite::create(pictures.address(0));
        set_mouse_pointer(still);
        CHECK(pixel(state().frames()[0].picture, 0, 0) == blue);
        CHECK(pixel(state().frames()[0].picture, 3, 3) == red);
        CHECK(get_draw_blend_mode() == blend_mode::add);  // the scene's state is its own
    }

    TEST_CASE("a sprite's frames must share a size and a pivot: a pointer has one hotspot") {
        test::test_application h("mouse pointer frame checks");
        auto pictures = sheet({{red, blue, anchor::top_left},
                               {green, white, anchor::top_left, {5, 4}},
                               {green, white, anchor::centre}});
        {
            sprite_builder b;
            b.frame(pictures.address(0), quarter).frame(pictures.address(1), quarter);
            const sprite sizes = std::move(b).build();
            CHECK_THROWS_WITH_AS(set_mouse_pointer(sizes), doctest::Contains("of one size"), std::runtime_error);
        }
        {
            sprite_builder b;
            b.frame(pictures.address(0), quarter).frame(pictures.address(2), quarter);
            const sprite pivots = std::move(b).build();
            CHECK_THROWS_WITH_AS(set_mouse_pointer(pivots), doctest::Contains("one hotspot"), std::runtime_error);
        }
        CHECK(detail::maybe_mouse_pointer() == nullptr);
    }

    TEST_CASE("a pointer SDL refuses is logged, and the one shown before stays") {
        test::test_application h("mouse pointer refused");
        set_mouse_pointer(picture(red, blue), anchor::pixel(1, 1));
        auto& s = state();
        const SDL_Cursor* before = s.cursor().get();

        // SDL refuses an animated cursor whose frames differ in size (the public calls ENFORCE
        // it first; the state is driven directly to reach SDL's own refusal).
        std::vector <detail::mouse_pointer_state::frame> uneven;
        uneven.push_back({picture(green, white), 100});
        uneven.push_back({picture(green, white, dim{5, 4}), 100});
        failsafe::logger::backends::scoped_log_capture logs;
        s.set(std::move(uneven), fpoint{0.0f, 0.0f}, 0);
        CHECK(logs.contains("set_mouse_pointer()"));
        CHECK(s.cursor().get() == before);
        check_shown(s);
        REQUIRE(s.frames().size() == 1);
        CHECK(pixel(s.frames()[0].picture, 0, 0) == blue);
        CHECK(s.hotspot().x == 1.0f);
    }

    TEST_CASE("reset points with the system's arrow again") {
        test::test_application h("mouse pointer reset");
        CHECK_NOTHROW(reset_mouse_pointer());   // with nothing set
        CHECK(sdlpp::get_cursor() == sdlpp::get_default_cursor());

        set_mouse_pointer(picture(red, blue));
        REQUIRE(sdlpp::get_cursor() != sdlpp::get_default_cursor());
        reset_mouse_pointer();
        CHECK(sdlpp::get_cursor() == sdlpp::get_default_cursor());
        CHECK(state().frames().empty());
        CHECK(state().scale() == 0);
        CHECK_FALSE(state().cursor().is_valid());

        // Nothing to make again at a new scale.
        state().refresh();
        CHECK_FALSE(state().cursor().is_valid());
    }

    TEST_CASE("resume_pointer: where a pointer is, as the frames still to play") {
        using steps = std::vector <detail::pointer_step>;
        const std::vector <std::uint32_t> still{0};
        const std::vector <std::uint32_t> once{100, 200, 0};
        const std::vector <std::uint32_t> loop{100, 200, 300};

        auto r = detail::resume_pointer(still, 5000);
        CHECK(r.steps == steps{{0, 0}});

        r = detail::resume_pointer(once, 0);
        CHECK(r.steps == steps{{0, 100}, {1, 200}, {2, 0}});
        CHECK(r.begins_at_ms == 0);
        r = detail::resume_pointer(once, 99);
        CHECK(r.steps == steps{{0, 1}, {1, 200}, {2, 0}});
        CHECK(r.begins_at_ms == 99);   // where it is, not where its frame began
        r = detail::resume_pointer(once, 100);
        CHECK(r.steps == steps{{1, 200}, {2, 0}});
        CHECK(r.begins_at_ms == 100);
        r = detail::resume_pointer(once, 300);
        CHECK(r.steps == steps{{2, 0}});

        r = detail::resume_pointer(loop, 0);
        CHECK(r.steps == steps{{0, 100}, {1, 200}, {2, 300}});
        CHECK(r.begins_at_ms == 0);
        r = detail::resume_pointer(loop, 299);
        CHECK(r.steps == steps{{1, 200}, {2, 300}, {0, 100}});
        CHECK(r.begins_at_ms == 100);
        r = detail::resume_pointer(loop, 600 * 3 + 300);
        CHECK(r.steps == steps{{2, 300}, {0, 100}, {1, 200}});
        CHECK(r.begins_at_ms == 300);
    }

    TEST_CASE("made again at a new scale, an animation goes on from the frame it is on") {
        test::test_application h(presented(3));
        auto& s = detail::require_mouse_pointer();

        SUBCASE("played once: it does not play again") {
            s.set(frames_of({blue, green, white}, {100, 200, 0}), fpoint{0.0f, 0.0f}, 1000);
            CHECK(s.made_durations() == std::vector <std::uint32_t>{100, 200, 0});

            resize_unseen(64);
            s.refresh(1150);   // on frame 1, 150 ms of it left
            CHECK(s.scale() == 2);
            check_shown(s);
            CHECK(made_corners(s) == std::vector <color>{green, white});
            CHECK(s.made_durations() == std::vector <std::uint32_t>{150, 0});

            resize_unseen(96);
            s.refresh(1320);   // 320 ms from frame 0, as set: on the last frame for good
            CHECK(s.scale() == 3);
            check_shown(s);
            CHECK(made_corners(s) == std::vector <color>{white});
            CHECK(s.made_durations() == std::vector <std::uint32_t>{0});
            CHECK(s.frames().size() == 3);   // all kept
        }
        SUBCASE("looping: it goes on from the frame it is on") {
            s.set(frames_of({blue, green, white}, {100, 200, 300}), fpoint{0.0f, 0.0f}, 1000);

            resize_unseen(64);
            s.refresh(1000 + 2 * 600 + 150);   // on frame 1
            CHECK(made_corners(s) == std::vector <color>{green, white, blue});
            CHECK(s.made_durations() == std::vector <std::uint32_t>{200, 300, 100});

            // Frame 1 started again at 2350, so frame 0 counts as begun at 2250: at 2900 the
            // cycle is 650 ms in, back on frame 0.
            resize_unseen(96);
            s.refresh(2900);
            CHECK(made_corners(s) == std::vector <color>{blue, green, white});
            CHECK(s.made_durations() == std::vector <std::uint32_t>{100, 200, 300});
        }
    }

    TEST_CASE("a second application points anew") {
        test::test_application h("mouse pointer restart");
        set_mouse_pointer(picture(red, blue));
        h.restart();
        CHECK(detail::maybe_mouse_pointer() == nullptr);
        CHECK(sdlpp::get_cursor() == sdlpp::get_default_cursor());
        set_mouse_pointer(picture(green, white));
        check_shown(state());
        CHECK(pixel(state().frames()[0].picture, 0, 0) == white);
    }

    TEST_CASE("reset points with the system's arrow whatever cursor is shown") {
        // Something else may show a cursor (a UI backend's system cursors): reset still means
        // the arrow, with a pointer set or without.
        test::test_application h("mouse pointer reset over another cursor");
        const image other = picture(green, white);
        SDL_Cursor* wait = SDL_CreateColorCursor(other.get(), 0, 0);   // the dummy driver has no system cursors
        REQUIRE(wait != nullptr);

        REQUIRE(SDL_SetCursor(wait));
        reset_mouse_pointer();
        CHECK(sdlpp::get_cursor() == sdlpp::get_default_cursor());

        set_mouse_pointer(picture(red, blue));
        REQUIRE(SDL_SetCursor(wait));
        reset_mouse_pointer();
        CHECK(sdlpp::get_cursor() == sdlpp::get_default_cursor());
        SDL_DestroyCursor(wait);
    }

    TEST_CASE("the pointer goes with the application") {
        {
            test::test_application h("mouse pointer lifetime");
            set_mouse_pointer(picture(red, blue));
            REQUIRE(detail::maybe_mouse_pointer() != nullptr);
        }
        CHECK(detail::maybe_mouse_pointer() == nullptr);
    }
}
