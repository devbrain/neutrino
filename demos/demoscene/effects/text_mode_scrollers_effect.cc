#include "effect_base.hh"
#include "../effects.hh"
#include "../text_mode_canvas.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace demoscene {

namespace {

/**
 * @brief Bas van Gaalen's text-mode scrollers (1994) on an emulated VGA text screen.
 *
 * Space cycles four scrollers, each run at the original's 70 vertical retraces a second:
 * - SCR_TXT2: a TheDraw multicolour proportional font (CHARS.INC) scrolled a cell a retrace
 *   in 80x50; C toggles TXTSCR2's raster bars, DAC entry 59 rewritten on the first 200 scanlines.
 * - SCR_HUGE / SCR_SMTH (S switches): the 8x16 ROM font blown up to 4x3 cells a pixel in
 *   80x50, or to a cell a pixel in 80x25, there scrolled pixel by pixel with pel panning
 *   under a line-compare split that keeps the caption still.
 * - SCR_TXT1: characters 128-135 redefined as dashes on glyph rows 0-7, so a sine places
 *   every font pixel on its exact scanline; the cursor blinks after the caption.
 * - SCROLL ("Oldy"): a C64-style proportional font drawn with block characters, two cells a
 *   retrace in 80x25.
 */
class text_mode_scrollers_effect final : public effect_base {
public:
    text_mode_scrollers_effect();

    void update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) override;
    void render(const neutrino::rect& viewport) override;
    [[nodiscard]] std::string_view math_formula() const noexcept override;
    [[nodiscard]] std::string_view description() const noexcept override;

private:
    enum class scroller { thedraw, giant_blocks, glyph_sine, oldy };

    // Sets the screen up for the scroller shown, as its program did at start.
    void start();
    // What the scroller shown did in one vertical retrace.
    void retrace();
    void retrace_thedraw();
    void retrace_huge();
    void retrace_smooth();
    void retrace_glyph_sine();
    void retrace_oldy();
    void set_raster(bool on);
    // Moves memory row @p row @p cells to the left; its last @p cells cells keep theirs.
    void shift_left(int row, int cells);
    // The next character of @p text, from m_text on.
    [[nodiscard]] unsigned char next_char(std::string_view text);

    std::optional <text_mode_canvas> m_screen;  // made by start()
    scroller m_scroller = scroller::thedraw;
    bool m_raster = false;                      // SCR_TXT2: TXTSCR2's raster bars
    bool m_smooth = true;                       // SCR_SMTH, else SCR_HUGE
    double m_retraces_owed = 0.0;

    std::vector <std::uint8_t> m_rom;           // the ROM font the text is read from
    std::size_t m_text = 0;                     // the next character of the scroll text
    int m_char = 0;                             // the character coming in
    int m_step = 0;                             // retraces (or columns) of it done
    int m_steps = 0;                            // retraces (or columns) it takes
    int m_pixel = 0;                            // SCR_SMTH: pixels of the incoming column shown
    int m_phase = 0;                            // SCR_TXT1: the sine's phase
    std::array <std::array <bool, 8>, 80> m_bitmap{};  // SCR_TXT1: the font pixels on screen
    std::vector <int> m_dashes;                 // SCR_TXT1: the cells holding a dash
    std::array <int, 255> m_sine{};             // SCR_TXT1: the scanline of each phase
    std::array <std::string, 3> m_oldy_font;    // SCROLL: the font's three lines, CP437
};

