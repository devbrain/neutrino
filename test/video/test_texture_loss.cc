//
// After a render reset every texture is made again behind the same object and refilled by what
// its owner gave -- a fixed texture by its producer, a target or streaming texture by its
// restorer, an atlas by its producer -- or, under texture_loss_policy::cpu_images, from the CPU
// copy the engine kept. What cannot be refilled, a lost device, and any reset under
// texture_loss_policy::abend end the application: the event handler throws, naming what was
// lost and where it was made.
//
// The dummy renderer loses nothing, so the tests check that each texture was made again (a new
// SDL texture behind the same object) and that its pixels came from its source.
//
#include <doctest/doctest.h>

#include <neutrino/application.hh>
#include <neutrino/video/atlas/image_atlas.hh>
#include <neutrino/video/atlas/picture_loader.hh>
#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/image_bank_builder.hh>
#include <neutrino/video/image/image_builder.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/painter/draw_texture.hh>
#include <neutrino/video/painter/painter_state.hh>
#include <neutrino/video/painter/primitives.hh>
#include <neutrino/video/text/draw_text.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/glyph_atlas.hh>
#include <neutrino/video/text/glyph_mapping.hh>
#include <neutrino/video/texture/texture.hh>

#include "test_application.hh"
#include "image_atlas_access.hh"
#include "services/service_access.hh"
#include "video/atlas/texture_registry.hh"

#include <sdlpp/video/surface.hh>
#include <sdlpp/video/texture.hh>

#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace neutrino;

namespace {
    [[nodiscard]] application_config config_with(texture_loss_policy policy) {
        application_config cfg;
        cfg.title = "texture loss";
        cfg.width = 100;
        cfg.height = 100;
        cfg.flags = sdlpp::window_flags::hidden;
        cfg.texture_loss = policy;
        return cfg;
    }

    [[nodiscard]] SDL_Event event_of(SDL_EventType type) {
        SDL_Event ev{};
        ev.type = type;
        return ev;
    }

    // What the reset ended the application with; empty when it did not.
    [[nodiscard]] std::string failure_of(test::test_application& app, SDL_EventType type) {
        try {
            app.feed(event_of(type));
        } catch (const std::exception& e) {
            return e.what();
        }
        return {};
    }

    [[nodiscard]] bool contains(const std::string& text, const std::string& part) {
        return text.find(part) != std::string::npos;
    }

    // "test_texture_loss.cc:<line>": how a lost texture names where it was made.
    [[nodiscard]] std::string made_here(int line) {
        return "test_texture_loss.cc:" + std::to_string(line);
    }

    [[nodiscard]] SDL_Texture* raw(const texture& t) {
        return t.native().get();
    }

    [[nodiscard]] image solid(dim size, color c) {
        auto b = rgba_image_builder(size);
        for (int y = 0; y < size.height; ++y) {
            for (int x = 0; x < size.width; ++x) {
                b.set(x, y, c);
            }
        }
        return std::move(b).build();
    }

    // Every pixel a colour of its own, all opaque.
    [[nodiscard]] color pixel_of(int x, int y) {
        return color{static_cast <std::uint8_t>(40 + 60 * x), static_cast <std::uint8_t>(60 + 90 * y), 200, 255};
    }

    constexpr dim sample_size{3, 2};

    [[nodiscard]] image sample() {
        auto b = rgba_image_builder(sample_size);
        for (int y = 0; y < sample_size.height; ++y) {
            for (int x = 0; x < sample_size.width; ++x) {
                b.set(x, y, pixel_of(x, y));
            }
        }
        return std::move(b).build();
    }

    [[nodiscard]] texture make_target(dim size) {
        auto t = texture::create(size, texture_access::target);
        REQUIRE(t.has_value());
        return std::move(*t);
    }

    // What @p draw leaves on a fresh 16x16 target cleared to black.
    [[nodiscard]] image drawn(const std::function <void()>& draw) {
        auto t = make_target(dim{16, 16});
        const auto bound = t.bind(colors::black);
        draw();
        return get_renderer().read_pixels().value();
    }

    [[nodiscard]] color at(const image& img, int x, int y) {
        const auto px = img.get_pixel(x, y);
        REQUIRE(px.has_value());
        return *px;
    }

    [[nodiscard]] bool same_rgb(const color& a, const color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }

    [[nodiscard]] bool same_pixels(const image& a, const image& b) {
        if (a.width() != b.width() || a.height() != b.height()) {
            return false;
        }
        for (int y = 0; y < static_cast <int>(a.height()); ++y) {
            for (int x = 0; x < static_cast <int>(a.width()); ++x) {
                const color p = at(a, x, y);
                const color q = at(b, x, y);
                if (p.r != q.r || p.g != q.g || p.b != q.b || p.a != q.a) {
                    return false;
                }
            }
        }
        return true;
    }

