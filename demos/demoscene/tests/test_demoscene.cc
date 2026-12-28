//
// The demoscene gallery's launcher, run headless through its real SDL lifecycle: every effect
// opens, runs, and goes back to the cards on Escape; Tab and Backspace step between effects;
// every card's text has glyphs in the fonts that draw it. Also the emulated VGA text screen the
// text-mode scrollers draw on, the variants a card cycles, the scrollers' and the stretchers'
// keys.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <SDL3/SDL.h>
#include <effects.hh>
#include <effects/variants_effect.hh>
#include <effects/text_mode/retrace_scroller.hh>
#include <gallery_scene.hh>
#include <launcher.hh>
#include <text_mode_canvas.hh>
#include <neutrino/application.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/image/image.hh>
#include <neutrino/video/image/palette.hh>
#include <neutrino/video/texture/screenshot.hh>
#include <neutrino/video/text/font.hh>
#include <sdlpp/events/events.hh>

namespace {
    /// The launcher started as `neutrino_demo_demoscene <arguments>` on the dummy drivers.
    /// Frames run as SDL's main loop runs them: the queued events first (scene transitions are
    /// events), then an iteration.
    class launcher_run {
        public:
            explicit launcher_run(std::vector <std::string> arguments)
                : m_arguments(std::move(arguments)) {
                m_arguments.insert(m_arguments.begin(), "neutrino_demo_demoscene");
                std::vector <char*> argv;
                for (std::string& a : m_arguments) {
                    argv.push_back(a.data());
                }
                argv.push_back(nullptr);
                auto* base = neutrino::detail::application_access::base(m_app);
                base->init_sdl_();
                base->on_init(static_cast <int>(m_arguments.size()), argv.data());
            }

            ~launcher_run() {
                auto* base = neutrino::detail::application_access::base(m_app);
                base->on_quit();
                base->shutdown_sdl_();
            }

            launcher_run(const launcher_run&) = delete;
            launcher_run& operator =(const launcher_run&) = delete;

            /// @p n frames. sdlpp paces every iteration to the config's target_fps (60, the
            /// default), so each frame but the first after the start runs at least one fixed
            /// step: the scenes act on a key in the frame it is pressed in.
            void frames(int n) {
                for (int i = 0; i < n && running(); ++i) {
                    SDL_Event e;
                    while (SDL_PollEvent(&e)) {
                        feed(e);
                    }
                    neutrino::detail::application_access::base(m_app)->on_iterate();
                }
            }

            /// A key pressed in one frame and let go in the next.
            void press(SDL_Scancode scancode) {
                key(scancode, true);
                frames(1);
                key(scancode, false);
                frames(1);
            }

            /// A left click at @p x, @p y in render units (the window is twice as large): the
            /// mouse moves there, is pressed in one frame and let go in the next.
            void click(float x, float y) {
                SDL_Event e{};
                e.type = SDL_EVENT_MOUSE_MOTION;
                e.motion.x = 2 * x;
                e.motion.y = 2 * y;
                feed(e);
                frames(1);
                for (const bool down : {true, false}) {
                    e = SDL_Event{};
                    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
                    e.button.button = SDL_BUTTON_LEFT;
                    e.button.down = down;
                    e.button.clicks = 1;
                    e.button.x = 2 * x;
                    e.button.y = 2 * y;
                    feed(e);
                    frames(1);
                }
            }

            [[nodiscard]] bool running() const {
                return m_app.is_running();
            }

            /// The number of the effect on screen; none while the cards are.
            [[nodiscard]] std::optional <int> shown() const {
                return m_app.shown_effect();
            }

        private:
            void key(SDL_Scancode scancode, bool down) {
                SDL_Event e{};
                e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
                e.key.scancode = scancode;
                e.key.key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
                e.key.down = down;
                feed(e);
            }

            void feed(const SDL_Event& e) {
                neutrino::detail::application_access::base(m_app)->on_event(sdlpp::event(e));
            }

            std::vector <std::string> m_arguments;
            demoscene::launcher m_app;
    };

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

    /// Every character of @p text has a glyph of its own in @p font: none draws as '?'.
    void check_glyphs(neutrino::font_id font, std::string_view text) {
        for (const char32_t cp : code_points(text)) {
            CAPTURE(text);
            CAPTURE(static_cast <std::uint32_t>(cp));
            CHECK(neutrino::has_glyph(font, cp));
        }
    }
}

