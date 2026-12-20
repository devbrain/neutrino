//
// Created by igor on 20/12/2026.
//

#include <neutrino/input/mouse_pointer.hh>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <neutrino/video/atlas/atlas.hh>
#include <neutrino/video/device.hh>
#include <neutrino/video/painter/draw_picture.hh>
#include <neutrino/video/texture/texture.hh>
#include <sdlpp/core/timer.hh>
#include <sdlpp/video/blend_mode.hh>
#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>

#include "input/mouse_pointer_state.hh"
#include "services/application_scoped.hh"
#include "services/service_locator.hh"
#include "video/atlas/texture_registry.hh"
#include "video/painter/painter_state_stack.hh"

namespace neutrino {
    namespace detail {
        namespace {
            // The pixel of a picture @p factor times its size that @p hotspot (in the picture's
            // own pixels) lands on, kept inside it: an SDL cursor's hotspot must lie in it.
            [[nodiscard]] int scaled_hotspot(float hotspot, int factor, int scaled_side) noexcept {
                const float at = std::floor(hotspot * static_cast <float>(factor));
                const float last = static_cast <float>(scaled_side - 1);
                return static_cast <int>(std::clamp(at, 0.0f, last));
            }

            // SDL's clock, in milliseconds: what SDL plays an animated cursor by.
            [[nodiscard]] std::uint64_t now_ms() {
                return static_cast <std::uint64_t>(sdlpp::timer::elapsed().count());
            }
        }

        pointer_resume resume_pointer(std::span <const std::uint32_t> durations, std::uint64_t elapsed_ms) {
            const std::size_t n = durations.size();
            pointer_resume r{{}, 0};
            if (n == 1) {
                r.steps.push_back({0, durations[0]});
                return r;
            }
            if (durations[n - 1] == 0) {          // played once
                std::uint64_t end = 0;
                for (std::size_t i = 0; i + 1 < n; ++i) {
                    end += durations[i];
                    if (elapsed_ms < end) {
                        r.steps.push_back({i, static_cast <std::uint32_t>(end - elapsed_ms)});
                        for (std::size_t j = i + 1; j < n; ++j) {
                            r.steps.push_back({j, durations[j]});
                        }
                        r.begins_at_ms = elapsed_ms;
                        return r;
                    }
                }
                r.steps.push_back({n - 1, 0});    // on its last frame for good
                r.begins_at_ms = elapsed_ms;
                return r;
            }
            std::uint64_t cycle = 0;              // looping: every duration is at least 1
            for (const std::uint32_t d : durations) {
                cycle += d;
            }
            const std::uint64_t at = elapsed_ms % cycle;
            std::uint64_t begin = 0;
            std::size_t i = 0;
            while (at >= begin + durations[i]) {
                begin += durations[i];
                ++i;
            }
            for (std::size_t k = 0; k < n; ++k) {
                const std::size_t j = (i + k) % n;
                r.steps.push_back({j, durations[j]});
            }
            r.begins_at_ms = begin;
            return r;
        }

        sdlpp::expected <image, std::string> scale_nearest(const image& picture, int factor) {
            // A copy to blit from, with blending off (blending would mix the pixels into the
            // empty image instead of copying them) and no colour or alpha modulation: those are
            // a CPU blit's, not the picture's, and SDL's own cursors do not take them either.
            auto rgba = picture.convert(pixel_format::RGBA8888);
            if (!rgba) {
                return rgba;
            }
            if (const auto raw = rgba->set_blend_mode(sdlpp::blend_mode::none); !raw) {
                return sdlpp::make_unexpectedf(raw.error());
            }
            if (const auto tint = rgba->set_color_mod(sdlpp::color{255, 255, 255, 255}); !tint) {
                return sdlpp::make_unexpectedf(tint.error());
            }
            if (const auto fade = rgba->set_alpha_mod(255); !fade) {
                return sdlpp::make_unexpectedf(fade.error());
            }
            // A new image, not the copy: the copy keeps @p picture's properties.
            auto scaled = image::create_rgb(static_cast <int>(rgba->width()) * factor,
                                            static_cast <int>(rgba->height()) * factor, pixel_format::RGBA8888);
            if (!scaled) {
                return scaled;
            }
            if (const auto blit = rgba->blit_scaled_to(*scaled, sdlpp::scale_mode::nearest); !blit) {
                return sdlpp::make_unexpectedf(blit.error());
            }
            return scaled;
        }

        int mouse_pointer_scale() {
            const fpoint origin = to_window_coords(fpoint{0.0f, 0.0f});
            const fpoint one = to_window_coords(fpoint{1.0f, 1.0f});
            const long factor = std::lround(std::min(one.x - origin.x, one.y - origin.y));
            return factor < 1 ? 1 : static_cast <int>(factor);
        }

