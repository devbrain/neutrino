//
// The demoscene gallery's launcher, run headless through its real SDL lifecycle: every effect
// opens, runs, and goes back to the cards on Escape; Tab and Backspace step between effects;
// every card's text has glyphs in the fonts that draw it. Also the emulated VGA text screen the
// text-mode scrollers draw on, and the scrollers' keys.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <SDL3/SDL.h>
#include <effects.hh>
#include <gallery_scene.hh>
#include <launcher.hh>
#include <text_mode_canvas.hh>
#include <neutrino/application.hh>
#include <neutrino/input/input_snapshot.hh>
#include <neutrino/video/image/palette.hh>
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

TEST_SUITE("demoscene::text-mode scrollers") {
    TEST_CASE("Space cycles four scrollers; C switches TheDraw's raster bars, S the giant blocks' size") {
        launcher_run run({});                   // the screen needs the fonts
        const auto effects = demoscene::all();
        const auto card = std::find_if(effects.begin(), effects.end(), [](const demoscene::effect_info* e) {
            return e->number == 48;
        });
        REQUIRE(card != effects.end());
        const neutrino::font hud = demoscene::make_hud_font();
        const std::unique_ptr <demoscene::effect_base> scrollers = (*card)->make_effect();
        const auto press = [&scrollers](neutrino::key k) {
            neutrino::input_snapshot in;
            in.set_key(k, neutrino::button_state{.pressed = true, .released = false, .held = true});
            scrollers->update(neutrino::sim_duration(1.0f / 60.0f), in);
        };
        std::set <std::string> formulas;
        std::set <std::string> descriptions;
        const auto note = [&] {
            check_glyphs(hud, scrollers->math_formula());
            check_glyphs(hud, scrollers->description());
            formulas.emplace(scrollers->math_formula());
            descriptions.emplace(scrollers->description());
        };
        const std::string thedraw(scrollers->math_formula());
        note();
        press(neutrino::key::c);                // raster bars
        note();
        press(neutrino::key::c);
        CHECK(scrollers->math_formula() == thedraw);
        press(neutrino::key::s);                // only the giant blocks have sizes
        CHECK(scrollers->math_formula() == thedraw);
        press(neutrino::key::space);            // giant blocks, smooth
        note();
        press(neutrino::key::s);                // huge
        note();
        press(neutrino::key::space);            // the glyph sine
        note();
        press(neutrino::key::space);            // Oldy
        note();
        CHECK(formulas.size() == 6);
        CHECK(descriptions.size() == 6);
        press(neutrino::key::space);
        CHECK(scrollers->math_formula() == thedraw);
    }

    TEST_CASE("Space shows each scroller in turn; C, S and R work in theirs") {
        launcher_run run({"48"});
        run.frames(10);
        REQUIRE(run.shown() == 48);
        run.press(SDL_SCANCODE_C);              // TheDraw: raster bars on, then off
        run.frames(5);
        run.press(SDL_SCANCODE_C);
        for (int i = 0; i < 4; ++i) {
            run.press(SDL_SCANCODE_SPACE);
            run.frames(10);
            if (i == 0) {                       // giant blocks: huge, then smooth again
                run.press(SDL_SCANCODE_S);
                run.frames(40);
                run.press(SDL_SCANCODE_S);
                run.frames(10);
            }
            run.press(SDL_SCANCODE_R);
            run.frames(5);
            CHECK(run.running());
            CHECK(run.shown() == 48);
        }
    }
}
