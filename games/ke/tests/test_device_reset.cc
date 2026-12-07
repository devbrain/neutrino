//
// RM6's exit test (painter.md §3.9): a forced device reset re-renders a KE frame pixel for
// pixel. The real game runs through its SDL callbacks (NEUTRINO_MAIN, as in main.cc) on KE's
// resource archive; without the archive the test is skipped.
//
// screenshot() draws every scene again, so the frame after the reset is drawn from what the
// reset restored: the sprite atlases (from their CPU pages, texture_loss_policy::cpu_images),
// the font's atlas (from its producer) and the backdrop layer (redrawn by the scene).
//
#define SDL_MAIN_HANDLED
#include <neutrino/entry_point.hh>
#undef main

#include <doctest/doctest.h>

#include <neutrino/video/image/image.hh>
#include <neutrino/video/texture/screenshot.hh>

#include <ke/krypton_egg.hh>

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <utility>

NEUTRINO_MAIN(krypton_egg)

namespace {
    class session {
        public:
            ~session() {
                SDL_AppQuit(std::exchange(state, nullptr), SDL_APP_SUCCESS);
            }

            SDL_AppResult init(std::string archive) {
                m_archive = std::move(archive);
                char name[] = "ke";
                char* argv[] = {name, m_archive.data(), nullptr};
                return SDL_AppInit(&state, 2, argv);
            }

            void* state = nullptr;

        private:
            std::string m_archive;
    };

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
    session game;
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