// SCR_TXT2's font, as CHARSET.PAS made CHARS.INC from a TheDraw file: 5 rows of cells, the
// attribute in the high byte and the CP437 character in the low.
constexpr std::uint16_t thedraw_font[5][321] = {
    {  // row 0
        0x0F20, 0x0F20, 0x0F20, 0x0F20, 0x0F20, 0x0F20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC,
        0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0B20,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0720, 0x0720, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20,
        0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20,
        0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0BDC, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0BDC,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20,
        0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0B20, 0x0BDC, 0x0BDC, 0x0720, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC,
        0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0B20, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20,
        0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB,
        0x03DC, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC,
        0x0BDC, 0x0BDC, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720,
        0x0320, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20,
        0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0BDC,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20,
        0x0B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0BDC, 0x0BDC,
        0x0BDC, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0000,
    },
    {  // row 1
        0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x03DF,
        0x03DF, 0x03DF, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB,
        0x3B20, 0x03DF, 0x03DF, 0x03DF, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x03DF, 0x03DF, 0x03DF, 0x3BDB,
        0x3BDB, 0x3BDB, 0x3B20, 0x03DF, 0x03DF, 0x0320, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB,
        0x03DB, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3B20,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x0720, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20,
        0x0B20, 0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB,
        0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20,
        0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB,
        0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x3BDB,
        0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DB, 0x3BDB, 0x3BDB, 0x3BDB,
        0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB,
        0x3BDB, 0x03DB, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB,
        0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x03DF, 0x03DF, 0x03DF, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20,
        0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0BDF, 0x3BDF, 0x3BDF, 0x3B20,
        0x03DF, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20,
        0x03DF, 0x03DF, 0x3BDC, 0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x30DC, 0x0020,
        0x3BDB, 0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x03DC, 0x0720, 0x0720, 0x0720, 0x0720,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC, 0x0BDB, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20,
        0x0BDF, 0x3BDF, 0x3B20, 0x03DF, 0x3BDB, 0x3BDB, 0x03DC, 0x0BDF, 0x3BDF, 0x3B20, 0x03DF, 0x3BDB,
        0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DB, 0x3BDB, 0x3BDB, 0x3BDB,
        0x3B20, 0x03DF, 0x03DF, 0x03DF, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x03DF, 0x03DF, 0x03DF, 0x0320,
        0x03DF, 0x03DF, 0x03DF, 0x3BDB, 0x3BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB,
        0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x03DC, 0x0320, 0x0320, 0x3BDB, 0x3BDB,
        0x3BDB, 0x3B20, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0000,
    },
    {  // row 2
        0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x3BDB, 0x3B20,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x3BDC, 0x03DF, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20,
        0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB,
        0x3BDF, 0x3BDF, 0x03DC, 0x0320, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDF, 0x03DC, 0x0320, 0x3BDB,
        0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x0BDB, 0x03DC, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x3BDB,
        0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x03DB, 0x0320, 0x0320, 0x0320, 0x0320, 0x3BDB, 0x3BDB, 0x3B20,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x3BDC, 0x03DF, 0x0720, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20,
        0x0B20, 0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB,
        0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20,
        0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDF, 0x03DB, 0x03DF, 0x3BDB, 0x3BDB,
        0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x3BDC, 0x03DF,
        0x0320, 0x0BDF, 0x3BDF, 0x3BDF, 0x3BDB, 0x0BDC, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x3BDB,
        0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB,
        0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB,
        0x3BDB, 0x3B20, 0x0BDC, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x3BDC, 0x03DF, 0x0320, 0x0BDF, 0x3BDF,
        0x3BDF, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x0BDC, 0x0BDC, 0x0BDB, 0x3BDF, 0x3B20, 0x03DF, 0x0320,
        0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320,
        0x0320, 0x0BDF, 0x3BDF, 0x3BDF, 0x3BDF, 0x3BDF, 0x30DF, 0x0BDF, 0x3BDF, 0x3BDF, 0x3B20, 0x0B20,
        0x0BDF, 0x3BDF, 0x3BDF, 0x3B20, 0x03DF, 0x03DF, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x0B20,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x03DF, 0x03DF, 0x03DF, 0x0720, 0x0720, 0x0720, 0x0720,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x03DB,
        0x0320, 0x0BDC, 0x0BDC, 0x0BDB, 0x3BDF, 0x3B20, 0x03DF, 0x0320, 0x0320, 0x0BDF, 0x3BDF, 0x3BDB,
        0x3BDC, 0x03DF, 0x0BDF, 0x3BDF, 0x3BDF, 0x3BDF, 0x3BDB, 0x3BDB, 0x3B20, 0x0BDF, 0x3BDF, 0x3BDF,
        0x3BDF, 0x3BDB, 0x0BDC, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x0BDC, 0x0B20, 0x0B20,
        0x0B20, 0x0BDF, 0x3BDF, 0x3BDB, 0x3BDB, 0x3B20, 0x0BDC, 0x3BDB, 0x3BDB, 0x3BDF, 0x3BDB, 0x3BDC,
        0x03DF, 0x0320, 0x0BDF, 0x3BDF, 0x3BDF, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB,
        0x03DB, 0x03DF, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0000,
    },
    {  // row 3
        0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB, 0x3BDC, 0x0BDC,
        0x0BDC, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB,
        0x3BDC, 0x0BDC, 0x0BDC, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x0B20, 0x0B20, 0x0BDF,
        0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB, 0x3BDF, 0x03DB, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB,
        0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB, 0x0BDC, 0x3BDB, 0x3BDF, 0x3B20,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x0720, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDC,
        0x0BDC, 0x0BDC, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB,
        0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB, 0x3BDC,
        0x3BDB, 0x3BDF, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x0B20, 0x0B20, 0x0B20, 0x0BDF, 0x3BDB,
        0x3BDB, 0x3BDC, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20,
        0x0BDC, 0x0BDC, 0x0BDC, 0x0BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x3BDB,
        0x3BDB, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB, 0x3BDB, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB,
        0x3BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB,
        0x3BDF, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20, 0x3BDB, 0x3BDB, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB,
        0x0BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDC, 0x0BDC, 0x0B20, 0x3BDB,
        0x3BDB, 0x3BDB, 0x03DC, 0x0320, 0x3BDB, 0x3BDB, 0x3BDB, 0x03DC, 0x0320, 0x0320, 0x0320, 0x0320,
        0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x3BDB, 0x3BDB, 0x3BDB, 0x03DC, 0x0320,
        0x3BDB, 0x3BDB, 0x3BDB, 0x03DC, 0x0320, 0x0320, 0x0BDF, 0x3BDB, 0x3BDB, 0x3BDC, 0x0B20, 0x0BDC,
        0x3BDB, 0x3BDB, 0x3BDF, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x03DC, 0x0720, 0x0720, 0x0720, 0x0720,
        0x0BDF, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20,
        0x3BDB, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDC, 0x0BDC, 0x0B20, 0x0BDF, 0x0BDB, 0x0BDC, 0x0BDC, 0x3BDB,
        0x3BDF, 0x3B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3B20, 0x0BDC, 0x0BDC, 0x0BDC,
        0x0BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x0B20,
        0x0B20, 0x0B20, 0x0B20, 0x3BDB, 0x3BDB, 0x3B20, 0x0BDF, 0x3BDB, 0x3BDB, 0x3BDC, 0x3BDB, 0x3BDF,
        0x3B20, 0x0BDF, 0x0BDB, 0x0BDC, 0x0BDC, 0x3BDB, 0x3BDF, 0x3B20, 0x3BDB, 0x3BDB, 0x3BDB, 0x3B20,
        0x03DF, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0000,
    },
    {  // row 4
        0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x0B20, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF,
        0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF,
        0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF,
        0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x0320, 0x0320,
        0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF,
        0x03DF, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320,
        0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x0720, 0x0B20, 0x03DF, 0x03DF, 0x03DF,
        0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x0320, 0x03DF,
        0x03DF, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF,
        0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320,
        0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF,
        0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320,
        0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF,
        0x03DF, 0x03DF, 0x03DF, 0x0720, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF,
        0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF,
        0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320,
        0x03DF, 0x03DF, 0x03DF, 0x0BDF, 0x3BDF, 0x3BDF, 0x3B20, 0x03DF, 0x0320, 0x0320, 0x0320, 0x0320,
        0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320,
        0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x30DC, 0x0020,
        0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x0720, 0x0720, 0x0720, 0x0720,
        0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF,
        0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF,
        0x03DF, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x0320, 0x03DF, 0x03DF,
        0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320,
        0x0320, 0x0320, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF,
        0x0320, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF, 0x03DF, 0x0320, 0x0320, 0x03DF, 0x03DF, 0x03DF,
        0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0720, 0x0000,
    },
};

