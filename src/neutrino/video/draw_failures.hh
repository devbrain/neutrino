//
// Created by igor on 16/11/2026.
//

#pragma once

namespace neutrino::detail {
    /// Counts one failure in draw_failure_count(), for engine code outside DRAW_CHECK (painter/draw_common.hh) whose failure
    /// the counter must include, such as a render target the texture allocator cannot make. It
    /// does not log.
    void count_draw_failure() noexcept;
}
