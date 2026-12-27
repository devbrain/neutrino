//
// The texture operations that bind a texture as the render target: they go through the painter
// context (the bound target, its clip, discarding), so they live with the painter. See
// texture.hh.
//

#include <neutrino/video/texture/texture.hh>
#include <neutrino/video/device.hh>

#include <failsafe/enforce.hh>
#include <failsafe/exception.hh>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

#include "video/draw_failures.hh"
#include "video/painter/painter_context.hh"
#include "video/texture/target_geometry.hh"

namespace neutrino {
    namespace {
        [[nodiscard]] image read_current_target() {
            auto pixels = get_renderer().read_pixels();
            if (!pixels) {
                THROW_RUNTIME("reading the render target back failed:", pixels.error());
            }
            return std::move(*pixels);
        }

        // One premultiplied channel as straight colour: divided by @p a, rounded, at most 255.
        [[nodiscard]] std::uint32_t straight_channel(std::uint32_t c, std::uint32_t a) noexcept {
            return std::min <std::uint32_t>(255u, (c * 255u + a / 2u) / a);
        }

        // @p img, premultiplied, as straight colour: each pixel's colour divided by its
        // alpha. A pixel with alpha 0 has no straight colour; it becomes transparent black.
        // Worked on in ARGB8888, and handed back in the format it came in.
        [[nodiscard]] image straight_from_premultiplied(image img) {
            const pixel_format original = img.format();
            if (original != pixel_format::ARGB8888) {
                auto converted = img.convert(pixel_format::ARGB8888);
                if (!converted) {
                    THROW_RUNTIME("converting a read-back texture failed:", converted.error());
                }
                img = std::move(*converted);
            }
            if (const auto locked = img.lock(); !locked) {
                THROW_RUNTIME("locking a read-back texture failed:", locked.error());
            }
            const std::span <std::uint8_t> bytes = img.pixels();
            const std::size_t pitch = img.pitch();
            const auto width = static_cast <std::size_t>(img.width());
            const auto height = static_cast <std::size_t>(img.height());
            for (std::size_t y = 0; y < height; ++y) {
                auto* row = reinterpret_cast <std::uint32_t*>(bytes.data() + y * pitch);
                for (std::size_t x = 0; x < width; ++x) {
                    const std::uint32_t p = row[x];
                    const std::uint32_t a = p >> 24;
                    if (a == 255u) {
                        continue;
                    }
                    if (a == 0u) {
                        row[x] = 0u;
                        continue;
                    }
                    row[x] = (a << 24) | (straight_channel((p >> 16) & 0xFFu, a) << 16)
                             | (straight_channel((p >> 8) & 0xFFu, a) << 8) | straight_channel(p & 0xFFu, a);
                }
            }
            img.unlock();
            if (original != pixel_format::ARGB8888) {
                auto back = img.convert(original);
                if (!back) {
                    THROW_RUNTIME("converting a read-back texture failed:", back.error());
                }
                return std::move(*back);
            }
            return img;
        }

        // The bound target's logical presentation off while it lives, put back when it ends:
        // under one SDL reads back only the render area, and fails where an overscan reaches
        // past the target.
        class presentation_off {
            public:
                presentation_off()
                    : m_held(detail::bound_target_geometry()) {
                    detail::apply_presentation(detail::target_geometry{m_held.size});
                }

                ~presentation_off() {
                    try {
                        detail::apply_presentation(m_held);
                    } catch (...) {
                        detail::count_draw_failure();
                    }
                }

                presentation_off(const presentation_off&) = delete;
                presentation_off& operator=(const presentation_off&) = delete;

            private:
                detail::target_geometry m_held;
        };

        // Make @p tex the render target; a failure is an error, not a no-op.
        void set_render_target(const sdlpp::texture& tex) {
            const auto bound = get_renderer().set_target(tex);
            detail::count_target_switch();        // counted even on failure: the target may have changed
            if (!bound) {
                THROW_RUNTIME("binding the render target failed:", bound.error());
            }
        }
    }

    // ---- renderer_target_scope ------------------------------------------------------------------

    // The guard restores on destruction and a moved-from guard restores nothing, so moving and
    // resetting the optional is all the bookkeeping a scope needs.
    renderer_target_scope::renderer_target_scope(sdlpp::renderer& r) // sdlpp-ok: private
        : m_before(detail::save_target()) {
        m_guard.emplace(r);
    }

    renderer_target_scope::renderer_target_scope(renderer_target_scope&& other) noexcept
        : m_guard(std::move(other.m_guard)), m_before(other.m_before), m_target(other.m_target) {
        other.m_guard.reset();
    }

    renderer_target_scope& renderer_target_scope::operator=(renderer_target_scope&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        if (m_guard && other.m_guard && m_target != nullptr && other.m_before.bound == m_target
            && other.m_before.canvas == nullptr) {
            // Begun inside this scope: its texture stays bound, and this scope's guard and
            // saved state still put back what was bound before this one began.
            other.m_guard->release();
            other.m_guard.reset();
            m_target = other.m_target;
            return *this;
        }
        end();
        m_guard = std::move(other.m_guard);
        m_before = other.m_before;
        m_target = other.m_target;
        other.m_guard.reset();
        return *this;
    }

    renderer_target_scope::~renderer_target_scope() {
        end();
    }

    void renderer_target_scope::end() noexcept {
        if (m_guard) {
            m_guard.reset();                      // the previous target is bound again
            detail::count_target_switch();
            detail::restore_target(m_before);     // it discards as before; its clip
        }
    }

    // ---- texture: binding -----------------------------------------------------------------------

    renderer_target_scope texture::bind(std::optional <color> clear) {
        ENFORCE(m_access == texture_access::target, "bind() needs a target texture");
        auto& r = get_renderer();
        renderer_target_scope scope(r);
        set_render_target(m_texture);
        detail::texture_bound(*this);             // drawn into; the painter's clip, or none
        scope.m_target = this;
        if (clear) {
            detail::clear_bound_target(*clear);
        }
        return scope;
    }

    image texture::to_image() const {
        ENFORCE(m_access == texture_access::target, "to_image() needs a target texture");
        renderer_target_scope restore(get_renderer());
        set_render_target(m_texture);
        image img = [] {
            const presentation_off all_of_it;
            return read_current_target();
        }();
        if (m_alpha == neutrino::alpha_mode::premultiplied) {
            return straight_from_premultiplied(std::move(img));
        }
        return img;
    }
}
