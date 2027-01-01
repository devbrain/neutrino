//
// Card 23, Isosurface Metaballs: the programs Space cycles, metaballs.cpp and blobs.cpp against
// their sources written again, the other metaballs' frames against their programs', the keys, and
// the gallery's own first picture.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <SDL3/SDL.h>
#include <effects/metaballs/metaballs.hh>
#include <gallery/effect_base.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>
#include <runtime/glibc_random.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// metaballs.cpp, written again from Johan Gardhage's source: whether pixel (x, y) is white in
/// the frame drawn after @p moves moves.
class metaballs_program {
public:
    metaballs_program() {
        for (ball& b : m_balls) {
            b.x = static_cast <float>(random_scaled(m_random, 320));
            b.y = static_cast <float>(random_scaled(m_random, 240));
            b.vx = random_scaled(m_random, 2.0f);
            b.vy = random_scaled(m_random, 2.0f);
            b.r = static_cast <float>(random_scaled(m_random, 10) + 10);
        }
    }
    [[nodiscard]] bool white(int x, int y) const {
        float sum = 0;
        for (const ball& b : m_balls) {
            const float a = static_cast <float>(x) - b.x;
            const float c = static_cast <float>(y) - b.y;
            sum += 50 * b.r / std::sqrt(a * a + c * c);
        }
        return sum >= 50;
    }
    void move() {
        for (ball& b : m_balls) {
            b.vx = b.x < 0 || b.x > 320 ? -b.vx : b.vx;
            b.vy = b.y < 0 || b.y > 240 ? -b.vy : b.vy;
            b.x += b.vx;
            b.y += b.vy;
        }
    }

private:
    struct ball {
        float x, y, vx, vy, r;
    };
    demoscene::glibc_random m_random;
    std::array <ball, 5> m_balls{};
};

/// blobs.cpp, written again from Johan Gardhage's source: its screen after each frame.
class blobs_program {
public:
    blobs_program() {
        for (int y = 0; y < 40; ++y) {
            for (int x = 0; x < 40; ++x) {
                const auto d = static_cast <float>((y - 20) * (y - 20) + (x - 20) * (x - 20));
                const float f = d / 400;
                const double base = 0.7 - static_cast <double>(f * f);
                // pow of a negative number is NaN, which x86 casts to 0
                m_blob[static_cast <std::size_t>(y * 40 + x)] =
                    d <= 400 && base >= 0 ? static_cast <int>(std::pow(base, 3.3) * 255.0) : 0;
            }
        }
        m_pos.fill({140, 100});
    }
    const std::vector <int>& frame() {
        for (auto& p : m_pos) {
            p[0] += random_scaled(m_random, 5) - 2;
            p[1] += random_scaled(m_random, 5) - 2;
        }
        std::fill(m_screen.begin(), m_screen.end(), 0);
        for (auto& p : m_pos) {
            if (p[0] > 0 && p[0] < 280 && p[1] > 0 && p[1] < 200) {
                for (int y = 0; y < 40; ++y) {
                    for (int x = 0; x < 40; ++x) {
                        int& c = m_screen[static_cast <std::size_t>((p[1] + y) * 320 + p[0] + x)];
                        c = std::min(c + m_blob[static_cast <std::size_t>(y * 40 + x)], 255);
                    }
                }
            } else {
                p = {140, 100};
            }
        }
        return m_screen;
    }

private:
    demoscene::glibc_random m_random;
    std::array <int, 1600> m_blob{};
    std::array <std::array <int, 2>, 160> m_pos{};
    std::vector <int> m_screen = std::vector <int>(320 * 240, 0);
};

} // namespace

