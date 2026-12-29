#pragma once

#include "../../gallery/effect_base.hh"
#include "../../screen/display.hh"

#include <neutrino/video/text/font.hh>
#include <neutrino/video/canvas/canvas.hh>

#include <string>

namespace demoscene {

/**
 * @brief What STRSCR's two stretchers share on their card: a 320x200 canvas with one palette, a
 *        copper-bar backdrop that B switches, and a status line along the bottom.
 *
 * update() advances the time, reads B, and passes the frame to step(); render() lays the
 * backdrop (or black), lets draw() draw over it, writes status() at the bottom, and shows it all.
 */
class copper_stretcher : public effect_base {
public:
    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;

protected:
    copper_stretcher();

    /// The stretcher's own keys and motion over @p delta seconds.
    virtual void step(float delta, const neutrino::input_snapshot& in) = 0;
    /// Draws the stretcher over the backdrop.
    virtual void draw() = 0;
    /// The status line's text.
    [[nodiscard]] virtual std::string status() const = 0;

    [[nodiscard]] neutrino::indexed_canvas& canvas() noexcept { return m_canvas; }
    /// The CGA's 8x8 font: logos, scroll texts, the status line.
    [[nodiscard]] const neutrino::font& font() const noexcept { return m_font; }
    /// Seconds since the stretcher started.
    [[nodiscard]] float time() const noexcept { return m_time; }

private:
    void draw_backdrop();

    neutrino::indexed_canvas m_canvas = neutrino::indexed_canvas::create(screen_size);
    neutrino::font m_font = neutrino::font::create(neutrino::bios_font::cga_8x8);
    float m_time = 0.0f;
    bool m_show_backdrop = true;
};

} // namespace demoscene