TEST_SUITE("demoscene::launcher") {
    TEST_CASE("every effect's card is registered, numbered 1 to 48 in order") {
        std::vector <int> numbers;
        for (const demoscene::effect_info* e : demoscene::all()) {
            numbers.push_back(e->number);
        }
        std::vector <int> expected;
        for (int n = 1; n <= 48; ++n) {
            expected.push_back(n);
        }
        CHECK(numbers == expected);
    }

    TEST_CASE("every card's text has glyphs: the cards' in the BIOS font, the HUD's in its font") {
        launcher_run run({});                   // fonts and effects need the application
        const neutrino::font cards = neutrino::font::create(neutrino::bios_font::cga_8x8);
        const neutrino::font hud = demoscene::make_hud_font();
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            // The card: its number and program, its name, its description
            check_glyphs(cards, "EFFECT 0123456789 \u00B7 ");
            for (const std::string_view text : {e->original_file, e->name, e->description}) {
                check_glyphs(cards, text);
            }
            for (const std::string_view text : {e->name, e->original_file, e->author, e->math_formula,
                                                e->description, e->controls_hint}) {
                check_glyphs(hud, text);
            }
        }
        // The attractors' own text, which changes with the attractor shown: Space shows the next
        std::set <std::string> formulas;
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->name == "3D Strange Attractors";
        });
        REQUIRE(card != effects.end());
        const std::unique_ptr <demoscene::effect_base> attractors = (*card)->make_effect();
        neutrino::input_snapshot space;
        space.set_key(neutrino::key::space, neutrino::button_state{.pressed = true, .released = false, .held = true});
        for (int i = 0; i < 4; ++i) {
            check_glyphs(hud, attractors->math_formula());
            check_glyphs(hud, attractors->description());
            formulas.emplace(attractors->math_formula());
            attractors->update(neutrino::sim_duration(1.0f / 60.0f), space);
        }
        CHECK(formulas.size() == 4);
    }

    TEST_CASE("each effect opens from the command line and runs; Escape goes back to the cards") {
        for (const demoscene::effect_info* e : demoscene::all()) {
            CAPTURE(e->number);
            launcher_run run({std::to_string(e->number)});
            run.frames(20);
            REQUIRE(run.running());
            CHECK(run.shown() == e->number);
            run.press(SDL_SCANCODE_ESCAPE);     // the gallery pops itself: the cards
            run.frames(3);
            REQUIRE(run.running());
            CHECK(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_ESCAPE);     // the cards pop themselves: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }

    TEST_CASE("in an effect, Tab and Page Down show the next, Backspace and Page Up the one before, around the ends") {
        launcher_run run({"1"});
        run.frames(5);
        REQUIRE(run.shown() == 1);
        run.press(SDL_SCANCODE_BACKSPACE);
        CHECK(run.shown() == 48);
        run.press(SDL_SCANCODE_TAB);
        CHECK(run.shown() == 1);
        run.press(SDL_SCANCODE_TAB);
        CHECK(run.shown() == 2);
        run.press(SDL_SCANCODE_PAGEDOWN);
        CHECK(run.shown() == 3);
        run.press(SDL_SCANCODE_PAGEUP);
        CHECK(run.shown() == 2);
        run.press(SDL_SCANCODE_F1);             // the HUD hides; the effect stays
        run.frames(5);
        CHECK(run.shown() == 2);
    }

    TEST_CASE("the cards: Enter opens the focused card, the arrows move the focus, three to a row") {
        launcher_run run({});
        run.frames(5);
        CHECK(run.shown() == std::nullopt);
        run.press(SDL_SCANCODE_RETURN);         // the first card has the focus
        CHECK(run.shown() == 1);
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(3);
        // Down: effect 4; Right: 5; Up: 2; Left: 1; Down twice: 4, 7; Right: 8.
        for (const SDL_Scancode arrow : {SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_LEFT,
                                         SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT}) {
            run.press(arrow);
        }
        run.press(SDL_SCANCODE_RETURN);
        CHECK(run.shown() == 8);
        run.press(SDL_SCANCODE_ESCAPE);
        run.frames(3);
        run.press(SDL_SCANCODE_ESCAPE);         // quits
        run.frames(2);
        CHECK_FALSE(run.running());
    }

    TEST_CASE("Escape from an effect focuses the card of the effect shown last") {
        SUBCASE("after Tab: Enter opens the effect Tab showed") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_RETURN);     // effect 1
            run.press(SDL_SCANCODE_TAB);
            run.press(SDL_SCANCODE_TAB);
            run.press(SDL_SCANCODE_TAB);        // effect 4
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            REQUIRE(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 4);
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.press(SDL_SCANCODE_RIGHT);      // from effect 4's card: effect 5
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 5);
        }
        SUBCASE("opened from the command line: its card has the focus on the way back") {
            launcher_run run({"30"});
            run.frames(5);
            run.press(SDL_SCANCODE_BACKSPACE);  // effect 29
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.press(SDL_SCANCODE_RETURN);
            CHECK(run.shown() == 29);
        }
    }

    // The cards' rows are 150 units high, 158 apart, from y 44; the group shows y 40 to 372.
    TEST_CASE("a click opens the card it hits; End scrolls to the last row") {
        SUBCASE("unscrolled: the first row's middle card, then the second row's first") {
            launcher_run run({});
            run.frames(5);
            run.click(320, 100);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 2);
            run.press(SDL_SCANCODE_ESCAPE);
            run.frames(3);
            run.click(100, 300);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 4);
        }
        SUBCASE("End: the same click hits the last row's first card") {
            launcher_run run({});
            run.frames(5);
            run.press(SDL_SCANCODE_END);
            run.frames(5);
            run.click(100, 300);
            run.frames(2);                  // the click lands on the release; the gallery opens next
            CHECK(run.shown() == 46);
        }
    }

    TEST_CASE("arguments that name no effect show the cards") {
        for (const std::vector <std::string>& arguments :
             {std::vector <std::string>{"99"}, std::vector <std::string>{"plasma"},
              std::vector <std::string>{"5", "6"}}) {
            CAPTURE(arguments.front());
            launcher_run run(arguments);
            run.frames(5);
            REQUIRE(run.running());
            CHECK(run.shown() == std::nullopt);
            run.press(SDL_SCANCODE_ESCAPE);     // the cards were on top: the stack is empty
            run.frames(2);
            CHECK_FALSE(run.running());
        }
    }
}

namespace {
    using demoscene::text_cell;
    using demoscene::text_mode;
    using demoscene::text_mode_canvas;

    /// The colour of DAC entry @p i as the BIOS loads it: one of the EGA's 64.
    [[nodiscard]] neutrino::color ega(int i) {
        const auto channel = [i](int high, int low) {
            return static_cast <std::uint8_t>(((i >> high) & 1) * 42 + ((i >> low) & 1) * 21);
        };
        return neutrino::from_vga6(channel(2, 5), channel(1, 4), channel(0, 3));
    }

    /// Whether @p a and @p b are the same colour.
    [[nodiscard]] bool same(const neutrino::color& a, const neutrino::color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }

    /// Whether the pixel at (@p x, @p y) of @p screen, as last scanned out, is @p c.
    [[nodiscard]] bool shows(const text_mode_canvas& screen, int x, int y, const neutrino::color& c) {
        return same(screen.get_pixel(x, y), c);
    }

    constexpr std::uint8_t full_block = 0xDB;
}

