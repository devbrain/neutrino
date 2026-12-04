//
// Created by igor on 03/07/2026.
//

#include <neutrino/video/device.hh>

#include "video/draw_failures.hh"

namespace neutrino {
    namespace {
        // Total draw failures since startup; read through draw_failure_count().
        std::uint64_t g_draw_failures = 0;
    }

    std::uint64_t draw_failure_count() noexcept {
        return g_draw_failures;
    }

    void detail::count_draw_failure() noexcept {
        ++g_draw_failures;
    }
}
