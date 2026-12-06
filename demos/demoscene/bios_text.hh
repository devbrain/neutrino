#pragma once

#include <neutrino/video/text/font.hh>

namespace demoscene {

/**
 * @brief The 8x8 BIOS font, registered while this lives.
 *
 * The gallery draws its HUD in it with neutrino::draw_text(); the effects that write text into
 * their VGA buffers take its pixels as a neutrino::text_mask() and colour them themselves.
 * Nearest-filtered, so text drawn at a scale stays crisp. It converts to the font_id both take.
 */
class bios_text {
public:
    bios_text()
        : m_font(neutrino::register_font(neutrino::bios_font::cga_8x8,
                                         neutrino::atlas_texture_format::automatic,
                                         neutrino::texture_filter::nearest)) {
    }

    ~bios_text() {
        neutrino::unregister_font(m_font);
    }

    bios_text(const bios_text&) = delete;
    bios_text& operator=(const bios_text&) = delete;

    operator neutrino::font_id() const noexcept { return m_font; }

private:
    neutrino::font_id m_font;
};

} // namespace demoscene