TEST_SUITE("demoscene::text_mode_canvas") {
    TEST_CASE("a cell shows its glyph from the ROM font, in its attribute's colours") {
        launcher_run run({});                   // the fonts need the application
        for (const text_mode mode : {text_mode::vga_80x25, text_mode::vga_80x50}) {
            CAPTURE(static_cast <int>(mode));
            text_mode_canvas screen = text_mode_canvas::create(mode);
            const int height = screen.glyph_height();
            CHECK(screen.rows() * height == text_mode_canvas::scanlines);
            const std::vector <std::uint8_t> rom = demoscene::rom_font(mode);
            REQUIRE(rom.size() == static_cast <std::size_t>(256 * height));
            const std::span <const std::uint8_t> a = screen.glyph('A');
            CHECK(std::equal(a.begin(), a.end(), rom.begin() + 'A' * height));
            CHECK(std::any_of(a.begin(), a.end(), [](std::uint8_t row) { return row != 0; }));
            // Yellow on blue: attribute colours 14 and 1, DAC entries 62 and 1.
            screen.write(2, 1, "A", 0x1E);
            screen.scan_out();
            int lit = 0;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < 8; ++x) {
                    const bool on = (a[static_cast <std::size_t>(y)] << x) & 0x80;
                    CHECK(shows(screen, 16 + x, height + y, on ? ega(62) : ega(1)));
                    lit += on ? 1 : 0;
                }
            }
            CHECK(lit > 0);
            CHECK(shows(screen, 0, 0, ega(0)));    // a grey space: black
        }
    }

    TEST_CASE("the ROM fonts are the IBM BIOS's, the leftmost pixel in bit 7, a glyph for every byte") {
        launcher_run run({});
        const std::vector <std::uint8_t> cga = demoscene::rom_font(text_mode::vga_80x50);
        const std::vector <std::uint8_t> vga = demoscene::rom_font(text_mode::vga_80x25);
        const auto glyph_of = [](const std::vector <std::uint8_t>& font, int height, int c) {
            const auto first = font.begin() + c * height;
            return std::vector <std::uint8_t>(first, first + height);
        };
        using bytes = std::vector <std::uint8_t>;
        CHECK(glyph_of(cga, 8, 'A') == bytes{0x30, 0x78, 0xCC, 0xCC, 0xFC, 0xCC, 0xCC, 0x00});
        CHECK(glyph_of(cga, 8, 0x01) == bytes{0x7E, 0x81, 0xA5, 0x81, 0xBD, 0x99, 0x81, 0x7E});
        CHECK(glyph_of(cga, 8, 0x80) == bytes{0x78, 0xCC, 0xC0, 0xCC, 0x78, 0x18, 0x0C, 0x78});
        CHECK(glyph_of(cga, 8, 0xB0) == bytes{0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44});
        CHECK(glyph_of(vga, 16, 'A') == bytes{0x00, 0x00, 0x10, 0x38, 0x6C, 0xC6, 0xC6, 0xFE,
                                              0xC6, 0xC6, 0xC6, 0xC6, 0x00, 0x00, 0x00, 0x00});
        CHECK(glyph_of(vga, 16, 0x80) == bytes{0x00, 0x00, 0x3C, 0x66, 0xC2, 0xC0, 0xC0, 0xC0,
                                               0xC0, 0xC2, 0x66, 0x3C, 0x18, 0x0C, 0x38, 0x00});
        // Every byte but the blank ones (NUL, space, non-breaking space) draws something.
        for (int c = 1; c < 255; ++c) {
            if (c == ' ') {
                continue;
            }
            CAPTURE(c);
            for (const auto& [font, height] : {std::pair{&cga, 8}, std::pair{&vga, 16}}) {
                const bytes g = glyph_of(*font, height, c);
                CHECK(std::any_of(g.begin(), g.end(), [](std::uint8_t row) { return row != 0; }));
            }
        }
    }

    TEST_CASE("UTF-8 becomes CP437, '?' for what it lacks and for each broken sequence") {
        CHECK(demoscene::to_cp437("A \u2588\u2580\u2584\u00e9\u263a") == std::string("A \xDB\xDF\xDC\x82\x01"));
        CHECK(demoscene::to_cp437("\u20ac") == "?");
        CHECK(demoscene::to_cp437("\x80" "A") == "?A");             // a stray continuation byte
        CHECK(demoscene::to_cp437("\x80\x80") == "??");
        CHECK(demoscene::to_cp437("\xC1\xBF") == "??");             // never a lead: an overlong 0x7F
        CHECK(demoscene::to_cp437("\xC3" "A") == "?A");             // a sequence cut short
        CHECK(demoscene::to_cp437("\xE2\x96" "A\xE2\x96") == "?A?");
        CHECK(demoscene::to_cp437("\xC0\xFF" "A") == "??A");        // bytes no sequence starts with
    }

    TEST_CASE("the start address picks the memory row the screen starts at") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(0, 3) = text_cell{full_block, 0x0F};
        screen.set_start_address(3 * text_mode_canvas::columns);
        screen.scan_out();
        CHECK(shows(screen, 0, 0, ega(63)));
        CHECK(shows(screen, 0, 3 * 16, ega(0)));
    }

    TEST_CASE("the start address is taken once a frame: set during the scan-out, it shows from the next") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(0, 3) = text_cell{full_block, 0x0F};
        screen.cell(0, 9) = text_cell{full_block, 0x0F};
        screen.on_horizontal_retrace([](text_mode_canvas& s, int scanline) {
            if (scanline == 100) {
                s.set_start_address(3 * text_mode_canvas::columns);
            }
        });
        screen.scan_out();
        CHECK(shows(screen, 0, 3 * 16, ega(63)));      // rows 3 and 9 where they are: address 0 all frame
        CHECK(shows(screen, 0, 0, ega(0)));
        CHECK(shows(screen, 0, 9 * 16, ega(63)));      // below scanline 100 too
        screen.scan_out();
        CHECK(shows(screen, 0, 0, ega(63)));           // the new start address
        CHECK(shows(screen, 0, 6 * 16, ega(63)));
    }

    TEST_CASE("a hook that removes itself runs to its end; none runs after it") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0B});
        std::vector <int> called;
        // What the hook keeps lives on the heap with it: read after it removed itself.
        const std::vector <std::uint8_t> red = {255, 0, 0};
        screen.on_horizontal_retrace([&called, red](text_mode_canvas& s, int scanline) {
            if (scanline == 100) {
                s.on_horizontal_retrace({});
            }
            s.set_dac_color(59, neutrino::color(red[0], red[1], red[2]));
            called.push_back(scanline);
        });
        screen.scan_out();
        REQUIRE(called.size() == 101);
        CHECK(called.back() == 100);
        CHECK(shows(screen, 0, 399, neutrino::color(255, 0, 0)));
        called.clear();
        screen.scan_out();
        CHECK(called.empty());
    }

    TEST_CASE("pel panning moves the screen left, the pixels coming in from the next cell of memory") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(1, 0) = text_cell{full_block, 0x0F};
        screen.cell(0, 1) = text_cell{full_block, 0x0F};    // the cell after row 0's last
        screen.set_pel_panning(3);
        screen.scan_out();
        CHECK(shows(screen, 4, 0, ega(0)));
        CHECK(shows(screen, 5, 0, ega(63)));
        CHECK(shows(screen, 12, 0, ega(63)));
        CHECK(shows(screen, 13, 0, ega(0)));
        CHECK(shows(screen, 636, 0, ega(0)));
        CHECK(shows(screen, 637, 0, ega(63)));
        CHECK(shows(screen, 639, 0, ega(63)));
    }

    TEST_CASE("after the line compare scanline the screen starts over from address 0, to the frame's end") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        // A diagonal: glyph row r lights pixel r mod 8, so a scanline tells which row it shows.
        std::array <std::uint8_t, 16> diagonal{};
        for (std::size_t r = 0; r < diagonal.size(); ++r) {
            diagonal[r] = static_cast <std::uint8_t>(0x80u >> (r % 8));
        }
        screen.set_glyph(1, diagonal);
        screen.cell(0, 0) = text_cell{1, 0x0F};              // shown below the split
        screen.cell(0, 4) = text_cell{full_block, 0x0F};     // the split's fifth row
        screen.cell(1, 5) = text_cell{full_block, 0x0E};     // the top's first row
        screen.cell(0, 17) = text_cell{full_block, 0x0E};    // the top's row 12, cut by the split
        screen.set_start_address(5 * text_mode_canvas::columns);
        screen.set_line_compare(195);                         // the split from 196: row 12, glyph row 4
        screen.set_pel_panning(2);
        screen.set_pixel_panning_mode(demoscene::pixel_panning_mode::above_split);
        screen.set_cursor_visible(false);                     // it would light address 0's rows 13-14
        // Raising the line compare once the split has begun does not end it.
        screen.on_horizontal_retrace([](text_mode_canvas& s, int scanline) {
            if (scanline == 250) {
                s.set_line_compare(1023);
            }
        });
        screen.scan_out();
        CHECK(shows(screen, 6, 0, ega(62)));      // panned by 2
        CHECK(shows(screen, 5, 0, ega(0)));
        CHECK(shows(screen, 13, 0, ega(62)));
        CHECK(shows(screen, 14, 0, ega(0)));
        CHECK(shows(screen, 0, 195, ega(62)));    // the line compare scanline is still the top's
        for (int r = 0; r < 16; ++r) {            // address 0 from its glyph's first row, not panned
            for (int x = 0; x < 16; ++x) {
                CAPTURE(r);
                CAPTURE(x);
                CHECK(shows(screen, x, 196 + r, x == r % 8 ? ega(63) : ega(0)));
            }
        }
        CHECK(shows(screen, 0, 196 + 4 * 16, ega(63)));   // past scanline 250, still the split
        CHECK(shows(screen, 7, 196 + 5 * 16 - 1, ega(63)));
        CHECK(shows(screen, 0, 196 + 5 * 16, ega(0)));
    }

    TEST_CASE("the split screen pans with the rest unless the pixel panning mode keeps it still") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(1, 0) = text_cell{full_block, 0x0F};
        screen.set_line_compare(199);
        screen.set_pel_panning(3);
        screen.scan_out();                        // as the BIOS leaves it: the whole screen pans
        CHECK(shows(screen, 4, 200, ega(0)));
        CHECK(shows(screen, 5, 200, ega(63)));
        CHECK(shows(screen, 12, 200, ega(63)));
        CHECK(shows(screen, 13, 200, ega(0)));
        screen.set_pixel_panning_mode(demoscene::pixel_panning_mode::above_split);
        screen.scan_out();
        CHECK(shows(screen, 7, 200, ega(0)));
        CHECK(shows(screen, 8, 200, ega(63)));
        CHECK(shows(screen, 15, 200, ega(63)));
        CHECK(shows(screen, 16, 200, ega(0)));
        CHECK(shows(screen, 5, 0, ega(63)));      // the top still pans
    }

    TEST_CASE("horizontal blanking run past the line's end blanks the next line's first columns, black") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0F});
        screen.set_dac_color(0, neutrino::color(200, 0, 0));    // the border: not what blanking shows
        screen.set_columns_shown(79);
        screen.scan_out();                        // the BIOS's 34 ends it in the same line
        CHECK(shows(screen, 0, 0, ega(63)));
        const auto blanked = [&screen](int value) {
            screen.set_end_horizontal_blanking(value);
            screen.scan_out();
            int columns = 0;
            while (columns < 80 && shows(screen, columns * 8, 399, neutrino::color(0, 0, 0))) {
                ++columns;
            }
            return columns;
        };
        CHECK(blanked(2) == 2);
        CHECK(shows(screen, 15, 0, neutrino::color(0, 0, 0)));
        CHECK(shows(screen, 16, 0, ega(63)));
        CHECK(shows(screen, 632, 0, neutrino::color(200, 0, 0)));
        CHECK(blanked(0) == 0);
        CHECK(blanked(16) == 16);
        CHECK(blanked(17) == 0);
        CHECK(blanked(35) == 0);
        CHECK(blanked(36) == 36);
        CHECK(blanked(63) == 63);
        screen.set_pel_panning(5);                // blanking is timing, not memory: panning keeps it
        CHECK(blanked(2) == 2);
    }

    TEST_CASE("the cursor lights its rows of the cell at its location in the foreground, blinking") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        screen.cell(10, 2) = text_cell{' ', 0x1E};           // yellow on blue
        screen.set_cursor_location(2 * text_mode_canvas::columns + 10);
        const int x = 10 * 8;
        const int y = 2 * 16;
        const auto lit_rows = [&] {
            screen.scan_out();
            std::vector <int> rows;
            for (int r = 0; r < 16; ++r) {
                if (shows(screen, x, y + r, ega(62))) {
                    CHECK(shows(screen, x + 7, y + r, ega(62)));
                    rows.push_back(r);
                } else {
                    CHECK(shows(screen, x, y + r, ega(1)));
                }
            }
            return rows;
        };
        CHECK(lit_rows() == std::vector <int>{13, 14});       // the mode's underline
        CHECK(shows(screen, x - 1, y + 13, ega(0)));
        CHECK(shows(screen, x + 8, y + 13, ega(0)));
        for (int i = 0; i < 8; ++i) {
            screen.vertical_retrace();
        }
        CHECK(lit_rows().empty());                            // hidden for 8 retraces
        for (int i = 0; i < 7; ++i) {
            screen.vertical_retrace();
        }
        CHECK(lit_rows().empty());
        screen.vertical_retrace();
        CHECK(lit_rows() == std::vector <int>{13, 14});       // shown for the next 8
        screen.set_cursor_start(0);
        screen.set_cursor_end(15);
        CHECK(lit_rows().size() == 16);
        screen.set_cursor_start(9);
        screen.set_cursor_end(8);
        CHECK(lit_rows().empty());                            // start past end: none
        screen.set_cursor_start(4);
        screen.set_cursor_visible(false);
        CHECK(lit_rows().empty());
        screen.set_cursor_visible(true);
        CHECK(lit_rows() == std::vector <int>{4, 5, 6, 7, 8});
        // It moves with its cell's pixels.
        screen.set_pel_panning(3);
        screen.scan_out();
        CHECK(shows(screen, x - 4, y + 4, ega(0)));          // the cells beside it: grey on black
        CHECK(shows(screen, x - 3, y + 4, ega(62)));
        CHECK(shows(screen, x + 4, y + 4, ega(62)));
        CHECK(shows(screen, x + 5, y + 4, ega(0)));
        text_mode_canvas fifty = text_mode_canvas::create(text_mode::vga_80x50);
        fifty.scan_out();
        CHECK(shows(fifty, 0, 5, ega(0)));
        CHECK(shows(fifty, 0, 6, ega(7)));                    // grey: a fresh cell's foreground
        CHECK(shows(fifty, 7, 7, ega(7)));
        CHECK(shows(fifty, 8, 6, ega(0)));
    }

    TEST_CASE("past the columns shown is border, the colour of DAC entry 0") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0F});
        screen.set_columns_shown(79);
        screen.set_dac_color(0, neutrino::color(200, 0, 0));
        screen.scan_out();
        CHECK(shows(screen, 631, 0, ega(63)));
        CHECK(shows(screen, 632, 0, neutrino::color(200, 0, 0)));
        CHECK(shows(screen, 639, 399, neutrino::color(200, 0, 0)));
    }

    TEST_CASE("what the horizontal retrace hook sets shows from its scanline on") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        screen.clear(text_cell{full_block, 0x0B});          // light cyan: DAC entry 59
        const neutrino::color red(255, 0, 0);
        std::vector <int> called;
        screen.on_horizontal_retrace([&](text_mode_canvas& s, int scanline) {
            called.push_back(scanline);
            s.set_dac_color(59, scanline < 100 ? ega(59) : red);
        });
        screen.scan_out();
        CHECK(called.size() == 400);
        CHECK(called.front() == 0);
        CHECK(called.back() == 399);
        CHECK(shows(screen, 0, 99, ega(59)));
        CHECK(shows(screen, 0, 100, red));
        screen.on_horizontal_retrace({});
        screen.set_dac_color(59, ega(59));
        screen.scan_out();
        CHECK(shows(screen, 0, 100, ega(59)));
    }

    TEST_CASE("a redefined character shows its new rows; the rest of its glyph is blank") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x50);
        const std::array <std::uint8_t, 2> rows = {0x00, 0x07};
        screen.set_glyph(128, rows);
        screen.cell(0, 0) = text_cell{128, 0x0F};
        screen.scan_out();
        CHECK(shows(screen, 4, 1, ega(0)));
        CHECK(shows(screen, 5, 1, ega(63)));
        CHECK(shows(screen, 7, 1, ega(63)));
        CHECK(shows(screen, 7, 0, ega(0)));
        CHECK(shows(screen, 0, 2, ega(0)));       // the ROM's Ç lights these
        CHECK(shows(screen, 1, 2, ega(0)));
        CHECK(shows(screen, 1, 0, ega(0)));
        const std::array <std::uint8_t, 9> too_many{};
        CHECK_THROWS_AS(screen.set_glyph(129, too_many), std::out_of_range);
    }

    TEST_CASE("a register, cell or pixel out of range throws") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        CHECK_THROWS_AS(screen.set_pel_panning(8), std::out_of_range);
        CHECK_THROWS_AS(screen.set_pel_panning(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_columns_shown(81), std::out_of_range);
        CHECK_THROWS_AS(screen.set_start_address(text_mode_canvas::memory_size), std::out_of_range);
        CHECK_THROWS_AS(screen.set_line_compare(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_line_compare(1024), std::out_of_range);
        CHECK_THROWS_AS(screen.set_end_horizontal_blanking(64), std::out_of_range);
        CHECK_THROWS_AS(screen.set_end_horizontal_blanking(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_location(text_mode_canvas::memory_size), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_start(32), std::out_of_range);
        CHECK_THROWS_AS(screen.set_cursor_end(-1), std::out_of_range);
        CHECK_THROWS_AS(screen.set_attribute_palette(16, 0), std::out_of_range);
        CHECK_THROWS_AS(screen.set_dac_color(256, neutrino::color(0, 0, 0)), std::out_of_range);
        CHECK_THROWS_AS((void) screen.cell(80, 0), std::out_of_range);
        // 16384 cells: row 204 ends at column 63.
        CHECK_NOTHROW((void) screen.cell(63, 204));
        CHECK_THROWS_AS((void) screen.cell(64, 204), std::out_of_range);
        CHECK_THROWS_AS((void) screen.cell(0, 205), std::out_of_range);
        CHECK_THROWS_AS((void) screen.get_dac_color(256), std::out_of_range);
        CHECK_THROWS_AS((void) screen.get_dac_color(-1), std::out_of_range);
        CHECK_NOTHROW(screen.set_line_compare(1023));
        // Off the screen is transparent black, as on a canvas.
        screen.scan_out();
        CHECK(same(screen.get_pixel(640, 0), neutrino::color(0, 0, 0, 0)));
        CHECK(same(screen.get_pixel(0, -1), neutrino::color(0, 0, 0, 0)));
        // Text written on the last row stops where memory does.
        screen.write(0, 204, std::string(80, 'x'), 0x07);
        CHECK(screen.cell(63, 204).character == 'x');
        CHECK(screen.cell(0, 0).character == ' ');
    }

    TEST_CASE("the DAC and attribute palette start as the BIOS loads them") {
        launcher_run run({});
        text_mode_canvas screen = text_mode_canvas::create(text_mode::vga_80x25);
        for (int i = 0; i < 64; ++i) {
            CAPTURE(i);
            CHECK(same(screen.get_dac_color(i), ega(i)));
        }
        CHECK(same(screen.get_dac_color(64), neutrino::color(0, 0, 0)));
        screen.set_dac_color(200, neutrino::color(1, 2, 3));
        CHECK(same(screen.get_dac_color(200), neutrino::color(1, 2, 3)));
        // Attribute colour 6 is brown: DAC entry 20; 8 to 15 are entries 56 to 63.
        screen.clear(text_cell{full_block, 0x06});
        screen.cell(0, 0) = text_cell{full_block, 0x08};
        screen.scan_out();
        CHECK(shows(screen, 8, 0, ega(20)));
        CHECK(shows(screen, 0, 0, ega(56)));
        screen.set_attribute_palette(6, 200);
        screen.scan_out();
        CHECK(shows(screen, 8, 0, neutrino::color(1, 2, 3)));
    }
}

namespace {

// A variant that tells what is done to it, for variants_effect.
struct probe_log {
    int alive = 0;
    int most_alive = 0;
    std::vector <std::string> calls;
};
probe_log g_probes;

constexpr std::array <std::string_view, 3> probe_formulas = {"f0", "f1", "f2"};
constexpr std::array <std::string_view, 3> probe_descriptions = {"d0", "d1", "d2"};

class probe_effect final : public demoscene::effect_base {
public:
    explicit probe_effect(int id) : m_id(id) {
        ++g_probes.alive;
        g_probes.most_alive = std::max(g_probes.most_alive, g_probes.alive);
        g_probes.calls.push_back("make " + std::to_string(m_id));
    }
    ~probe_effect() override {
        --g_probes.alive;
        g_probes.calls.push_back("destroy " + std::to_string(m_id));
    }
    probe_effect(const probe_effect&) = delete;
    probe_effect& operator=(const probe_effect&) = delete;

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override {
        g_probes.calls.push_back("update " + std::to_string(m_id) + " " + std::to_string(dt.count()) +
                                 (in.pressed(neutrino::key::space) || in.held(neutrino::key::space) ||
                                          in.released(neutrino::key::space) ? " space" : "") +
                                 (in.pressed(neutrino::key::c) ? " c" : ""));
    }
    void render(const neutrino::rect& viewport) override {
        g_probes.calls.push_back("render " + std::to_string(m_id) + " " + std::to_string(viewport.w));
    }
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return probe_formulas[static_cast <std::size_t>(m_id)];
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return probe_descriptions[static_cast <std::size_t>(m_id)];
    }

private:
    int m_id;
};

template <int Id>
std::unique_ptr <demoscene::effect_base> make_probe() {
    return std::make_unique <probe_effect>(Id);
}

std::unique_ptr <demoscene::effect_base> make_failing() {
    throw std::runtime_error("no such variant");
}

std::unique_ptr <demoscene::effect_base> make_nothing() {
    return nullptr;
}

void press_on(demoscene::effect_base& effect, neutrino::key k) {
    neutrino::input_snapshot in;
    in.set_key(k, neutrino::button_state{.pressed = true, .released = false, .held = true});
    effect.update(neutrino::sim_duration(0.5f), in);
}

} // namespace

