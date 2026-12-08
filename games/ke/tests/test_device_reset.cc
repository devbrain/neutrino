//
// RM6's exit test (painter.md §3.9): a forced device reset re-renders a KE frame pixel for
// pixel. The real game runs through its SDL callbacks on KE's resource archive (ke_session.hh);
// without the archive the test is skipped.
//
// screenshot() draws every scene again, so the frame after the reset is drawn from what the
// reset restored: the sprite atlases (from their CPU pages, texture_loss_policy::cpu_images),
// the font's atlas (from its producer) and the backdrop layer (redrawn by the scene).
//
#include <doctest/doctest.h>

#include <neutrino/video/image/image.hh>
#include <neutrino/video/texture/screenshot.hh>

#include <ke/krypton_egg.hh>

#include "ke_session.hh"

#include <filesystem>
#include <string>

namespace {
    // How many pixels differ; -1 when the sizes do.
    [[nodiscard]] long differing(const neutrino::image& a, const neutrino::image& b) {
        if (a.width() != b.width() || a.height() != b.height()) {
            return -1;
        }
        long count = 0;
        for (int y = 0; y < static_cast <int>(a.height()); ++y) {
            for (int x = 0; x < static_cast <int>(a.width()); ++x) {
                const auto p = a.get_pixel(x, y);
                const auto q = b.get_pixel(x, y);
                REQUIRE(p.has_value());
                REQUIRE(q.has_value());
                if (p->r != q->r || p->g != q->g || p->b != q->b || p->a != q->a) {
                    ++count;
                }
            }
        }
        return count;
    }
}

TEST_CASE("a forced device reset re-renders a KE frame pixel for pixel") {
    const std::string archive = krypton_egg::default_archive;
    if (!std::filesystem::exists(archive)) {
        MESSAGE("no KE archive at ", archive, ": skipped");
        return;
    }
    ke_test::session game;
    REQUIRE(game.init(archive) == SDL_APP_CONTINUE);
    for (int frame = 0; frame < 3; ++frame) {
        REQUIRE(SDL_AppIterate(game.state) == SDL_APP_CONTINUE);
    }
    const neutrino::image before = neutrino::screenshot();

    SDL_Event reset{};
    reset.type = SDL_EVENT_RENDER_DEVICE_RESET;
    REQUIRE(SDL_AppEvent(game.state, &reset) == SDL_APP_CONTINUE);
    const neutrino::image after = neutrino::screenshot();
    CHECK(differing(before, after) == 0);

    // And the game goes on.
    CHECK(SDL_AppIterate(game.state) == SDL_APP_CONTINUE);
}
