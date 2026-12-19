#include <doctest/doctest.h>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/world/sprite_sheet.hh>
#include <neutrino/video/world/sprite_state.hh>

#include "test_application.hh"
#include "video/atlas/atlas_registration.hh"

#include <chrono>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

TEST_SUITE("neutrino::video::sprite_state") {
    namespace {
        [[nodiscard]] neutrino::sprite_animation_frame frame(
            neutrino::flip_mode flip,
            float milliseconds) {
            return neutrino::sprite_animation_frame{
                .appearance = {
                    .flip = flip,
                    .visible = true
                },
                .duration = neutrino::sprite_animation_duration{milliseconds}
            };
        }

        [[nodiscard]] neutrino::image_atlas make_atlas() {
            auto surface = sdlpp::surface::create_rgb(4, 4, sdlpp::pixel_format_enum::RGBA8888);
            REQUIRE(surface.has_value());
            REQUIRE(surface->put_pixel(0, 0, sdlpp::colors::white).has_value());
            return neutrino::build_atlas(*surface);
        }
    }

    TEST_CASE("sprite_state_id supports invalid handles and unordered containers") {
        const neutrino::sprite_state_id invalid;

        CHECK_FALSE(invalid.valid());

        std::unordered_set <neutrino::sprite_state_id> states;
        states.insert(invalid);
        states.insert(invalid);

        CHECK(states.size() == 1);
    }

    TEST_CASE("invalid sprite resource unregisters are no-ops") {
        CHECK_NOTHROW(neutrino::unregister_sprite_state(neutrino::sprite_state_id{}));
        CHECK_NOTHROW(neutrino::unregister_sprite_animation(neutrino::sprite_animation_id{}));
        CHECK_NOTHROW(neutrino::unregister_sprite_sheet(neutrino::sprite_sheet_id{}));
        CHECK_NOTHROW(neutrino::unregister_atlas(neutrino::atlas_id{}));
    }

    TEST_CASE("sprite registration rejects dangling resource references") {
        neutrino::test::test_application test_app("Sprite registration validation test");

        CHECK_THROWS(neutrino::register_sprite_sheet(neutrino::sprite_sheet(neutrino::atlas_id{})));

        auto cpu_atlas = make_atlas();
        neutrino::sprite_sheet cpu_sheet(cpu_atlas.id());
        cpu_sheet.add_visual(neutrino::sprite_visual{.texture_rect = {0, 0, 4, 4}});
        const auto atlas = neutrino::register_atlas(std::move(cpu_atlas), neutrino::atlas_texture_format::rgba);
        const auto sheet = neutrino::register_sprite_sheet(std::move(cpu_sheet));
        const auto stale_visual = neutrino::visual_ref(sheet, 0);
        neutrino::unregister_sprite_sheet(sheet);
        neutrino::unregister_atlas(atlas);

        CHECK_THROWS(neutrino::register_sprite_animation(neutrino::sprite_animation({
            neutrino::sprite_animation_frame{
                .appearance = neutrino::sprite_appearance{.visual = stale_visual},
                .duration = neutrino::sprite_animation_duration{10.0f}
            }
        })));
    }

    TEST_CASE("a sprite state id kept from an earlier application names nothing in the next") {
        const auto make_state = [] {
            return neutrino::create_sprite_state(neutrino::register_sprite_animation(
                neutrino::sprite_animation({frame(neutrino::flip_mode::none, 10.0f)})));
        };

        neutrino::sprite_state_id earlier;
        {
            neutrino::test::test_application first("Sprite state id, first application");
            earlier = make_state();
        }

        neutrino::test::test_application second("Sprite state id, second application");
        const auto state = make_state();
        CHECK(state != earlier);
        CHECK_THROWS(static_cast <void>(neutrino::sprite_state_appearance(earlier)));
        CHECK_NOTHROW(static_cast <void>(neutrino::sprite_state_appearance(state)));
    }

    TEST_CASE("sprite states resolve animations advanced by the application loop") {
        neutrino::application_config cfg;
        cfg.title = "Sprite state animation test";
        cfg.width = 100;
        cfg.height = 100;
        cfg.flags = sdlpp::window_flags::hidden;
        cfg.target_fps = 0;
        neutrino::test::test_application test_app(cfg);

        const auto animation = neutrino::register_sprite_animation(neutrino::sprite_animation({
            frame(neutrino::flip_mode::none, 1.0f),
            frame(neutrino::flip_mode::horizontal, 50.0f)
        }, false));
        const auto state = neutrino::create_sprite_state(animation);

        CHECK(neutrino::sprite_state_appearance(state).flip == neutrino::flip_mode::none);

        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        test_app.iterate();

        CHECK(neutrino::sprite_state_appearance(state).flip == neutrino::flip_mode::horizontal);
    }

    TEST_CASE("sprite resource unregisters enforce dependency order") {
        neutrino::application_config cfg;
        cfg.title = "Sprite unregister dependency test";
        cfg.width = 100;
        cfg.height = 100;
        cfg.flags = sdlpp::window_flags::hidden;
        cfg.target_fps = 0;
        neutrino::test::test_application test_app(cfg);

        auto cpu_atlas = make_atlas();
        neutrino::sprite_sheet cpu_sheet(cpu_atlas.id());
        cpu_sheet.add_visual(neutrino::sprite_visual{.texture_rect = {0, 0, 4, 4}});
        const auto atlas = neutrino::register_atlas(std::move(cpu_atlas), neutrino::atlas_texture_format::rgba);
        const auto sheet = neutrino::register_sprite_sheet(std::move(cpu_sheet));
        const auto visual = neutrino::visual_ref(sheet, 0);

        const auto animation = neutrino::register_sprite_animation(neutrino::sprite_animation({
            neutrino::sprite_animation_frame{
                .appearance = neutrino::sprite_appearance{.visual = visual},
                .duration = neutrino::sprite_animation_duration{10.0f}
            }
        }));
        CHECK_THROWS(neutrino::unregister_sprite_sheet(sheet));

        const auto animated_state = neutrino::create_sprite_state(animation);
        CHECK_THROWS(neutrino::unregister_sprite_animation(animation));
        neutrino::unregister_sprite_state(animated_state);
        CHECK_NOTHROW(neutrino::unregister_sprite_animation(animation));

        CHECK_THROWS(neutrino::unregister_atlas(atlas));
        CHECK_NOTHROW(neutrino::unregister_sprite_sheet(sheet));
        CHECK_NOTHROW(neutrino::unregister_atlas(atlas));
    }
}