TEST_SUITE("demoscene::variants_effect") {
    TEST_CASE("it shows the first variant and passes update, render, formula and description to it") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <0>, make_probe <1>, make_probe <2>});
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls == std::vector <std::string>{"make 0"});
        variants.update(neutrino::sim_duration(0.25f), neutrino::input_snapshot{});
        variants.render(neutrino::rect{0, 0, 640, 400});
        CHECK(g_probes.calls == std::vector <std::string>{"make 0", "update 0 0.250000", "render 0 640"});
        CHECK(variants.math_formula() == "f0");
        CHECK(variants.description() == "d0");
        press_on(variants, neutrino::key::c);   // another key is the variant's
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls.back() == "update 0 0.500000 c");
    }

    TEST_CASE("Space shows the next variant, around the end; the one left goes before the next is made") {
        g_probes = {};
        {
            demoscene::variants_effect variants({make_probe <0>, make_probe <1>, make_probe <2>});
            press_on(variants, neutrino::key::space);
            CHECK(variants.shown() == 1);
            CHECK(g_probes.calls == std::vector <std::string>{"make 0", "destroy 0", "make 1", "update 1 0.500000"});
            variants.render(neutrino::rect{0, 0, 320, 200});
            CHECK(g_probes.calls.back() == "render 1 320");
            CHECK(variants.math_formula() == "f1");
            CHECK(variants.description() == "d1");
            press_on(variants, neutrino::key::space);
            CHECK(variants.shown() == 2);
            CHECK(variants.math_formula() == "f2");
            press_on(variants, neutrino::key::space);
            CHECK(variants.shown() == 0);
            CHECK(variants.description() == "d0");
            CHECK(g_probes.alive == 1);
        }
        CHECK(g_probes.alive == 0);
        CHECK(g_probes.most_alive == 1);
    }

    TEST_CASE("one variant: Space makes it again") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <1>});
        press_on(variants, neutrino::key::space);
        CHECK(variants.shown() == 0);
        CHECK(g_probes.calls == std::vector <std::string>{"make 1", "destroy 1", "make 1", "update 1 0.500000"});
    }

    TEST_CASE("a variant never sees Space, held, pressed or let go: it is the card's") {
        g_probes = {};
        demoscene::variants_effect variants({make_probe <0>, make_probe <1>});
        for (const neutrino::button_state space : {neutrino::button_state{.held = true},
                                                   neutrino::button_state{.released = true}}) {
            neutrino::input_snapshot in;
            in.set_key(neutrino::key::space, space);
            variants.update(neutrino::sim_duration(0.5f), in);
            CHECK(variants.shown() == 0);
            CHECK(g_probes.calls.back() == "update 0 0.500000");
        }
    }

    TEST_CASE("what a maker throws passes through") {
        demoscene::variants_effect variants({make_probe <0>, make_failing});
        CHECK_THROWS_AS(press_on(variants, neutrino::key::space), std::runtime_error);
    }

    TEST_CASE("no variants, an empty maker, or a maker that makes no effect is an error") {
        CHECK_THROWS_AS(demoscene::variants_effect({}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::variants_effect({make_probe <0>, nullptr}), std::invalid_argument);
        CHECK_THROWS_AS(demoscene::variants_effect({make_nothing}), std::logic_error);
        demoscene::variants_effect variants({make_probe <0>, make_nothing});
        CHECK_THROWS_AS(press_on(variants, neutrino::key::space), std::logic_error);
    }
}