        bool mouse_pointer_state::show(std::span <const pointer_step> steps, int factor, const char* call) {
            std::vector <image> pictures;
            pictures.reserve(steps.size());
            std::vector <std::uint32_t> durations;
            durations.reserve(steps.size());
            for (const pointer_step& s : steps) {
                auto scaled = scale_nearest(m_frames[s.frame].picture, factor);
                if (!scaled) {
                    LOG_ERROR(call, "the pointer cannot be scaled by", factor, ":", scaled.error());
                    return false;
                }
                pictures.push_back(std::move(*scaled));
                durations.push_back(s.duration_ms);
            }
            const point hotspot{scaled_hotspot(m_hotspot.x, factor, static_cast <int>(pictures.front().width())),
                                scaled_hotspot(m_hotspot.y, factor, static_cast <int>(pictures.front().height()))};
            auto made = pictures.size() == 1
                            ? sdlpp::cursor::create_color(pictures.front(), hotspot.x, hotspot.y)
                            : sdlpp::cursor::create_animated(std::span <const image>(pictures),
                                                             std::span <const std::uint32_t>(durations),
                                                             hotspot.x, hotspot.y);
            if (!made) {
                LOG_ERROR(call, "the pointer cannot be made:", made.error());
                return false;
            }
            if (const auto shown = made->set(); !shown) {
                LOG_ERROR(call, "the pointer cannot be shown:", shown.error());
                return false;
            }
            m_cursor = std::move(*made);   // the one shown before goes now, no longer current
            m_made = std::move(pictures);
            m_made_durations = std::move(durations);
            m_made_hotspot = hotspot;
            m_scale = factor;
            return true;
        }

        void mouse_pointer_state::set(std::vector <frame> frames, fpoint hotspot, std::uint64_t now_ms) {
            std::vector <pointer_step> steps;
            steps.reserve(frames.size());
            for (std::size_t i = 0; i < frames.size(); ++i) {
                steps.push_back({i, frames[i].duration_ms});
            }
            // show() reads the frames and the hotspot from the state: the ones before come back
            // when SDL refuses the new pointer.
            std::swap(m_frames, frames);
            std::swap(m_hotspot, hotspot);
            if (!show(steps, mouse_pointer_scale(), "set_mouse_pointer():")) {
                std::swap(m_frames, frames);
                std::swap(m_hotspot, hotspot);
                return;
            }
            m_begin_ms = now_ms;
        }

        void mouse_pointer_state::set(std::vector <frame> frames, fpoint hotspot) {
            set(std::move(frames), hotspot, now_ms());
        }

        void mouse_pointer_state::reset() {
            if (const auto back = sdlpp::set_default_cursor(); !back) {
                LOG_ERROR("reset_mouse_pointer():", back.error());
            }
            m_cursor = sdlpp::cursor{};    // destroying the current cursor shows the default
            m_frames.clear();
            m_hotspot = fpoint{0.0f, 0.0f};
            m_scale = 0;
            m_begin_ms = 0;
            m_made.clear();
            m_made_durations.clear();
            m_made_hotspot = point{0, 0};
        }

        void mouse_pointer_state::refresh(std::uint64_t now_ms) {
            if (m_frames.empty()) {
                return;
            }
            const int factor = mouse_pointer_scale();
            if (factor == m_scale) {
                return;
            }
            std::vector <std::uint32_t> durations;
            durations.reserve(m_frames.size());
            for (const frame& f : m_frames) {
                durations.push_back(f.duration_ms);
            }
            const std::uint64_t elapsed = now_ms > m_begin_ms ? now_ms - m_begin_ms : 0;
            const pointer_resume from = resume_pointer(durations, elapsed);
            if (show(from.steps, factor, "The mouse pointer made again at a new scale:")) {
                m_begin_ms = now_ms - from.begins_at_ms;
            }
        }

        void mouse_pointer_state::refresh() {
            refresh(now_ms());
        }

        mouse_pointer_state& require_mouse_pointer() {
            return application_scoped <mouse_pointer_state>::instance();
        }

        mouse_pointer_state* maybe_mouse_pointer() noexcept {
            return application_scoped <mouse_pointer_state>::maybe();
        }
    }

    namespace {
        // ENFORCE: an application runs, from ready() until teardown(): its window is published.
        void require_running(const char* call) {
            ENFORCE(service_locator::instance().maybe_window() != nullptr, call,
                    " needs a running application");
        }

        // A sprite frame's duration in whole milliseconds, at least 1 (0 is SDL's "for good");
        // 0 for an infinite one (a still).
        [[nodiscard]] std::uint32_t to_milliseconds(sim_duration d) noexcept {
            if (!std::isfinite(d.count())) {
                return 0;
            }
            constexpr double most = std::numeric_limits <std::uint32_t>::max();
            const double ms = std::round(static_cast <double>(d.count()) * 1000.0);
            return static_cast <std::uint32_t>(std::clamp(ms, 1.0, most));
        }