// Where each of SCR_TXT2's 47 characters starts in thedraw_font, and its width.
constexpr std::array <int, 47> thedraw_start = {
    0, 5, 12, 19, 26, 33, 40, 47, 54, 61, 65, 72, 80, 87, 97, 104, 111, 118, 125, 132, 139, 146,
    153, 160, 170, 177, 184, 191, 195, 200, 205, 211, 215, 222, 227, 232, 240, 247, 252, 259,
    266, 273, 280, 287, 294, 301, 308,
};
constexpr std::array <int, 47> thedraw_width = {
    3, 7, 7, 7, 7, 7, 7, 7, 7, 4, 7, 7, 7, 10, 7, 7, 7, 7, 7, 7, 7, 7, 7, 10, 7, 7, 7, 4, 5, 5,
    6, 4, 7, 5, 5, 4, 7, 5, 7, 7, 7, 7, 7, 7, 7, 7, 6,
};

// SCR_TXT2's character of ASCII @p c: its place in thedraw_start.
[[nodiscard]] int thedraw_index(unsigned char c) {
    switch (c) {
        case ' ': return 0;
        case '!': return 31;
        case '\'': return 29;
        case '(': case ')': return c - 7;
        case ',': return 28;
        case '-': return 30;
        case '.': return 27;
        case '/': return 46;
        case ':': return 35;
        case '?': return 32;
        default: break;
    }
    if (c >= '0' && c <= '9') return c - 12;
    if (c >= 'A' && c <= 'Z') return c - 64;
    if (c >= 'a' && c <= 'z') return c - 96;
    return 0;
}