    // @p picture drawn at (4, 4) shows the sample pixel for pixel.
    void check_draws_sample(atlas_address picture) {
        const image frame = drawn([&] { draw_picture(point{4, 4}, picture); });
        for (int y = 0; y < sample_size.height; ++y) {
            for (int x = 0; x < sample_size.width; ++x) {
                CHECK(same_rgb(at(frame, 4 + x, 4 + y), pixel_of(x, y)));
            }
        }
    }

    [[nodiscard]] const texture& page_of(atlas_address picture) {
        return require_texture_registry().get(picture.atlas, picture.picture_idx).first;
    }
}

TEST_SUITE("neutrino::video texture loss") {
    TEST_CASE("a device reset makes every texture again behind the same object and refills it") {
        test::test_application app("device reset refills");
        int produced = 0;
        auto fixed = texture::from_image(solid(dim{2, 2}, colors::red), [&] {
            ++produced;
            return solid(dim{2, 2}, colors::red);
        });
        REQUIRE(fixed.has_value());
        fixed->set_filter(texture_filter::linear);

        auto target = make_target(dim{4, 4});
        int restored = 0;
        const texture* restored_with = nullptr;
        target.on_lost([&](texture& t) {
            ++restored;
            restored_with = &t;
            t.compose([] { draw_rect_fill(rect{0, 0, 4, 4}, colors::blue); });
        });
        auto stream = texture::create(dim{2, 1}, texture_access::streaming);
        REQUIRE(stream.has_value());

        SDL_Texture* const fixed_before = raw(*fixed);
        SDL_Texture* const target_before = raw(target);
        SDL_Texture* const stream_before = raw(*stream);

        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(produced == 1);
        CHECK(restored == 1);
        CHECK(restored_with == &target);
        CHECK(raw(*fixed) != fixed_before);
        CHECK(raw(target) != target_before);
        CHECK(raw(*stream) != stream_before); // made again, empty: its owner refills it
        CHECK(fixed->size() == dim{2, 2});
        CHECK(stream->access() == texture_access::streaming);

        // Refilled from their sources, and the filter kept.
        const image frame = drawn([&] { draw_texture(*fixed, rect{0, 0, 2, 2}); });
        CHECK(same_rgb(at(frame, 1, 1), colors::red));
        CHECK(same_rgb(at(target.to_image(), 3, 3), colors::blue));
        const auto mode = fixed->native().get_scale_mode();
        REQUIRE(mode.has_value());
        CHECK(*mode == sdlpp::scale_mode::linear);
    }

    TEST_CASE("a targets reset refills only target textures, by their restorers, in place") {
        test::test_application app("targets reset refills");
        int produced = 0;
        auto fixed = texture::from_image(solid(dim{2, 2}, colors::red), [&] {
            ++produced;
            return solid(dim{2, 2}, colors::red);
        });
        REQUIRE(fixed.has_value());
        auto target = make_target(dim{4, 4});
        int restored = 0;
        target.on_lost([&](texture& t) {
            ++restored;
            t.fill(colors::blue);
        });
        auto stream = texture::create(dim{2, 1}, texture_access::streaming);
        REQUIRE(stream.has_value());
        SDL_Texture* const fixed_before = raw(*fixed);
        SDL_Texture* const target_before = raw(target);
        SDL_Texture* const stream_before = raw(*stream);

        CHECK(failure_of(app, SDL_EVENT_RENDER_TARGETS_RESET).empty());
        CHECK(produced == 0);
        CHECK(restored == 1);
        CHECK(raw(*fixed) == fixed_before);
        CHECK(raw(target) == target_before);
        CHECK(raw(*stream) == stream_before);
        CHECK(same_rgb(at(target.to_image(), 0, 0), colors::blue));
    }

    TEST_CASE("a target texture without a restorer is lost, which ends the application, naming it") {
        test::test_application app("target without restorer");
        auto t = texture::create(dim{5, 3}, texture_access::target);
        const int line = __LINE__ - 1;
        REQUIRE(t.has_value());

        SUBCASE("at a targets reset") {
            const auto why = failure_of(app, SDL_EVENT_RENDER_TARGETS_RESET);
            CHECK(contains(why, "SDL_EVENT_RENDER_TARGETS_RESET"));
            CHECK(contains(why, "lost 1 texture:"));
            CHECK(contains(why, "a 5x3 target texture made at "));
            CHECK(contains(why, made_here(line)));
            CHECK(contains(why, "has no restorer (texture::on_lost)"));
        }
        SUBCASE("at a device reset") {
            const auto why = failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET);
            CHECK(contains(why, "SDL_EVENT_RENDER_DEVICE_RESET"));
            CHECK(contains(why, made_here(line)));
            CHECK(contains(why, "has no restorer (texture::on_lost)"));
        }
    }

    TEST_CASE("a fixed texture without a producer is lost at a device reset, not at a targets reset") {
        test::test_application app("fixed without producer");
        auto t = texture::from_image(solid(dim{2, 2}, colors::red));
        const int line = __LINE__ - 1;
        REQUIRE(t.has_value());
        CHECK(failure_of(app, SDL_EVENT_RENDER_TARGETS_RESET).empty());
        const auto why = failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET);
        CHECK(contains(why, "a 2x2 fixed texture made at "));
        CHECK(contains(why, made_here(line)));
        CHECK(contains(why, "has no producer (texture::from_image)"));
    }

    TEST_CASE("under cpu_images a fixed texture without a producer comes back from its image") {
        test::test_application app(config_with(texture_loss_policy::cpu_images));
        image img = solid(dim{2, 2}, colors::red);
        auto kept = texture::from_image(img);
        REQUIRE(kept.has_value());
        REQUIRE(img.fill(colors::lime_green).has_value()); // the texture's copy is its own
        int produced = 0;
        auto with_producer = texture::from_image(solid(dim{2, 2}, colors::blue), [&] {
            ++produced;
            return solid(dim{2, 2}, colors::blue);
        });
        REQUIRE(with_producer.has_value());
        SDL_Texture* const before = raw(*kept);

        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(raw(*kept) != before);
        CHECK(produced == 1); // a producer still wins
        const image frame = drawn([&] {
            draw_texture(*kept, rect{0, 0, 2, 2});
            draw_texture(*with_producer, rect{2, 0, 2, 2});
        });
        CHECK(same_rgb(at(frame, 1, 1), colors::red));
        CHECK(same_rgb(at(frame, 3, 1), colors::blue));
    }

    TEST_CASE("under cpu_images an image of any palette, or of under 8 bits per pixel, comes back") {
        test::test_application app(config_with(texture_loss_policy::cpu_images));
        // A palette of only white: SDL's surface conversion refuses it.
        const palette white = load_palette(std::vector <std::uint8_t>(4 * 3, 255), palette_encoding::rgb8);
        auto b = indexed_image_builder({2, 2}, white, std::nullopt);
        auto all_white = texture::from_image(std::move(b).build());
        REQUIRE(all_white.has_value());
        // INDEX4: two pixels a byte, a row of 3 in 2 bytes. Indices 1 (red) and 2 (blue).
        auto four = image::create_rgb(3, 2, pixel_format::INDEX4MSB);
        REQUIRE(four.has_value());
        const palette rb = load_palette(std::vector <std::uint8_t>{0, 0, 0, 255, 0, 0, 0, 0, 255}, palette_encoding::rgb8);
        REQUIRE(four->set_palette(rb).has_value());
        const auto bytes = four->pixels();
        for (int y = 0; y < 2; ++y) {
            bytes[static_cast <std::size_t>(y) * four->pitch()] = 0x12;     // red, blue
            bytes[static_cast <std::size_t>(y) * four->pitch() + 1] = 0x20; // blue
        }
        auto small = texture::from_image(*four);
        REQUIRE(small.has_value());
        // RGB888 (XRGB8888): 24 bits of colour in 4 bytes a pixel; the last of a row comes back too.
        auto b4 = rgba_image_builder({4, 1});
        b4.set(0, 0, colors::black);
        b4.set(1, 0, colors::black);
        b4.set(2, 0, colors::black);
        b4.set(3, 0, color{0, 255, 0, 255});
        auto padded = std::move(b4).build().convert(pixel_format::RGB888);
        REQUIRE(padded.has_value());
        auto wide = texture::from_image(*padded);
        REQUIRE(wide.has_value());

        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        const image frame = drawn([&] {
            draw_texture(*all_white, rect{0, 0, 2, 2});
            draw_texture(*small, rect{4, 0, 3, 2});
            draw_texture(*wide, rect{8, 0, 4, 1});
        });
        CHECK(same_rgb(at(frame, 11, 0), color{0, 255, 0, 255}));
        CHECK(same_rgb(at(frame, 1, 1), colors::white));
        CHECK(same_rgb(at(frame, 4, 1), color{255, 0, 0, 255}));
        CHECK(same_rgb(at(frame, 5, 1), color{0, 0, 255, 255}));
        CHECK(same_rgb(at(frame, 6, 1), color{0, 0, 255, 255}));
    }

    TEST_CASE("an adopted fixed texture is lost at a device reset, under cpu_images too, naming adopt") {
        test::test_application app(config_with(texture_loss_policy::cpu_images));
        auto made = sdlpp::texture::create(get_renderer(), solid(dim{2, 2}, colors::red));
        REQUIRE(made.has_value());
        const texture adopted = texture::adopt(std::move(*made));
        const int line = __LINE__ - 1;
        const auto why = failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET);
        CHECK(contains(why, "a 2x2 fixed texture made at "));
        CHECK(contains(why, made_here(line)));
        CHECK(contains(why, "was adopted (texture::adopt): it has no image to be made again from"));
    }

    TEST_CASE("under cpu_images a target texture still needs its restorer") {
        test::test_application app(config_with(texture_loss_policy::cpu_images));
        auto t = make_target(dim{4, 4});
        CHECK(contains(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET), "has no restorer"));
    }

    TEST_CASE("a producer that gives an image of another size, or throws, loses its texture") {
        test::test_application app("bad producer");
        SUBCASE("another size") {
            auto t = texture::from_image(solid(dim{2, 2}, colors::red), [] { return solid(dim{3, 3}, colors::red); });
            REQUIRE(t.has_value());
            CHECK(contains(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET), "its producer gave a 3x3 image"));
        }
        SUBCASE("throws") {
            auto t = texture::from_image(solid(dim{2, 2}, colors::red), []() -> image {
                throw std::runtime_error("the file is gone");
            });
            REQUIRE(t.has_value());
            CHECK(contains(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET), "its producer threw: the file is gone"));
        }
    }

    TEST_CASE("a restorer that throws loses its texture; the others are still restored") {
        test::test_application app("throwing restorer");
        auto bad = make_target(dim{4, 4});
        bad.on_lost([](texture&) { throw std::runtime_error("boom"); });
        auto good = make_target(dim{4, 4});
        int restored = 0;
        good.on_lost([&](texture&) { ++restored; });
        const auto why = failure_of(app, SDL_EVENT_RENDER_TARGETS_RESET);
        CHECK(contains(why, "lost 1 texture:"));
        CHECK(contains(why, "its restorer threw: boom"));
        CHECK(restored == 1);
    }

    TEST_CASE("a restorer draws with a painter state of its own, the defaults, a scene current or not") {
        // An application handles a reset outside every scene, and a painter call needs one
        // current: each restorer runs with a painter state of its own.
        // It starts from the defaults, and what it sets stays with it: neither the next
        // restorer nor the scene current around the reset sees it.
        test::test_application app("restorer painter state");
        auto first = make_target(dim{4, 4});
        auto second = make_target(dim{4, 4});
        std::vector <painter_state> seen;
        const auto restore = [&seen](texture& t) {
            seen.push_back(get_painter_state());
            t.compose([] { draw_rect_fill(rect{1, 1, 2, 2}, colors::blue); });
            set_draw_color(colors::red);
            set_draw_blend_mode(blend_mode::add);
            set_line_style(line_style::dashed());
        };
        first.on_lost(restore);
        second.on_lost(restore);

        const auto check_resets = [&] {
            for (const SDL_EventType reset : {SDL_EVENT_RENDER_TARGETS_RESET, SDL_EVENT_RENDER_DEVICE_RESET}) {
                CAPTURE(static_cast <int>(reset));
                seen.clear();
                CHECK(failure_of(app, reset).empty());
                REQUIRE(seen.size() == 2);
                for (const painter_state& s : seen) {
                    CHECK(s.draw_color == painter_state{}.draw_color);
                    CHECK(s.blend == blend_mode::blend);
                    CHECK(s.line == line_style{});
                    CHECK_FALSE(s.clip.has_value());
                }
                for (const texture* t : {&first, &second}) {
                    const image restored = t->to_image();
                    CHECK(same_rgb(at(restored, 1, 1), colors::blue));
                    CHECK(at(restored, 0, 0).a == 0);
                }
            }
        };

        SUBCASE("no scene current, as an application handles it") {
            app.leave_scene();
            check_resets();
        }
        SUBCASE("a scene current: its state is its own") {
            const painter_state own{colors::lime_green, blend_mode::mul, line_style::dotted(), rect{0, 0, 2, 2}};
            push_state(own);
            check_resets();
            const painter_state after = get_painter_state();
            CHECK(after.draw_color == own.draw_color);
            CHECK(after.blend == own.blend);
            CHECK(after.line == own.line);
            REQUIRE(after.clip.has_value());
            CHECK(after.clip->w == 2);
            pop_state();
        }
    }

    TEST_CASE("a restorer that leaves a push_state() loses its texture, the push undone") {
        test::test_application app("restorer push left");
        app.leave_scene();
        auto t = make_target(dim{4, 4});
        t.on_lost([](texture&) {
            push_state();
            set_draw_color(colors::red);
        });
        const auto why = failure_of(app, SDL_EVENT_RENDER_TARGETS_RESET);
        CHECK(contains(why, "lost 1 texture:"));
        CHECK(contains(why, "its restorer threw:"));
        CHECK(contains(why, "push_state() not popped"));
    }

    TEST_CASE("several lost textures are all named, in the order they were made") {
        test::test_application app("several lost");
        auto first = texture::create(dim{1, 2}, texture_access::target);
        auto second = texture::create(dim{3, 4}, texture_access::target);
        REQUIRE(first.has_value());
        REQUIRE(second.has_value());
        const auto why = failure_of(app, SDL_EVENT_RENDER_TARGETS_RESET);
        CHECK(contains(why, "lost 2 textures:"));
        const auto one = why.find("a 1x2 target texture");
        const auto two = why.find("a 3x4 target texture");
        REQUIRE(one != std::string::npos);
        REQUIRE(two != std::string::npos);
        CHECK(one < two);
    }

    TEST_CASE("under texture_loss_policy::abend any render reset ends the application") {
        test::test_application app(config_with(texture_loss_policy::abend));
        auto t = make_target(dim{4, 4});
        int restored = 0;
        t.on_lost([&](texture&) { ++restored; });
        SUBCASE("a targets reset") {
            const auto why = failure_of(app, SDL_EVENT_RENDER_TARGETS_RESET);
            CHECK(contains(why, "SDL_EVENT_RENDER_TARGETS_RESET"));
            CHECK(contains(why, "texture_loss_policy::abend"));
        }
        SUBCASE("a device reset") {
            const auto why = failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET);
            CHECK(contains(why, "SDL_EVENT_RENDER_DEVICE_RESET"));
            CHECK(contains(why, "texture_loss_policy::abend"));
        }
        CHECK(restored == 0);
    }

    TEST_CASE("a lost device ends the application, whatever the policy") {
        test::test_application app(config_with(texture_loss_policy::cpu_images));
        CHECK(contains(failure_of(app, SDL_EVENT_RENDER_DEVICE_LOST), "SDL_EVENT_RENDER_DEVICE_LOST"));
    }

    TEST_CASE("a moved texture keeps its restorer; a destroyed one is forgotten") {
        test::test_application app("moved and destroyed");
        std::vector <texture> kept;
        {
            auto t = make_target(dim{4, 4});
            t.on_lost([](texture& self) { self.fill(colors::blue); });
            kept.push_back(std::move(t));
            auto dropped = make_target(dim{4, 4}); // no restorer: would be lost if remembered
        }
        kept.reserve(8); // moves it again
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(same_rgb(at(kept.front().to_image(), 0, 0), colors::blue));
        const texture moved = std::move(kept.front());
        CHECK_THROWS(kept.front().on_lost([](texture&) {})); // a moved-from texture has nothing to restore
    }

    TEST_CASE("a restorer may drop a texture the reset has not reached yet, and make new ones") {
        test::test_application app("restorer drops and makes");
        std::optional <texture> later;
        std::vector <texture> made_during;
        auto first = make_target(dim{4, 4});
        first.on_lost([&](texture&) {
            later.reset();                                          // not restored after this
            made_during.push_back(make_target(dim{4, 4}));          // made on the new device: not restored
        });
        later.emplace(make_target(dim{4, 4}));                      // no restorer: lost if reached
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK_FALSE(later.has_value());
        CHECK(made_during.size() == 1);
    }

    TEST_CASE("a producer or a restorer may move or drop its own texture") {
        test::test_application app("producer moves or drops");
        std::vector <texture> textures;
        SUBCASE("a producer moves it") {
            textures.reserve(1);
            auto t = texture::from_image(solid(dim{2, 2}, colors::red), [&] {
                auto more = texture::from_image(solid(dim{1, 1}, colors::white)); // made on the new device
                REQUIRE(more.has_value());
                textures.push_back(std::move(*more)); // the vector grows: the texture restored moves
                return solid(dim{2, 2}, colors::blue);
            });
            REQUIRE(t.has_value());
            textures.push_back(std::move(*t));
            CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
            REQUIRE(textures.size() == 2);
            const image frame = drawn([&] { draw_texture(textures.front(), rect{0, 0, 2, 2}); });
            CHECK(same_rgb(at(frame, 1, 1), colors::blue));
        }
        SUBCASE("a producer drops it") {
            auto t = texture::from_image(solid(dim{2, 2}, colors::red), [&] {
                textures.clear();
                return solid(dim{2, 2}, colors::blue);
            });
            REQUIRE(t.has_value());
            textures.push_back(std::move(*t));
            CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
            CHECK(textures.empty());
        }
        SUBCASE("a restorer drops it") {
            textures.push_back(make_target(dim{4, 4}));
            textures.back().on_lost([&](texture&) { textures.clear(); });
            CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
            CHECK(textures.empty());
        }
    }

    TEST_CASE("on_lost is for target and streaming textures") {
        test::test_application app("on_lost access");
        auto fixed = texture::from_image(solid(dim{2, 2}, colors::red));
        REQUIRE(fixed.has_value());
        CHECK_THROWS(fixed->on_lost([](texture&) {}));
        auto stream = texture::create(dim{2, 1}, texture_access::streaming);
        REQUIRE(stream.has_value());
        CHECK_NOTHROW(stream->on_lost([](texture&) {}));
    }

    TEST_CASE("a device reset uploads an atlas again from its producer, behind the same pages") {
        test::test_application app("atlas producer");
        int produced = 0;
        const atlas uploaded = atlas::create(build_atlas(sample()), atlas_texture_format::automatic,
                                             texture_filter::nearest, [&] {
                                                 ++produced;
                                                 return build_atlas(sample());
                                             });
        const atlas_address picture = uploaded.address(0);
        const texture* const page = &page_of(picture);
        SDL_Texture* const before = raw(*page);

        CHECK(failure_of(app, SDL_EVENT_RENDER_TARGETS_RESET).empty());
        CHECK(produced == 0); // atlases are not targets
        CHECK(raw(*page) == before);

        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(produced == 1);
        CHECK(&page_of(picture) == page);
        CHECK(raw(*page) != before);
        const auto mode = page->native().get_scale_mode();
        REQUIRE(mode.has_value());
        CHECK(*mode == sdlpp::scale_mode::nearest);
        check_draws_sample(picture);
    }

    TEST_CASE("an atlas keeps its pictures' pivots through a device reset") {
        test::test_application app("atlas pivots after reset");
        const auto bank = [](anchor pivot) {
            image_bank b;
            b.entries.push_back({sample(), 0, pivot});
            return build_atlas(b);
        };
        // The producer gives the pixels again; the pivots are the ones the atlas was made with.
        const atlas uploaded = atlas::create(bank(anchor::bottom_centre), atlas_texture_format::automatic,
                                             texture_filter::nearest, [&] { return bank(anchor::top_left); });
        const picture_properties before = get_picture_properties(uploaded.address(0));
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        const picture_properties after = get_picture_properties(uploaded.address(0));
        CHECK(after.rect == before.rect);
        CHECK(after.pivot == before.pivot);
        CHECK(after.pivot == fpoint{static_cast <float>(sample_size.width) / 2.0f,
                                    static_cast <float>(sample_size.height)});
    }

    TEST_CASE("an atlas without a producer is lost under producers, kept under cpu_images") {
        SUBCASE("producers") {
            test::test_application app("atlas without producer");
            const atlas uploaded = atlas::create(build_atlas(sample()));
            const int line = __LINE__ - 1;
            const auto why = failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET);
            CHECK(contains(why, "(1 page) registered at "));
            CHECK(contains(why, made_here(line)));
            CHECK(contains(why, "has no producer (atlas::create)"));
        }
        SUBCASE("cpu_images") {
            test::test_application app(config_with(texture_loss_policy::cpu_images));
            const atlas uploaded = atlas::create(build_atlas(sample()), atlas_texture_format::automatic,
                                                 texture_filter::nearest);
            const atlas_address picture = uploaded.address(0);
            SDL_Texture* const before = raw(page_of(picture));
            CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
            CHECK(raw(page_of(picture)) != before);
            check_draws_sample(picture);
        }
    }

    TEST_CASE("an atlas producer must give back the same pages with the pictures where they were") {
        test::test_application app("atlas producer mismatch");
        SUBCASE("a page of another size") {
            const atlas uploaded = atlas::create(build_atlas(sample()), atlas_texture_format::automatic,
                                                 texture_filter::nearest,
                                                 [] { return build_atlas(solid(dim{7, 5}, colors::red)); });
            CHECK(contains(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET), "its producer gave page 0 as 7x5"));
        }
        SUBCASE("a picture placed elsewhere") {
            image_atlas cpu = build_atlas(sample());
            const auto place = atlas_test::place(cpu, 0);
            const atlas uploaded = atlas::create(
                std::move(cpu), atlas_texture_format::automatic, texture_filter::nearest, [place] {
                    image_atlas again = build_atlas(sample());
                    auto pages = std::vector <image>{};
                    auto copy = atlas_test::page(again, 0).duplicate();
                    REQUIRE(copy.has_value());
                    pages.push_back(std::move(*copy));
                    rect moved = place.dest;
                    moved.w -= 1;
                    return detail::image_atlas_access::make(again.id(), {{place.page, moved}}, std::move(pages));
                });
            CHECK(contains(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET),
                           "its producer placed the pictures differently"));
        }
        SUBCASE("a producer that throws") {
            const atlas uploaded = atlas::create(build_atlas(sample()), atlas_texture_format::automatic,
                                                 texture_filter::nearest,
                                                 []() -> image_atlas { throw std::runtime_error("no archive"); });
            CHECK(contains(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET), "its producer threw: no archive"));
        }
    }

    TEST_CASE("atlases come back before the restorers that draw from them run") {
        test::test_application app("atlases first");
        int produced = 0;
        const atlas uploaded = atlas::create(build_atlas(sample()), atlas_texture_format::automatic,
                                             texture_filter::nearest, [&] {
                                                 ++produced;
                                                 return build_atlas(sample());
                                             });
        const atlas_address picture = uploaded.address(0);
        auto board = make_target(dim{8, 8});
        int produced_when_restored = -1;
        board.on_lost([&](texture& t) {
            produced_when_restored = produced;
            t.compose([&] { draw_picture(point{0, 0}, picture); }, colors::black);
        });
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(produced_when_restored == 1);
        CHECK(same_rgb(at(board.to_image(), 2, 1), pixel_of(2, 1)));
    }

    TEST_CASE("an atlas producer may make and release atlases, its own too") {
        test::test_application app("atlas producers change the registry");
        const auto again = [] { return build_atlas(sample()); };
        std::optional <atlas> other = atlas::create(again(), atlas_texture_format::automatic, texture_filter::nearest,
                                                    again);
        const atlas_id other_id = *other;
        std::optional <atlas> self;
        self = atlas::create(again(), atlas_texture_format::automatic, texture_filter::nearest, [&] {
            self.reset();
            return again();
        });
        const atlas_id self_id = *self;
        std::vector <atlas> made_during;
        int made_during_produced = 0;
        const atlas busy = atlas::create(again(), atlas_texture_format::automatic, texture_filter::nearest, [&] {
            for (int i = 0; i < 64; i++) { // enough for the registry to grow
                made_during.push_back(atlas::create(again(), atlas_texture_format::automatic,
                                                    texture_filter::nearest, [&] {
                                                        ++made_during_produced;
                                                        return again();
                                                    }));
            }
            other.reset(); // restored already, or never
            return again();
        });

        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(made_during_produced == 0); // made on the new device
        CHECK_FALSE(require_texture_registry().contains(other_id));
        CHECK_FALSE(require_texture_registry().contains(self_id));
        check_draws_sample(busy.address(0));
        REQUIRE(made_during.size() == 64);
        check_draws_sample(made_during.back().address(0));
    }

    TEST_CASE("a texture made from an image rests untinted, whatever modulation the image carries") {
        test::test_application app("untinted uploads");
        // What a CPU blit's tint leaves on an image; SDL copies it onto a texture made from it.
        const auto tinted = [](image img) {
            REQUIRE(img.set_color_mod(colors::red).has_value());
            REQUIRE(img.set_alpha_mod(128).has_value());
            return img;
        };
        auto fixed = texture::from_image(tinted(solid(dim{2, 2}, colors::white)),
                                         [&] { return tinted(solid(dim{2, 2}, colors::white)); });
        REQUIRE(fixed.has_value());
        image_atlas cpu = build_atlas(sample());
        const auto place = atlas_test::place(cpu, 0);
        const atlas uploaded = atlas::create(
            std::move(cpu), atlas_texture_format::automatic, texture_filter::nearest, [&] {
                image_atlas again = build_atlas(sample());
                auto copy = atlas_test::page(again, 0).duplicate();
                REQUIRE(copy.has_value());
                std::vector <image> pages;
                pages.push_back(tinted(std::move(*copy)));
                return detail::image_atlas_access::make(again.id(), {{place.page, place.dest}}, std::move(pages));
            });
        const auto check_untinted = [&] {
            const image frame = drawn([&] { draw_texture(*fixed, rect{0, 0, 2, 2}); });
            CHECK(same_rgb(at(frame, 1, 1), colors::white));
            check_draws_sample(uploaded.address(0));
        };
        check_untinted(); // as made
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        check_untinted(); // as made again
    }

    TEST_CASE("text draws the same after a device reset: a font's atlas comes back from its pages") {
        test::test_application app("font after reset");
        const font f = font::create(bios_font::cga_8x8);
        // Untinted: a tint would set the textures' modulation for the draw and hide their own.
        const auto write = [&] { draw_text(point{1, 1}, "Ag", f); };
        const image before = drawn(write);
        // render_text tints the font's CPU pages, from which its atlas comes back: no tint may
        // reach the textures.
        auto picture = image::create_rgb(32, 16, pixel_format::RGBA8888);
        REQUIRE(picture.has_value());
        render_text(*picture, point{0, 0}, "Ag", f, {.color = color{255, 0, 0, 128}});

        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(same_pixels(drawn(write), before));
    }

