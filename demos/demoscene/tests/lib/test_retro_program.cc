//
// The RETRO library's programs: 60 frames a second, the screen cleared before each, shown at 4:3 on
// any viewport.
//
#include <doctest/doctest.h>

#include <cstddef>
#include <vector>

#include <neutrino/video/color.hh>
#include <retro_program.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// A RETRO program made to look at: its frames counted and their times added up, each finding
/// the framebuffer cleared, or as the last frame left it where @p kept.
class probe_retro final : public demoscene::retro_program {
public:
    explicit probe_retro(bool kept = false)
        : retro_program(kept ? before_frame::keep : before_frame::clear) {}

    int frames = 0;
    double first = -1;                      ///< the first frame's time
    double time = 0;
    bool cleared = true;

private:
    void frame(double deltatime) override {
        const auto fb = framebuffer();
        cleared = cleared && fb.front() == 0 && fb.back() == 0;
        fb.front() = 7;
        fb.back() = 7;
        if (frames++ == 0) {
            first = deltatime;
        }
        time += deltatime;
    }
};

/// A RETRO program that lights its framebuffer's first and last pixels white.
class corners_retro final : public demoscene::retro_program {
private:
    void frame(double) override {
        set_color(1, 255, 255, 255);
        framebuffer().front() = 1;
        framebuffer().back() = 1;
    }
};

} // namespace

TEST_SUITE("demoscene::lib::retro_program") {
    TEST_CASE("a RETRO program draws 60 frames a second, told 0 s then 1/60 s, its screen cleared before each") {
        launcher_run run({});                   // the screen needs the application
        probe_retro program;
        step(program, 0.1f);
        CHECK(program.frames == 6);
        step(program, 1.0f);
        CHECK(program.frames == 14);
        CHECK(program.first == 0.0);
        CHECK(program.time == doctest::Approx(13.0 / 60.0));
        CHECK(program.cleared);
        probe_retro kept(true);                 // a DEMO_Render2 program: the screen as it left it
        step(kept, 0.1f);
        CHECK(kept.frames == 6);
        CHECK_FALSE(kept.cleared);
    }

    TEST_CASE("a RETRO screen shows at 4:3, as large as the viewport holds, with bars at its sides or ends") {
        launcher_run run({});                   // the renderer needs the application
        corners_retro program;
        step(program, 0.1f);
        const auto lit = [](const std::vector <neutrino::color>& shot, int width, int x, int y) {
            const neutrino::color& c = shot[static_cast <std::size_t>(y * width + x)];
            return c.r != 0 || c.g != 0 || c.b != 0;
        };
        const auto row_black = [&lit](const std::vector <neutrino::color>& shot, int width, int y) {
            for (int x = 0; x < width; ++x) {
                if (lit(shot, width, x, y)) {
                    return false;
                }
            }
            return true;
        };
        // Narrower than 4:3: 240x180 in the middle, bars above and below
        const std::vector <neutrino::color> narrow = drawn(run, program, {240, 240});
        CHECK(lit(narrow, 240, 0, 30));
        CHECK(lit(narrow, 240, 239, 209));
        CHECK(row_black(narrow, 240, 29));
        CHECK(row_black(narrow, 240, 210));
        // Wider: 320x240 in the middle, bars at the sides
        const std::vector <neutrino::color> wide = drawn(run, program, {400, 240});
        CHECK(lit(wide, 400, 40, 0));
        CHECK(lit(wide, 400, 359, 239));
        CHECK_FALSE(lit(wide, 400, 39, 0));
        CHECK_FALSE(lit(wide, 400, 360, 239));
    }
}