// SCROLL's font: three lines of block characters, each character some columns of them.
constexpr std::string_view oldy_upper =
        "   ▄███▄ ████▄ ▄████ ████▄ █████ █████ ▄███▄ ██ █"
        "█ ██ █████ ██ ██ ██    ██▄ ▄██ ████▄ ▄███▄ ████▄ "
        "▄███▄ ████▄ ▄████ ████▄ ██ ██ ██ ██ ██   ██ ██ ██"
        " ██ ██ █████ ▄███▄ ███  ████▄ ████▄ ██ ██ █████ ▄"
        "████ █████ ▄███▄ ▄███▄        ▄█▀ ▄█▀▄█▀ ██ ▄███▄";
constexpr std::string_view oldy_middle =
        "   ██▄██ ██▄█▀ ██    ██ ██ ██▄▄  ██▄▄  ██ ▄▄ ██▄█"
        "█ ██    ██ ██▄█▀ ██    ██▀█▀██ ██ ██ ██ ██ ██▄█▀ "
        "██ ██ ██▄█▀ ▀█▄▄     ██ ██ ██ ██ ██ ██▄█▄██ ▀█▄█▀"
        " ▀█▄██  ▄▄█▀ ██ ██  ██   ▄▄█▀  ▄▄█▀ ██▄██ ██▄▄  █"
        "█▄▄     ██ ▀█▄█▀ ▀█▄██                   ██  ▄▄█▀";
constexpr std::string_view oldy_lower =
        "   ██ ██ ██▄██ ▀█▄▄▄ ██▄█▀ ██▄▄▄ ██    ▀█▄█▀ ██ █"
        "█ ██ ▄▄▄█▀ ██ ██ ██▄▄▄ ██   ██ ██ ██ ▀█▄█▀ ██    "
        "▀█▄██ ██ ██ ▄▄▄█▀    ██ ▀█▄█▀  ▀█▀  ██▀ ▀██ ██ ██"
        " ▄▄▄█▀ ██▄▄▄ ▀█▄█▀ ▄██▄ ██▄▄▄ ▄▄▄█▀    ██ ▄▄▄█▀ ▀"
        "█▄█▀    ██ ▀█▄█▀ ▄▄▄█▀ ██ ▄█▀            ▄▄  ▄▄  ";

