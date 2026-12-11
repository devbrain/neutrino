//
// Created by igor on 10/12/2026.
//

#include <cmath>
#include <string_view>
#include <utility>

#include <failsafe/enforce.hh>

#include <neutrino/video/text/font.hh>
#include <neutrino/video/text/text_layout.hh>

#include "services/application_scoped.hh"
#include "ui/ui_fonts.hh"

namespace neutrino::detail {
    ui_fonts::ui_fonts() = default;

    ui_fonts::~ui_fonts() {
        if (m_default) {
            unregister_font(*m_default); // (shutdown-safe: nothing once the fonts are gone)
        }
    }

    const nk_user_font& ui_fonts::get(const ui_font& f) {
        ENFORCE(std::isfinite(f.params.scale) && f.params.scale > 0.0f,
                "a UI font's scale must be finite and positive:", f.params.scale);
        const key k{f.font, f.params.scale, f.params.letter_spacing, f.params.tab_width};
        if (const auto found = m_fonts.find(k); found != m_fonts.end()) {
            return found->second->native;
        }
        // Throws for a font that is not registered: the font is checked here, not in Nuklear.
        const font_properties props = get_font_properties(f.font);

        auto made = std::make_unique <entry>(nk_user_font{}, f, this);
        made->native.userdata = nk_handle_ptr(made.get());
        made->native.height = static_cast <float>(props.line_height) * f.params.scale;
        made->native.width = &ui_fonts::width;
        const entry* e = made.get();
        m_fonts.emplace(k, std::move(made));
        m_by_native.emplace(&e->native, e);
        return e->native;
    }

    const ui_font* ui_fonts::font_of(const nk_user_font* native) const noexcept {
        const auto found = m_by_native.find(native);
        return found == m_by_native.end() ? nullptr : &found->second->font;
    }

    font_id ui_fonts::default_font() {
        if (!m_default) {
            m_default = register_font(bios_font::vga_8x16);
        }
        return *m_default;
    }

    void ui_fonts::rethrow_failure() {
        if (m_failure) {
            std::rethrow_exception(std::exchange(m_failure, nullptr));
        }
    }

    float ui_fonts::width(nk_handle handle, float, const char* text, int length) noexcept {
        auto* e = static_cast <entry*>(handle.ptr);
        if (length <= 0) {
            return 0.0f;
        }
        try {
            const dim size = measure(std::string_view(text, static_cast <std::size_t>(length)), e->font.font,
                                     e->font.params);
            return static_cast <float>(size.width);
        } catch (...) {
            // Kept for rethrow_failure(): an exception must not pass through Nuklear's C. The
            // first one is what went wrong; the rest follow from it.
            if (!e->owner->m_failure) {
                e->owner->m_failure = std::current_exception();
            }
            return 0.0f;
        }
    }

    ui_fonts& require_ui_fonts() {
        return application_scoped <ui_fonts>::instance();
    }
}

namespace neutrino {
    nkx::font_ref to_nk_font(const ui_font& f) {
        return nkx::font_ref(detail::require_ui_fonts().get(f));
    }

    namespace detail {
        nkx::font_ref to_nk_font(const generic_handle <font_id_tag>& f) {
            return neutrino::to_nk_font(ui_font{f});
        }
    }
}