namespace {

// A scroller that tells what its base does with it.
class probe_scroller final : public demoscene::retrace_scroller {
public:
    probe_scroller() { start(); }

    using retrace_scroller::new_screen;
    using retrace_scroller::next_char;
    using retrace_scroller::screen;
    using retrace_scroller::shift_left;

    std::vector <std::string> log;

    [[nodiscard]] std::ptrdiff_t retraces() const { return std::count(log.begin(), log.end(), "retrace"); }

private:
    void start() override {
        new_screen(text_mode::vga_80x25);
        log.emplace_back("start");
    }
    void retrace() override { log.emplace_back("retrace"); }
    void keys(const neutrino::input_snapshot& in) override {
        log.emplace_back(in.pressed(neutrino::key::c) ? "keys c" : "keys");
    }
};

void step(demoscene::effect_base& effect, float seconds, std::optional <neutrino::key> k = {}) {
    neutrino::input_snapshot in;
    if (k) {
        in.set_key(*k, neutrino::button_state{.pressed = true, .released = false, .held = true});
    }
    effect.update(neutrino::sim_duration(seconds), in);
}

} // namespace

TEST_SUITE("demoscene::retrace_scroller") {
    TEST_CASE("70 retraces a second, the fraction kept for the next frame; a long frame catches up 8 at most") {
        launcher_run run({});                   // the screen needs the fonts
        probe_scroller scroller;
        step(scroller, 0.1f);                   // 0.1 s: 7 retraces exactly
        CHECK(scroller.retraces() == 7);
        step(scroller, 0.05f);                  // 3.5: 3, and half a retrace owed
        CHECK(scroller.retraces() == 10);
        step(scroller, 0.05f);                  // 4
        CHECK(scroller.retraces() == 14);
        step(scroller, 1.0f);                   // 70 owed: 8
        CHECK(scroller.retraces() == 22);
        step(scroller, 0.0f);                   // the rest is not owed later
        CHECK(scroller.retraces() == 22);
    }

    TEST_CASE("R starts the scroller again; then its keys; then the frame's retraces") {
        launcher_run run({});
        probe_scroller scroller;
        scroller.log.clear();
        step(scroller, 0.1f, neutrino::key::r);
        const std::vector <std::string> retraces(7, "retrace");
        std::vector <std::string> expected{"start", "keys"};
        expected.insert(expected.end(), retraces.begin(), retraces.end());
        CHECK(scroller.log == expected);
        scroller.log.clear();
        step(scroller, 0.1f, neutrino::key::c);
        expected = {"keys c"};
        expected.insert(expected.end(), retraces.begin(), retraces.end());
        CHECK(scroller.log == expected);
    }

    TEST_CASE("each retrace is a vertical retrace of the screen: the cursor blinks 8 on, 8 off") {
        launcher_run run({});
        probe_scroller scroller;                // 80x25: the cursor on rows 13-14 of cell 0, light grey
        const auto cursor_lit = [&scroller] {
            scroller.screen().scan_out();
            return shows(scroller.screen(), 0, 13, ega(7));
        };
        CHECK(cursor_lit());
        step(scroller, 0.1f);                   // 7 retraces: on
        CHECK(cursor_lit());
        step(scroller, 0.05f);                  // 10: off
        CHECK_FALSE(cursor_lit());
        step(scroller, 0.05f);                  // 14: off
        CHECK_FALSE(cursor_lit());
        step(scroller, 0.05f);                  // 17: on
        CHECK(cursor_lit());
    }

    TEST_CASE("next_char goes around the text; a new screen reads it from its start") {
        launcher_run run({});
        probe_scroller scroller;
        std::string read;
        for (int i = 0; i < 5; ++i) {
            read += static_cast <char>(scroller.next_char("abc"));
        }
        CHECK(read == "abcab");
        scroller.new_screen(text_mode::vga_80x50);
        CHECK(scroller.next_char("abc") == 'a');
    }

    TEST_CASE("shift_left moves one row's cells left; its last cells keep theirs") {
        launcher_run run({});
        probe_scroller scroller;
        text_mode_canvas& screen = scroller.screen();
        for (int row = 2; row <= 4; ++row) {
            for (int column = 0; column < text_mode_canvas::columns; ++column) {
                screen.cell(column, row).character = static_cast <std::uint8_t>(column);
            }
        }
        scroller.shift_left(3, 2);
        for (int column = 0; column < text_mode_canvas::columns; ++column) {
            CAPTURE(column);
            CHECK(screen.cell(column, 3).character == (column < 78 ? column + 2 : column));
            CHECK(screen.cell(column, 2).character == column);
            CHECK(screen.cell(column, 4).character == column);
        }
    }
}