TEST_SUITE("demoscene::effects::metaballs") {
    TEST_CASE("Space cycles Gardhage's three metaballs, Turpeau's and the gallery's own, each with its texts") {
        launcher_run run({});                   // the canvases need the application
        CHECK(check_variants(23, {"metaballs.cpp:", "blobs.cpp:", "metaballs2.cpp:", "metaball:",
                                  "The gallery's own"}) == variants_shown{.formulas = 5, .files = 5});
    }

    TEST_CASE("metaballs.cpp and blobs.cpp draw what their programs draw, as at one of their frames, at 4:3") {
        launcher_run run({"23"});
        REQUIRE(run.shown() == 23);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        // At most 5 steps of 1/120 s a frame: 32 frames are at most 80 of the program's frames,
        // far inside the searches below
        run.frames(30);
        // metaballs.cpp: sample pixels until a frame matches them, then every pixel
        {
            const std::vector <neutrino::color> shown = window_shot({320, 240}, fit::aspect);
            const neutrino::color white = neutrino::color(255, 255, 255);
            const auto lit = [&shown, &white](int x, int y) {
                return same_rgb(shown[static_cast <std::size_t>(y * 320 + x)], white);
            };
            metaballs_program program;
            std::optional <int> found;
            for (int k = 1; k <= 300 && !found; ++k) {
                bool same = true;
                for (int i = 0; i < 97 && same; ++i) {
                    const int x = i * 37 % 320;
                    const int y = i * 53 % 240;
                    same = program.white(x, y) == lit(x, y);
                }
                for (int y = 0; y < 240 && same; ++y) {
                    for (int x = 0; x < 320 && same; ++x) {
                        same = program.white(x, y) == lit(x, y) &&
                               (lit(x, y) || same_rgb(shown[static_cast <std::size_t>(y * 320 + x)], {}));
                    }
                }
                if (same) {
                    found = k;
                }
                program.move();
            }
            CHECK(found.has_value());
        }
        run.press(SDL_SCANCODE_SPACE);
        run.frames(30);
        {
            const std::vector <neutrino::color> shown = window_shot({320, 240}, fit::aspect);
            blobs_program program;
            std::optional <int> found;
            for (int k = 1; k <= 300 && !found; ++k) {
                const std::vector <int>& screen = program.frame();
                bool same = true;
                for (std::size_t i = 0; i < screen.size() && same; ++i) {
                    const int c = screen[i];
                    const neutrino::color want(static_cast <std::uint8_t>(c / 2.5), static_cast <std::uint8_t>(c / 1.5),
                                               static_cast <std::uint8_t>(c));
                    same = same_rgb(want, shown[i]);
                }
                if (same) {
                    found = k;
                }
            }
            CHECK(found.has_value());
        }
    }

    TEST_CASE("M, not Space, changes the gallery's own style: Space is the card's") {
        launcher_run run({"23"});
        REQUIRE(run.shown() == 23);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (int i = 0; i < 4; ++i) {
            run.press(SDL_SCANCODE_SPACE);      // on to the gallery's own
        }
        // The smooth style colours the field's halo too; the solid blob only its inside
        const auto lit = [] {
            const std::vector <neutrino::color> shot = window_shot({320, 200});
            return static_cast <std::size_t>(std::count_if(shot.begin(), shot.end(), [](const neutrino::color& c) {
                return c.r + c.g + c.b > 60;
            }));
        };
        run.frames(3);
        const std::size_t smooth = lit();
        run.press(SDL_SCANCODE_M);
        run.frames(3);
        const std::size_t solid = lit();
        CAPTURE(smooth);
        CAPTURE(solid);
        CHECK(solid * 3 < smooth * 2);
        CHECK(run.shown() == 23);
    }

    TEST_CASE("metaballs2.cpp and metaball draw what their programs drew; T and L change metaball's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(23, 2);  // metaballs2.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xea0692e8}, {300, 0x8e9c235a}, {599, 0xefdd5ef7}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(23, 3);  // metaball
            check_frames(run, *effect, 70, {320, 200}, {{200, neutrino::key::t}, {300, neutrino::key::t},
                          {400, neutrino::key::t}, {500, neutrino::key::l}, {600, neutrino::key::t},
                          {700, neutrino::key::l}, {800, neutrino::key::t}, {900, neutrino::key::t},
                          {1000, neutrino::key::l}},
                         {{150, 0x612607af}, {250, 0x7563f7e4}, {350, 0xd518d1b3}, {450, 0x1e0af6ac}, {550, 0xe9ec9c25},
                          {650, 0xb43d8c1e}, {750, 0xd6be4709}, {850, 0x905d02ee}, {950, 0xbf694975},
                          {1199, 0xd2d54977}});
        }
    }

    TEST_CASE("the gallery's own metaballs, drawn before their first update, are already on their orbits") {
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> unstepped = demoscene::make_liquid_metaballs();
        const std::unique_ptr <demoscene::effect_base> stepped = demoscene::make_liquid_metaballs();
        step(*stepped, 0.0f);                   // placed by step() at the orbits' start
        CHECK(fnv1a(drawn(run, *unstepped, {320, 200})) == fnv1a(drawn(run, *stepped, {320, 200})));
    }
}