#if defined(ONYX_FONT_HAS_LOADER_TTF)
    TEST_CASE("magnified text draws the same after a device reset: its size's atlas comes back") {
        test::test_application app("magnified font after reset");
        const auto path = std::filesystem::path(NEUTRINO_FONT_TEST_DATA_DIR) / "NotoSans-Regular-Latin1.ttf";
        std::ifstream in(path, std::ios::binary);
        REQUIRE(in.good());
        const std::vector <std::uint8_t> data{std::istreambuf_iterator <char>(in), std::istreambuf_iterator <char>()};
        const font f = font::create(data, 0, {.pixel_size = 7.0f});
        // Drawn at 14 pixels: the font's size, not the font, is what the reset makes again.
        const auto write = [&] { draw_text(point{0, 1}, "Ag", f, {.scale = 2.0f}); };
        const image before = drawn(write);

        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(same_pixels(drawn(write), before));
    }
#endif

    TEST_CASE("an indexed glyph bank font comes back from its own pages, not the RGBA copies") {
        test::test_application app("indexed font after reset");
        std::vector <std::uint8_t> rgb;
        for (int i = 0; i < 16; i++) {
            rgb.insert(rgb.end(), {static_cast <std::uint8_t>(i * 16), 0, static_cast <std::uint8_t>(255 - i * 16)});
        }
        const palette pal = load_palette(rgb, palette_encoding::rgb8);
        glyph_atlas_builder <glyph_atlas_format::indexed> b({.line_height = 4, .baseline = 3, .space_advance = 2},
                                                            pal, std::uint8_t{0});
        b.start_glyph('A', {.advance = 4.0f});
        for (int y = 0; y < 3; y++) {
            for (int x = 0; x < 3; x++) {
                b.put(x, y - 3, static_cast <std::uint8_t>(1 + x + 3 * y));
            }
        }
        b.end_glyph();
        glyph_mapping mapping;
        mapping.bind('A', 'A');
        const font f = font::create(std::move(b).build(), mapping, atlas_texture_format::automatic,
                                    texture_filter::nearest);
        const auto write = [&] { draw_text(point{2, 2}, "AA", f); };
        const image before = drawn(write);
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(same_pixels(drawn(write), before));
    }

    TEST_CASE("an indexed glyph bank font of a palette of only white is made, and comes back") {
        // White glyphs to tint: SDL's surface conversion refuses a palette of only white.
        test::test_application app("white indexed font after reset");
        const palette white = load_palette(std::vector <std::uint8_t>(16 * 3, 255), palette_encoding::rgb8);
        glyph_atlas_builder <glyph_atlas_format::indexed> b({.line_height = 4, .baseline = 3, .space_advance = 2},
                                                            white, std::uint8_t{0});
        b.start_glyph('A', {.advance = 4.0f});
        for (int y = 0; y < 3; y++) {
            for (int x = 0; x < 3; x++) {
                b.put(x, y - 3, std::uint8_t{1});
            }
        }
        b.end_glyph();
        glyph_mapping mapping;
        mapping.bind('A', 'A');
        const font f = font::create(std::move(b).build(), mapping, atlas_texture_format::automatic,
                                    texture_filter::nearest);
        const auto write = [&] { draw_text(point{2, 2}, "AA", f); };
        const image before = drawn(write);
        int white_pixels = 0;
        for (int y = 0; y < 16; ++y) {
            for (int x = 0; x < 16; ++x) {
                white_pixels += same_rgb(at(before, x, y), colors::white) ? 1 : 0;
            }
        }
        CHECK(white_pixels == 18); // two 3 x 3 glyphs, drawn white
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        CHECK(same_pixels(drawn(write), before));
    }

    TEST_CASE("load_picture(bytes) is decoded again from its own copy of the bytes") {
        test::test_application app("load_picture bytes after reset");
        auto bytes = sdlpp::save_bmp(sample());
        REQUIRE(bytes.has_value());
        const atlas loaded = load_picture(*bytes, atlas_texture_format::automatic, texture_filter::nearest);
        std::fill(bytes->begin(), bytes->end(), std::uint8_t{0}); // the caller's bytes are only borrowed
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        check_draws_sample(loaded.address(0));
    }

    TEST_CASE("load_picture(path) reads the file again; once it is gone the picture is lost") {
        test::test_application app("load_picture path after reset");
        const auto path = std::filesystem::temp_directory_path() / "neutrino_texture_loss.bmp";
        save_bmp(sample(), path);
        const atlas loaded = load_picture(path, atlas_texture_format::automatic, texture_filter::nearest);
        const int line = __LINE__ - 1;
        CHECK(failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET).empty());
        check_draws_sample(loaded.address(0));

        std::filesystem::remove(path);
        const auto why = failure_of(app, SDL_EVENT_RENDER_DEVICE_RESET);
        CHECK(contains(why, made_here(line)));
        CHECK(contains(why, "its producer threw"));
    }
}