// Where each of ASCII 32 (' ') to 90 ('Z') starts in SCROLL's font lines, counted from 1 (0:
// the font has no such character), and its width.
constexpr std::array <int, 59> oldy_start = {
    1, 238, 231, 0, 0, 0, 0, 227, 0, 0, 0, 0, 223, 0, 220, 0, 161, 167, 172, 178,
    184, 190, 196, 202, 208, 214, 0, 0, 0, 0, 0, 241, 0, 4, 10, 16, 22, 28, 34, 40,
    46, 52, 55, 61, 67, 73, 81, 87, 93, 99, 105, 111, 117, 123, 129, 135, 143, 149, 155,
};
constexpr std::array <int, 59> oldy_width = {
    3, 3, 7, 0, 0, 0, 0, 4, 0, 0, 0, 0, 4, 0, 3, 0, 6, 5, 6, 6,
    6, 6, 6, 6, 6, 6, 0, 0, 0, 0, 0, 6, 0, 6, 6, 6, 6, 6, 6, 6,
    6, 3, 6, 6, 6, 8, 6, 6, 6, 6, 6, 6, 6, 6, 6, 8, 6, 6, 6,
};

constexpr std::string_view thedraw_text =
    "howdy world...     this is a multicolored-bigchar-proportional-'smooth'-textscroll...          of "
    "course made by bas van gaalen!     it contains an extensive number of characters: 0 1 2 3 4 5 6 7 8 "
    "9 :-) ( / ? ! , . etc...       ";
constexpr std::string_view huge_text = "Large and bright enough?   ";
constexpr std::string_view smooth_text =
    " Hardware-Smooth-Text-Scroll. Made by Bas van Gaalen and Sven van Heel...    ";
constexpr std::string_view glyph_sine_text = "Another way to scroll... :-)     ";
constexpr std::string_view oldy_text =
    "   brain made productions proudly presents...   caller maintenance v1.3...   hi to the beta and "
    "supportteam, sven van heel, mischa van schaijk and other people who know me...   now, press a key to "
    "enter the world of users...    ";

constexpr int retraces_per_second = 70;  // the VGA's text modes refresh at 70 Hz
constexpr int smooth_band_rows = 16;     // SCR_SMTH: rows of the scrolling band

text_mode_scrollers_effect::text_mode_scrollers_effect() {
    m_oldy_font = {to_cp437(oldy_upper), to_cp437(oldy_middle), to_cp437(oldy_lower)};
    start();
}

void text_mode_scrollers_effect::start() {
    const bool rows_25 = m_scroller == scroller::oldy || (m_scroller == scroller::giant_blocks && m_smooth);
    m_screen = text_mode_canvas::create(rows_25 ? text_mode::vga_80x25 : text_mode::vga_80x50);
    text_mode_canvas& screen = *m_screen;
    m_text = 0;
    m_char = 0;
    m_step = 0;
    m_steps = 0;
    m_pixel = 0;
    m_phase = 0;
    m_bitmap = {};
    m_dashes.clear();
    m_rom.clear();
    switch (m_scroller) {
        case scroller::thedraw: {
            constexpr std::string_view caption = "As you can see, not the complete screen is scrolling...";
            screen.write((text_mode_canvas::columns - static_cast <int>(caption.size())) / 2, 6, caption, 0x07);
            screen.set_cursor_visible(false);
            set_raster(m_raster);
            break;
        }
        case scroller::giant_blocks:
            m_rom = rom_font(text_mode::vga_80x25);  // both read the 8x16 font
            if (m_smooth) {
                // The band of rows 9-24 shows at the top; after scanline 256 the split shows
                // memory from address 0, where the caption is, unpanned. The CRTC shows 79
                // columns, hiding the one coming in, and its end horizontal blanking of 2 blanks
                // columns 0 and 1 -- the cursor, left at address 0, among them.
                screen.set_start_address((screen.rows() - smooth_band_rows) * text_mode_canvas::columns);
                screen.set_line_compare(smooth_band_rows * screen.glyph_height());
                screen.set_pixel_panning_mode(pixel_panning_mode::above_split);
                screen.set_columns_shown(text_mode_canvas::columns - 1);
                screen.set_end_horizontal_blanking(2);
                screen.write(3, 0, "Hey, a REAL smooth textscroll!", 0x07);
            } else {
                // SCR_HUGE copies a screen cleared to zeros over memory every retrace: the
                // cursor, left at address 0, lights black there, or green on a green block.
                screen.clear(text_cell{0, 0x00});
            }
            break;
        case scroller::glyph_sine: {
            m_rom = rom_font(text_mode::vga_80x50);
            screen.write(1, 0, "In case you don't believe it: this is textmode...", 0x0F);
            screen.set_cursor_location(50);    // right after the caption, blinking
            // Character 128 + i: a three-pixel dash on glyph row i.
            for (int i = 0; i < 8; ++i) {
                std::array <std::uint8_t, 8> rows{};
                rows[static_cast <std::size_t>(i)] = 0x07;
                screen.set_glyph(static_cast <std::uint8_t>(128 + i), rows);
            }
            for (std::size_t i = 0; i < m_sine.size(); ++i) {
                const double a = 4.0 * std::numbers::pi * static_cast <double>(i) / 255.0;
                m_sine[i] = static_cast <int>(std::lround(std::sin(a) * 75.0)) + 250;
            }
            break;
        }
        case scroller::oldy:
            screen.set_cursor_visible(false);
            for (int row = 9; row <= 13; ++row) {
                for (int column = 0; column < text_mode_canvas::columns; ++column) {
                    screen.cell(column, row) = text_cell{' ', 0x00};
                }
            }
            break;
    }
}