TEST_SUITE("demoscene::text-mode scrollers") {
    TEST_CASE("Space cycles five scrollers in their programs' order; C switches TheDraw's raster bars") {
        launcher_run run({});                   // the screen needs the fonts
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->number == 48;
        });
        REQUIRE(card != effects.end());
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> scrollers = (*card)->make_effect();
        const auto press = [&scrollers](neutrino::key k) {
            step(*scrollers, 1.0f / 60.0f, k);
        };
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        const auto note = [&](std::string_view program) {
            CHECK(scrollers->description().starts_with(program));
            check_glyphs(hud, scrollers->math_formula());
            check_glyphs(hud, scrollers->description());
            formulas.emplace(scrollers->math_formula());
            descriptions.emplace(scrollers->description());
        };
        const std::string thedraw(scrollers->math_formula());
        note("SCR_TXT2:");
        press(neutrino::key::c);                // raster bars
        note("TXTSCR2:");
        const std::string raster(scrollers->math_formula());
        press(neutrino::key::r);                // a restart keeps them
        CHECK(scrollers->math_formula() == raster);
        press(neutrino::key::space);
        note("SCR_HUGE:");
        press(neutrino::key::space);
        note("SCR_SMTH:");
        press(neutrino::key::space);
        note("SCR_TXT1:");
        press(neutrino::key::space);
        note("SCROLL:");
        CHECK(formulas.size() == 6);
        CHECK(descriptions.size() == 6);
        press(neutrino::key::space);            // TheDraw made again: no raster bars
        CHECK(scrollers->math_formula() == thedraw);
    }

    TEST_CASE("TheDraw's raster bars replace its light cyan, and stay on through R") {
        launcher_run run({"48"});
        REQUIRE(run.shown() == 48);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        const neutrino::color light_cyan = neutrino::from_vga6(21, 63, 63);
        struct band {
            int light_cyan = 0;                 // pixels of DAC entry 59 as the BIOS sets it
            int raster = 0;                     // pixels of a raster colour: red and blue only
        };
        // The letters' rows 1-5 of 80x50, scanlines 8 to 47, as the window shows them.
        const auto look = [&light_cyan] {
            band b;
            const neutrino::image shot = neutrino::screenshot();
            const auto rgb = shot.convert(neutrino::pixel_format::RGB24);
            REQUIRE(rgb);
            const auto px = rgb->pixels();
            for (std::size_t y = rgb->height() * 8 / 400; y < rgb->height() * 48 / 400; ++y) {
                for (std::size_t x = 0; x < rgb->width(); ++x) {
                    const std::uint8_t* p = &px[y * rgb->pitch() + 3u * x];
                    if (p[0] == light_cyan.r && p[1] == light_cyan.g && p[2] == light_cyan.b) {
                        ++b.light_cyan;
                    } else if (p[1] == 0 && (p[0] != 0 || p[2] != 0)) {
                        ++b.raster;
                    }
                }
            }
            return b;
        };
        // Frames until the letters come in.
        const auto letters = [&] {
            for (int i = 0; i < 600; ++i) {
                run.frames(1);
                const band b = look();
                if (b.light_cyan > 0 || b.raster > 0) {
                    return b;
                }
            }
            FAIL("no letters");
            return band{};
        };
        band b = letters();
        CHECK(b.light_cyan > 0);
        CHECK(b.raster == 0);
        run.press(SDL_SCANCODE_C);
        b = look();
        CHECK(b.light_cyan == 0);
        CHECK(b.raster > 0);
        run.press(SDL_SCANCODE_R);              // a blank band, the letters coming in again
        b = letters();
        CHECK(b.light_cyan == 0);
        CHECK(b.raster > 0);
        run.press(SDL_SCANCODE_C);
        b = look();
        CHECK(b.light_cyan > 0);
        CHECK(b.raster == 0);
    }

    TEST_CASE("Space shows each scroller in turn; C and R work in theirs") {
        launcher_run run({"48"});
        run.frames(10);
        REQUIRE(run.shown() == 48);
        run.press(SDL_SCANCODE_C);              // TheDraw: raster bars on, then off
        run.frames(5);
        run.press(SDL_SCANCODE_C);
        for (int i = 0; i < 5; ++i) {
            run.press(SDL_SCANCODE_SPACE);
            run.frames(i == 0 ? 40 : 10);       // SCR_HUGE: a whole character in
            run.press(SDL_SCANCODE_R);
            run.frames(5);
            CHECK(run.running());
            CHECK(run.shown() == 48);
        }
    }
}

