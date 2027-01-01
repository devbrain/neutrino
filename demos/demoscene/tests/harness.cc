#include "harness.hh"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gallery/effects.hh>
#include <gallery/effect_base.hh>
#include <gallery/gallery_scene.hh>
#include <neutrino/durations.hh>
#include <neutrino/geometry_types.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/scene/base_scene.hh>
#include <neutrino/scene/scene_stack.hh>
#include <neutrino/video/color.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/text/font.hh>
#include <neutrino/video/texture/screenshot.hh>
#include <neutrino/video/texture/texture.hh>
#include <text/text_mode_canvas.hh>

namespace demoscene::test {
    namespace {
        /// The code points of UTF-8 @p text.
        [[nodiscard]] std::u32string code_points(std::string_view text) {
            std::u32string out;
            for (std::size_t i = 0; i < text.size();) {
                const auto lead = static_cast <unsigned char>(text[i]);
                const std::size_t n = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
                REQUIRE(i + n <= text.size());
                char32_t cp = n == 1 ? lead : lead & (0x7Fu >> n);
                for (std::size_t k = 1; k < n; ++k) {
                    cp = (cp << 6) | (static_cast <unsigned char>(text[i + k]) & 0x3Fu);
                }
                out += cp;
                i += n;
            }
            return out;
        }

        /// A scene that runs @p draw as it enters, and leaves: painter calls need a scene current.
        class drawing_scene final : public neutrino::base_scene {
            public:
                explicit drawing_scene(std::function <void()> draw)
                    : m_draw(std::move(draw)) {}

                void on_enter() override {
                    m_draw();
                    neutrino::pop_scene();
                }
                void fixed_update(neutrino::sim_duration, const neutrino::input_snapshot&) override {}
                void render() override {}

            private:
                std::function <void()> m_draw;
        };
    }

    void check_glyphs(neutrino::font_id font, std::string_view text) {
        for (const char32_t cp : code_points(text)) {
            CAPTURE(text);
            CAPTURE(static_cast <std::uint32_t>(cp));
            CHECK(neutrino::has_glyph(font, cp));
        }
    }

    void step(demoscene::effect_base& effect, float seconds, std::optional <neutrino::key> k, bool released) {
        neutrino::input_snapshot in;
        if (k) {
            in.set_key(*k, neutrino::button_state{.pressed = !released, .released = released, .held = !released});
        }
        effect.update(neutrino::sim_duration(seconds), in);
    }

    void step_frame(demoscene::effect_base& effect, int rate, int frame, std::optional <neutrino::key> k,
                    bool released) {
        step(effect, (frame == 0 ? 1.5f : 1.0f) / static_cast <float>(rate), k, released);
    }

    void tick_second(demoscene::effect_base& effect) {
        for (int i = 0; i < 120; ++i) {
            step(effect, 1.0f / 120.0f);
        }
    }

    const demoscene::effect_info* find_card(int number) {
        for (const demoscene::effect_info* e : demoscene::all()) {
            if (e->number == number) {
                return e;
            }
        }
        return nullptr;
    }

    std::unique_ptr <demoscene::effect_base> make_card(int number) {
        const demoscene::effect_info* card = find_card(number);
        return card != nullptr ? card->make_effect() : nullptr;
    }

    std::unique_ptr <demoscene::effect_base> make_variant(int number, int variant) {
        std::unique_ptr <demoscene::effect_base> effect = make_card(number);
        REQUIRE(effect != nullptr);
        for (int i = 0; i < variant; ++i) {
            step(*effect, 0.0f, neutrino::key::space);
        }
        return effect;
    }

    void check_source_file(std::string_view file, const neutrino::font& hud) {
        CAPTURE(file);
        CHECK(file.starts_with("effects/"));
        CHECK(file.ends_with(".cc"));
        CHECK(std::filesystem::is_regular_file(std::filesystem::path(DEMOSCENE_SOURCE_DIR) / file));
        check_glyphs(hud, file);
    }

    variants_shown check_variants(int number, std::initializer_list <std::string_view> programs) {
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> effect = make_card(number);
        REQUIRE(effect != nullptr);
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        std::set <std::string> files;
        for (const std::string_view program : programs) {
            CAPTURE(program);
            CHECK(effect->description().starts_with(program));
            check_source_file(effect->source_file(), hud);
            formulas.emplace(effect->math_formula());
            descriptions.emplace(effect->description());
            files.emplace(effect->source_file());
            step(*effect, 1.0f / 60.0f, neutrino::key::space);
        }
        CHECK(descriptions.size() == programs.size());
        CHECK(effect->description().starts_with(*programs.begin()));
        return {formulas.size(), files.size()};
    }

    bool same_rgb(const neutrino::color& a, const neutrino::color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }

    neutrino::color ega(int i) {
        const auto channel = [i](int high, int low) {
            return static_cast <std::uint8_t>(((i >> high) & 1) * 42 + ((i >> low) & 1) * 21);
        };
        return neutrino::from_vga6(channel(2, 5), channel(1, 4), channel(0, 3));
    }

    bool shows(const demoscene::text_mode_canvas& screen, int x, int y, const neutrino::color& c) {
        return screen.get_pixel(x, y) == c;
    }