void text_mode_scrollers_effect::set_raster(bool on) {
    m_raster = on;
    if (m_scroller != scroller::thedraw) {
        return;
    }
    text_mode_canvas& screen = *m_screen;
    if (on) {
        // TXTSCR2: DAC entry 59 -- what light cyan, attribute colour 11, shows -- gets red k & 35
        // and blue k & 10. Its loop writes each k's blue in the horizontal retrace after a
        // scanline, so scanlines 1 to 200 show k = 200 down to 1, and the others keep k = 1.
        screen.on_horizontal_retrace([](text_mode_canvas& s, int scanline) {
            const int k = scanline >= 1 && scanline <= 200 ? 201 - scanline : 1;
            s.set_dac_color(59, neutrino::from_vga6(static_cast <std::uint8_t>(k & 35), 0,
                                                    static_cast <std::uint8_t>(k & 10)));
        });
    } else {
        screen.on_horizontal_retrace({});
        screen.set_dac_color(59, neutrino::from_vga6(21, 63, 63));
    }
}

void text_mode_scrollers_effect::update(neutrino::sim_duration dt, const neutrino::input_snapshot& in) {
    if (in.pressed(neutrino::key::space)) {
        m_scroller = static_cast <scroller>((static_cast <int>(m_scroller) + 1) % 4);
        start();
    }
    if (in.pressed(neutrino::key::r)) {
        start();
    }
    if (in.pressed(neutrino::key::c)) {
        set_raster(!m_raster);
    }
    if (in.pressed(neutrino::key::s) && m_scroller == scroller::giant_blocks) {
        m_smooth = !m_smooth;
        start();
    }
    // A long frame catches up a few retraces at most.
    m_retraces_owed = std::min(m_retraces_owed + dt.count() * retraces_per_second, 8.0);
    while (m_retraces_owed >= 1.0) {
        retrace();
        m_retraces_owed -= 1.0;
    }
}

void text_mode_scrollers_effect::render(const neutrino::rect& viewport) {
    m_screen->present(viewport);
}

void text_mode_scrollers_effect::retrace() {
    m_screen->vertical_retrace();
    switch (m_scroller) {
        case scroller::thedraw: retrace_thedraw(); break;
        case scroller::giant_blocks: m_smooth ? retrace_smooth() : retrace_huge(); break;
        case scroller::glyph_sine: retrace_glyph_sine(); break;
        case scroller::oldy: retrace_oldy(); break;
    }
}

unsigned char text_mode_scrollers_effect::next_char(std::string_view text) {
    const auto c = static_cast <unsigned char>(text[m_text]);
    m_text = (m_text + 1) % text.size();
    return c;
}

void text_mode_scrollers_effect::shift_left(int row, int cells) {
    text_cell* first = &m_screen->cell(0, row);
    std::copy(first + cells, first + text_mode_canvas::columns, first);
}

void text_mode_scrollers_effect::retrace_thedraw() {
    if (m_step == m_steps) {
        m_char = thedraw_index(next_char(thedraw_text));
        m_step = 0;
        m_steps = thedraw_width[static_cast <std::size_t>(m_char)];
    }
    // Rows 1-5 move a cell left; the character's next column comes in on the right.
    for (int line = 0; line < 5; ++line) {
        shift_left(1 + line, 1);
        const std::uint16_t word = thedraw_font[line][thedraw_start[static_cast <std::size_t>(m_char)] + m_step];
        m_screen->cell(text_mode_canvas::columns - 1, 1 + line) =
            text_cell{static_cast <std::uint8_t>(word & 0xFF), static_cast <std::uint8_t>(word >> 8)};
    }
    ++m_step;
}