TEST_SUITE("demoscene::stretchers") {
    TEST_CASE("Space cycles STRSCR, EFFECT4 and the harmonic STRSCR; B switches the copper backdrop") {
        launcher_run run({"40"});
        run.frames(5);
        REQUIRE(run.shown() == 40);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        const auto pixels = [] {
            const neutrino::image shot = neutrino::screenshot();
            auto rgb = shot.convert(neutrino::pixel_format::RGB24);
            REQUIRE(rgb);
            return std::move(*rgb);
        };
        // EFFECT4's logo border is palette entry 255, which only it and the status line use.
        const auto logo_shown = [&pixels] {
            const auto rgb = pixels();
            const auto px = rgb.pixels();
            for (std::size_t y = 0; y < rgb.height() * 188 / 200; ++y) {
                for (std::size_t x = 0; x < rgb.width(); ++x) {
                    const std::uint8_t* p = &px[y * rgb.pitch() + 3u * x];
                    if (p[0] == 255 && p[1] == 240 && p[2] == 160) {
                        return true;
                    }
                }
            }
            return false;
        };
        // The status line's text pixels, palette entry 255 too: which stretcher it names.
        const auto status_line = [&pixels] {
            const auto rgb = pixels();
            const auto px = rgb.pixels();
            std::vector <bool> text;
            for (std::size_t y = rgb.height() * 188 / 200; y < rgb.height(); ++y) {
                for (std::size_t x = 0; x < rgb.width(); ++x) {
                    const std::uint8_t* p = &px[y * rgb.pitch() + 3u * x];
                    text.push_back(p[0] == 255 && p[1] == 240 && p[2] == 160);
                }
            }
            return text;
        };
        // The top left pixel: a copper bar, or black without the backdrop.
        const auto backdrop_shown = [&pixels] {
            const auto rgb = pixels();
            const auto px = rgb.pixels();
            return px[0] != 0 || px[1] != 0 || px[2] != 0;
        };
        const bool logo[] = {false, true, false, false, true};
        std::vector <std::vector <bool>> status;
        for (int i = 0; i < 5; ++i) {
            CAPTURE(i);
            if (i > 0) {
                run.press(SDL_SCANCODE_SPACE);
            }
            run.frames(3);
            CHECK(logo_shown() == logo[i]);
            status.push_back(status_line());     // a fresh stretcher's: its name, the default values
            CHECK(backdrop_shown());
            run.press(SDL_SCANCODE_B);
            CHECK_FALSE(backdrop_shown());
            run.press(SDL_SCANCODE_W);
            run.press(SDL_SCANCODE_UP);
            run.press(SDL_SCANCODE_RIGHT);
            run.frames(3);
            CHECK(run.running());
            CHECK(run.shown() == 40);
        }
        CHECK(status[0] != status[1]);          // STRSCR, EFFECT4
        CHECK(status[0] != status[2]);          // STRSCR, harmonic
        CHECK(status[1] != status[2]);
        CHECK(status[3] == status[0]);          // around to STRSCR
        CHECK(status[4] == status[1]);
    }
}