    neutrino::image window_image() {
        const neutrino::image shot = neutrino::screenshot();
        auto rgb = shot.convert(neutrino::pixel_format::RGB24);
        REQUIRE(rgb);
        return std::move(*rgb);
    }

    neutrino::color pixel_at(const neutrino::image& rgb, std::size_t x, std::size_t y) {
        const std::uint8_t* c = &rgb.pixels()[y * rgb.pitch() + 3u * x];
        return neutrino::color{c[0], c[1], c[2], 255};
    }

    std::vector <neutrino::color> window_shot(neutrino::dim grid, fit how) {
        const neutrino::image rgb = window_image();
        const auto columns = static_cast <std::size_t>(grid.width);
        const auto rows = static_cast <std::size_t>(grid.height);
        std::size_t w = rgb.width();
        std::size_t h = rgb.height();
        if (how == fit::aspect) {
            w = std::min(w, rgb.height() * columns / rows);
            h = std::min(h, rgb.width() * rows / columns);
        }
        const std::size_t left = (rgb.width() - w) / 2;
        const std::size_t top = (rgb.height() - h) / 2;
        std::vector <neutrino::color> out;
        for (std::size_t y = 0; y < rows; ++y) {
            for (std::size_t x = 0; x < columns; ++x) {
                out.push_back(pixel_at(rgb, left + (2 * x + 1) * w / (2 * columns),
                                       top + (2 * y + 1) * h / (2 * rows)));
            }
        }
        return out;
    }

    std::uint32_t fnv1a(const std::vector <neutrino::color>& pixels) {
        std::uint32_t h = 2166136261u;
        for (const neutrino::color& c : pixels) {
            for (const std::uint8_t b : {c.r, c.g, c.b}) {
                h = (h ^ b) * 16777619u;
            }
        }
        return h;
    }

    std::uint32_t fnv1a(std::span <const std::uint8_t> bytes) {
        std::uint32_t h = 2166136261u;
        for (const std::uint8_t b : bytes) {
            h = (h ^ b) * 16777619u;
        }
        return h;
    }

    std::vector <neutrino::color> drawn(launcher_run& run, demoscene::effect_base& effect, neutrino::dim size) {
        std::vector <neutrino::color> out;
        neutrino::push_scene(std::make_unique <drawing_scene>([&] {
            std::optional <neutrino::texture> target =
                neutrino::texture::create(size, neutrino::texture_access::target);
            if (!target) {
                return;
            }
            target->compose([&] { effect.render(neutrino::rect{0, 0, size.width, size.height}); },
                            neutrino::colors::black);
            const auto rgb = target->to_image().convert(neutrino::pixel_format::RGB24);
            if (!rgb) {
                return;
            }
            for (std::size_t y = 0; y < static_cast <std::size_t>(size.height); ++y) {
                for (std::size_t x = 0; x < static_cast <std::size_t>(size.width); ++x) {
                    out.push_back(pixel_at(*rgb, x, y));
                }
            }
        }));
        run.frames(3);
        REQUIRE(out.size() == static_cast <std::size_t>(size.width * size.height));
        return out;
    }

    std::vector <neutrino::color> screen_shot(launcher_run& run, demoscene::screen& s, neutrino::dim size) {
        // the screen shown as an effect
        class shown final : public demoscene::effect_base {
        public:
            explicit shown(demoscene::screen& shown_screen) noexcept : m_screen(shown_screen) {}

            void update(neutrino::sim_duration, const neutrino::input_snapshot&) override {}
            void render(const neutrino::rect& viewport) override { m_screen.present(viewport); }

        private:
            demoscene::screen& m_screen;
        };
        shown effect(s);
        return drawn(run, effect, size);
    }

    void check_frames(launcher_run& run, demoscene::effect_base& effect, int rate, neutrino::dim size,
                      std::vector <frame_key> keys, std::vector <frame_hash> frames) {
        int frame = 0;
        for (const frame_hash& f : frames) {
            for (; frame <= f.frame; ++frame) {
                std::optional <neutrino::key> key;
                bool released = false;
                for (const frame_key& k : keys) {
                    if (k.frame == frame) {
                        key = k.key;
                        released = k.released;
                    }
                }
                step_frame(effect, rate, frame, key, released);
            }
            CAPTURE(f.frame);
            CHECK(fnv1a(drawn(run, effect, size)) == f.hash);
        }
    }

    std::vector <std::array <int, 3>> lit_pixels(std::span <const std::uint8_t> screen, int width) {
        std::vector <std::array <int, 3>> lit;
        for (std::size_t i = 0; i < screen.size(); ++i) {
            if (screen[i] != 0) {
                lit.push_back({static_cast <int>(i) % width, static_cast <int>(i) / width, screen[i]});
            }
        }
        return lit;
    }

    std::vector <int> columns_in(std::span <const std::uint8_t> screen, int width, int y, std::uint8_t c) {
        std::vector <int> xs;
        for (int x = 0; x < width; ++x) {
            if (screen[static_cast <std::size_t>(y * width + x)] == c) {
                xs.push_back(x);
            }
        }
        return xs;
    }

    int pascal_round(double v) {
        return static_cast <int>(v < 0 ? -std::floor(-v + 0.5) : std::floor(v + 0.5));
    }
}