        // @p picture's pixels as drawn, read back from a render target of @p size: RGBA8888,
        // straight alpha (texture::to_image()). Drawn with a painter state of its own, the
        // defaults: what the scene current now has set (a tint, a blend) is not the pointer's.
        // An error when the target cannot be made or read back.
        [[nodiscard]] sdlpp::expected <image, std::string> read_picture(atlas_address picture, dim size) {
            auto target = texture::create(size, texture_access::target);
            if (!target) {
                return sdlpp::make_unexpectedf("a render target to read it back from cannot be made");
            }
            // Binding the target and reading it back throw when the renderer refuses: a failure
            // of SDL's, which a pointer logs as it logs the others.
            try {
                {
                    detail::painter_state_stack defaults;
                    detail::painter_state_stack::current_scope current(defaults);
                    target->compose([&] {
                        draw_picture(rect{0, 0, size.width, size.height}, picture);
                    });
                    current.finish("set_mouse_pointer()");
                }
                return detail::scale_nearest(target->to_image(), 1);
            } catch (const std::exception& e) {
                return sdlpp::make_unexpectedf(e.what());
            }
        }

        // The pointer of one picture of an atlas, held by its pivot.
        void point_with(atlas_address picture) {
            const picture_properties p = get_picture_properties(picture);
            ENFORCE(p.rect.w > 0 && p.rect.h > 0, "set_mouse_pointer(): the picture holds no pixels");
            auto pixels = read_picture(picture, dim{p.rect.w, p.rect.h});
            if (!pixels) {
                LOG_ERROR("set_mouse_pointer(): the picture cannot be read back:", pixels.error());
                return;
            }
            std::vector <detail::mouse_pointer_state::frame> frames;
            frames.push_back({std::move(*pixels), 0});
            detail::require_mouse_pointer().set(std::move(frames), p.pivot);
        }
    }

    void set_mouse_pointer_visible(bool visible) {
        require_running("set_mouse_pointer_visible()");
        if (const auto done = visible ? sdlpp::show_cursor() : sdlpp::hide_cursor(); !done) {
            LOG_ERROR("set_mouse_pointer_visible():", done.error());
        }
    }

    bool is_mouse_pointer_visible() {
        require_running("is_mouse_pointer_visible()");
        return sdlpp::is_cursor_visible();
    }

    void set_mouse_pointer(const image& picture, anchor hotspot) {
        require_running("set_mouse_pointer()");
        ENFORCE(static_cast <bool>(picture) && picture.width() > 0 && picture.height() > 0,
                "set_mouse_pointer(): the picture holds no pixels");
        const picture_place whole{rect{0, 0, static_cast <int>(picture.width()), static_cast <int>(picture.height())},
                                  hotspot};
        const fpoint at = whole.pivot_point();
        ENFORCE(std::isfinite(at.x) && std::isfinite(at.y), "set_mouse_pointer(): the hotspot is not finite");
        auto copy = detail::scale_nearest(picture, 1);
        if (!copy) {
            LOG_ERROR("set_mouse_pointer(): the picture cannot be copied:", copy.error());
            return;
        }
        std::vector <detail::mouse_pointer_state::frame> frames;
        frames.push_back({std::move(*copy), 0});
        detail::require_mouse_pointer().set(std::move(frames), at);
    }

    void set_mouse_pointer(atlas_address picture) {
        require_running("set_mouse_pointer()");
        point_with(picture);
    }

    void set_mouse_pointer(sprite_id pointer) {
        require_running("set_mouse_pointer()");
        const sprite_properties whole = get_sprite_properties(pointer);
        std::vector <detail::mouse_pointer_state::frame> frames;
        frames.reserve(whole.frame_count);
        dim size{0, 0};
        fpoint pivot{0.0f, 0.0f};
        for (std::size_t i = 0; i < whole.frame_count; ++i) {
            const sprite_frame_properties f = get_sprite_frame_properties(pointer, i);
            if (i == 0) {
                size = dim{f.rect.w, f.rect.h};
                pivot = f.pivot;
                ENFORCE(size.width > 0 && size.height > 0, "set_mouse_pointer(): frame 0 holds no pixels");
            } else {
                ENFORCE(f.rect.w == size.width && f.rect.h == size.height, "set_mouse_pointer(): frame ", i,
                        " is ", f.rect.w, "x", f.rect.h, ", frame 0 ", size.width, "x", size.height,
                        ": a pointer's frames are of one size");
                ENFORCE(f.pivot.x == pivot.x && f.pivot.y == pivot.y, "set_mouse_pointer(): frame ", i,
                        " has another pivot than frame 0: a pointer is held by one hotspot");
            }
        }
        for (std::size_t i = 0; i < whole.frame_count; ++i) {
            const sprite_frame_properties f = get_sprite_frame_properties(pointer, i);
            auto pixels = read_picture(f.image, size);
            if (!pixels) {
                LOG_ERROR("set_mouse_pointer(): frame", i, "cannot be read back:", pixels.error());
                return;
            }
            const bool stays = i + 1 == whole.frame_count && whole.loop == sprite_loop::once;
            frames.push_back({std::move(*pixels), stays ? 0u : to_milliseconds(f.duration)});
        }
        detail::require_mouse_pointer().set(std::move(frames), pivot);
    }

    void reset_mouse_pointer() {
        require_running("reset_mouse_pointer()");
        if (auto* state = detail::maybe_mouse_pointer()) {
            state->reset();
            return;
        }
        if (const auto back = sdlpp::set_default_cursor(); !back) {
            LOG_ERROR("reset_mouse_pointer():", back.error());
        }
    }
}
