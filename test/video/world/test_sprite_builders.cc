#include <doctest/doctest.h>
#include <neutrino/video/atlas/image_atlas.hh>

#include "test_application.hh"
#include "video/atlas/atlas_registration.hh"
#include "video/world/sprite_builders.hh"

#include <utility>

TEST_SUITE("neutrino::video old sprite builders") {
    namespace {
        struct registered_sheet {
            neutrino::atlas_id atlas;
            neutrino::sprite_sheet_id sheet;
        };

        [[nodiscard]] neutrino::image_atlas make_cpu_atlas() {
            auto surface = sdlpp::surface::create_rgb(8, 8, sdlpp::pixel_format_enum::RGBA8888);
            REQUIRE(surface.has_value());
            return neutrino::build_atlas(*surface);
        }

        [[nodiscard]] registered_sheet make_registered_sheet() {
            auto cpu_atlas = make_cpu_atlas();
            neutrino::sprite_sheet sheet(cpu_atlas.id());
            sheet.add_visual(neutrino::sprite_visual{.texture_rect = {0, 0, 8, 8}});
            const auto atlas = neutrino::register_atlas(std::move(cpu_atlas), neutrino::atlas_texture_format::rgba);
            return registered_sheet{atlas, neutrino::register_sprite_sheet(std::move(sheet))};
        }

        void unregister(registered_sheet registered) {
            neutrino::unregister_sprite_sheet(registered.sheet);
            neutrino::unregister_atlas(registered.atlas);
        }
    }

    TEST_CASE("the builders make an appearance from a visual and a timed frame from an appearance") {
        neutrino::test::test_application test_app("Sprite builders test");
        const auto registered = make_registered_sheet();
        const auto idle = neutrino::visual_ref(registered.sheet, 0);

        const auto direct = neutrino::make_sprite_appearance(idle, neutrino::flip_mode::horizontal, false);
        CHECK(direct.visual == idle);
        CHECK(direct.flip == neutrino::flip_mode::horizontal);
        CHECK_FALSE(direct.visible);

        const auto plain = neutrino::make_sprite_appearance(idle);
        CHECK(plain.visual == idle);
        CHECK(plain.flip == neutrino::flip_mode::none);
        CHECK(plain.visible);

        const auto frame = neutrino::make_sprite_animation_frame(direct, neutrino::sprite_animation_duration{75.0f});
        CHECK(frame.appearance.visual == idle);
        CHECK(frame.appearance.flip == neutrino::flip_mode::horizontal);
        CHECK(frame.duration.count() == doctest::Approx(75.0f));

        CHECK_THROWS(neutrino::make_sprite_animation_frame(plain, neutrino::sprite_animation_duration{0.0f}));
        CHECK_THROWS(neutrino::make_sprite_animation_frame(plain, neutrino::sprite_animation_duration{-1.0f}));
        unregister(registered);
    }
}