void text_mode_scrollers_effect::retrace_huge() {
    // Each of the 8 font columns stays 4 retraces: a font pixel is 4x3 cells.
    if (m_step == m_steps) {
        m_char = next_char(huge_text);
        m_step = 0;
        m_steps = 8 * 4;
    }
    const int bit = 7 - m_step / 4;
    for (int row = 0; row < 48; ++row) {
        shift_left(row, 1);
    }
    for (int y = 0; y < 16; ++y) {
        const bool lit = (m_rom[static_cast <std::size_t>(m_char * 16 + y)] >> bit) & 1;
        for (int y2 = 0; y2 < 3; ++y2) {
            m_screen->cell(text_mode_canvas::columns - 1, y * 3 + y2) =
                lit ? text_cell{0xDB, 0x0A} : text_cell{' ', 0x00};
        }
    }
    ++m_step;
}

void text_mode_scrollers_effect::retrace_smooth() {
    // Three pixels a retrace; past a cell, memory moves a cell and the panning starts over.
    m_pixel += 3;
    if (m_pixel >= 8) {
        m_pixel -= 8;
        if (m_step == m_steps) {
            m_char = next_char(smooth_text);
            m_step = 0;
            m_steps = 8;
        }
        const int first_row = m_screen->rows() - smooth_band_rows;
        for (int y = 0; y < smooth_band_rows; ++y) {
            shift_left(first_row + y, 1);
            const bool lit = (m_rom[static_cast <std::size_t>(m_char * 16 + y)] << m_step) & 0x80;
            m_screen->cell(text_mode_canvas::columns - 1, first_row + y) =
                lit ? text_cell{0xDB, 0x1F} : text_cell{' ', 0x10};
        }
        ++m_step;
    }
    m_screen->set_pel_panning(m_pixel);
}

void text_mode_scrollers_effect::retrace_glyph_sine() {
    if (m_step == m_steps) {
        m_char = next_char(glyph_sine_text);
        m_step = 0;
        m_steps = 8;
    }
    // The font pixels move a column left; the character's next column comes in.
    std::copy(m_bitmap.begin() + 1, m_bitmap.end(), m_bitmap.begin());
    for (int l = 0; l < 8; ++l) {
        const std::uint8_t row = m_rom[static_cast <std::size_t>(m_char * 8 + l)];
        m_bitmap[79][static_cast <std::size_t>(l)] = ((row << m_step) & 0x80) != 0;
    }
    text_mode_canvas& screen = *m_screen;
    for (const int address : m_dashes) {
        screen.memory()[static_cast <std::size_t>(address)].character = ' ';
    }
    m_dashes.clear();
    // A font pixel at column x, row y lands on scanline sine + 8y: cell row (sine / 8 + y),
    // the dash on glyph row sine mod 8.
    for (int x = 0; x < text_mode_canvas::columns; ++x) {
        const int scanline = m_sine[static_cast <std::size_t>((m_phase + x) % 255)];
        for (int y = 0; y < 8; ++y) {
            if (m_bitmap[static_cast <std::size_t>(x)][static_cast <std::size_t>(y)]) {
                const int row = y + scanline / 8;
                screen.cell(x, row).character = static_cast <std::uint8_t>(128 + scanline % 8);
                m_dashes.push_back(row * text_mode_canvas::columns + x);
            }
        }
    }
    m_phase = (m_phase + 254) % 255;
    ++m_step;
}

