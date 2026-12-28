#include "table_plasma.hh"

#include <neutrino/video/image/palette.hh>

#include <cmath>
#include <cstddef>
#include <numbers>
#include <stdexcept>

namespace demoscene {

namespace {

// Pascal stores round(...) + 128 in a byte: what does not fit wraps.
std::array <std::uint8_t, 256> make_table(double (*f)(double)) {
    std::array <std::uint8_t, 256> table{};
    for (std::size_t x = 0; x < table.size(); ++x) {
        const double angle = 2.0 * std::numbers::pi * static_cast <double>(x) / 255.0;
        table[x] = static_cast <std::uint8_t>(std::lround(f(angle) * 128.0) + 128);
    }
    return table;
}

} // namespace

const std::array <std::uint8_t, 256> table_plasma::stab1 = make_table([](double a) { return std::sin(a); });
const std::array <std::uint8_t, 256> table_plasma::stab2 = make_table([](double a) { return std::cos(a); });

table_plasma::table_plasma(int row_scanlines)
    : m_row_scanlines(row_scanlines),
      m_rows((scanlines + row_scanlines - 1) / row_scanlines),
      m_memory(static_cast <std::size_t>(columns * m_rows), 0),
      m_canvas(neutrino::indexed_canvas::create({columns * 4, scanlines})) {
}

void table_plasma::update(neutrino::sim_duration dt, const neutrino::input_snapshot&) {
    for (int i = m_clock.advance(dt); i > 0; --i) {
        retrace();
    }
}

void table_plasma::render(const neutrino::rect& viewport) {
    WITH_PIXELS(m_canvas, px) {
        for (int line = 0; line < scanlines; ++line) {
            const std::uint8_t* cells = &m_memory[static_cast <std::size_t>(line / m_row_scanlines * columns)];
            const auto row = px.row(line);
            for (std::size_t x = 0; x < static_cast <std::size_t>(columns * 4); ++x) {
                row[x] = cells[x / 4];
            }
        }
    }
    m_canvas.present(viewport);
}

std::uint8_t& table_plasma::memory(int x, int y) {
    if (x < 0 || x >= columns || y < 0 || y >= m_rows) {
        throw std::out_of_range("table_plasma::memory: no cell there");
    }
    return m_memory[static_cast <std::size_t>(y * columns + x)];
}

void table_plasma::set_dac(int index, int r, int g, int b) {
    m_canvas.set_palette_color(index, neutrino::from_vga6(static_cast <std::uint8_t>(r),
                                                          static_cast <std::uint8_t>(g),
                                                          static_cast <std::uint8_t>(b)));
}

} // namespace demoscene
