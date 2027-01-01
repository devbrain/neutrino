#pragma once

#include "effect_base.hh"

#include <neutrino/neutrino.hh>
#include <neutrino/video/text/font.hh>

#include <cstddef>
#include <memory>
#include <optional>

namespace demoscene {

/// @brief The HUD's font: DejaVu Sans Mono, embedded in the program, at the HUD's size, with
///        Greek letters and mathematical signs besides Latin-1.
[[nodiscard]] neutrino::font make_hud_font();

/**
 * @brief The effects, one at a time, pushed over the launcher's cards.
 *
 * An effect is made when it is opened and destroyed when it is left. Tab or Page Down shows
 * the next one, Backspace or Page Up the one before, F1 hides and shows the HUD (the effect's
 * keys and the gallery's), and Escape goes back to the cards. While the mouse pointer is near
 * the top of the screen, a status bar there shows the source file of the program shown.
 */
class gallery_scene final : public neutrino::base_scene {
public:
    /// Shows effect @p first (its index in all()). @p shown is kept as the index of the
    /// effect on screen, for the cards to focus its card when Escape brings them back.
    gallery_scene(std::size_t first, std::optional <std::size_t>& shown);
    ~gallery_scene() override = default;

    void fixed_update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render() override;

    void switch_effect(std::size_t index);
    void next_effect();
    void prev_effect();

private:
    void render_hud(const neutrino::rect& viewport);
    void render_status_bar(const neutrino::rect& viewport);

    neutrino::font m_font = make_hud_font();
    std::optional <std::size_t>& m_shown;
    std::unique_ptr <effect_base> m_effect; // the one shown
    std::size_t m_active_index = 0;
    bool m_show_hud = true;
    bool m_pointer_at_top = false; // the pointer near the top: the status bar shows
};

} // namespace demoscene