void text_mode_scrollers_effect::retrace_oldy() {
    if (m_step == m_steps) {
        // Lower case is the font's upper case; a character it lacks is passed over.
        int start = 0;
        int width = 0;
        while (width == 0) {
            unsigned char c = next_char(oldy_text);
            if (c > 'Z') {
                c = static_cast <unsigned char>(c - 32);
            }
            if (c >= ' ' && c <= 'Z') {
                start = oldy_start[static_cast <std::size_t>(c - ' ')];
                width = oldy_width[static_cast <std::size_t>(c - ' ')];
            }
        }
        m_char = start;
        m_step = 0;
        m_steps = width;
    }
    // Two cells a retrace, the font column written into both: each is two cells wide.
    for (int line = 0; line < 3; ++line) {
        shift_left(10 + line, 2);
        const char c = m_oldy_font[static_cast <std::size_t>(line)][static_cast <std::size_t>(m_char - 1 + m_step)];
        const text_cell cell{static_cast <std::uint8_t>(c), 0x0B};
        m_screen->cell(text_mode_canvas::columns - 2, 10 + line) = cell;
        m_screen->cell(text_mode_canvas::columns - 1, 10 + line) = cell;
    }
    ++m_step;
}

std::string_view text_mode_scrollers_effect::math_formula() const noexcept {
    switch (m_scroller) {
        case scroller::thedraw:
            return m_raster ? "cell(79, 1+r) = font[r][start(c) + i]; DAC59(y) = (k & 35, 0, k & 10), "
                              "k = 201 - y on scanlines 1-200, else 1"
                            : "cell(79, 1+r) = font[r][start(c) + i]: a cell a retrace, width(c) retraces a character";
        case scroller::giant_blocks:
            return m_smooth ? "pel = 3t mod 8; start address = 9·80; line compare = 256; 79 columns shown; "
                              "end horizontal blanking = 2"
                            : "cell(79, 3y+j) = rom16[c][y] bit (7 - i/4) ? 219 : 32";
        case scroller::glyph_sine:
            return "s(x) = 250 + 75·sin(4π(x - t)/255); cell(x, y + s/8) = 128 + s mod 8";
        case scroller::oldy:
            return "cells(78..79, r) = line[r][start(c) + i]; shift 2 cells a retrace";
    }
    return {};
}

std::string_view text_mode_scrollers_effect::description() const noexcept {
    switch (m_scroller) {
        case scroller::thedraw:
            return m_raster ? "TXTSCR2: DAC entry 59, rewritten in each horizontal retrace of the first 200 "
                              "scanlines, paints raster bars inside the light cyan letters."
                            : "SCR_TXT2: a TheDraw multicolour font of half blocks, five rows tall, scrolled a cell a "
                              "retrace in 80x50 text mode while the caption stays.";
        case scroller::giant_blocks:
            return m_smooth ? "SCR_SMTH: pel panning moves the band pixel by pixel, a line-compare split keeps the "
                              "caption still, and the CRTC shows 79 columns to hide the one coming in and blanks "
                              "the first two."
                            : "SCR_HUGE: the 8x16 ROM font blown up to 4x3 full-block cells a pixel, 48 rows tall, "
                              "coarse scrolled a cell a retrace in 80x50.";
        case scroller::glyph_sine:
            return "SCR_TXT1: characters 128-135 redefined as dashes on glyph rows 0-7 put each font pixel on its "
                   "exact scanline: a pixel-smooth sine scroll in text mode.";
        case scroller::oldy:
            return "SCROLL: a C64-style proportional font drawn with block characters, three rows tall, each font "
                   "column two cells wide, two cells a retrace.";
    }
    return {};
}

} // namespace

namespace {
const registration card{{
    .number = 48,
    .name = "Text-Mode Scrollers",
    .original_file = "SCR_TXT2, SCR_HUGE, SCR_SMTH, SCR_TXT1 & SCROLL.PAS (1994)",
    .author = "Bas van Gaalen & Sven van Heel",
    .math_formula = "cell(79, r) = font column; pel panning, line compare, DAC per scanline",
    .description = "Five 1994 text-mode scrollers on an emulated VGA text screen: a TheDraw font with raster bars, "
                   "giant ROM-font blocks, a redefined-character sine and a C64-style font.",
    .controls_hint = "Space: Next Scroller | C: Raster Bars (TheDraw) | S: Smooth / Huge Blocks | R: Restart",
    .make_effect = []() -> std::unique_ptr<effect_base> {
        return std::make_unique<text_mode_scrollers_effect>();
    }}};
} // namespace

} // namespace demoscene
