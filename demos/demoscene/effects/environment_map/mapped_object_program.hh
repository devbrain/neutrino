#pragma once

#include "../../geometry/fixed_point_object.hh"
#include "../../raster/mapped_span_filler.hh"
#include "../../screen/screen_effect.hh"

#include <cstdint>
#include <source_location>
#include <span>
#include <vector>

namespace demoscene {

/**
 * @brief What Daniel Vollmer's TEX, TEX3 and 3D/TEX share: mode 13h, a buffer copied to the
 *        screen each pass, a depth buffer, his texture, environment map and shade table, the
 *        object their first answer chose and the pass that turns it.
 *
 * Each program asked at its start, in text mode, for an object, then two questions answered Y or
 * N; here each starts as after Return, N and N, with the torus BOINGTOR, and O takes the next
 * object, starting the program again with it as that answer would: the cube its C answer made,
 * then CUBOID, FACE, TOR4, VDOPC, X and Y, then BOINGTOR again. Each pass the buffer is cleared,
 * and the depth buffer to 127, and the angle steps on a 512th of a turn; the pass counts from 0.
 */
class mapped_object_program : public screen_effect {
protected:
    static constexpr int angles = 512;     ///< the sine table's angles a turn

    /// Made by the class at @p made_in (effect_base).
    explicit mapped_object_program(std::source_location made_in = std::source_location::current());

    /// SetMatrix(AngleX, (AngleX + AngleX) and 511, −AngleX), each program's turn by @p angle.
    [[nodiscard]] static fixed_matrix turn(int angle);

    /// The pass @p number's drawing on @p page, the object turned @p angle 512ths of a turn.
    virtual void pass(std::span <std::uint8_t> page, int angle, std::uint32_t number) = 0;
    void keys(const neutrino::input_snapshot& in) override;

    /// The program from its start again with its answers: the object loaded, the angle and the
    /// pass 0.
    void restart();
    [[nodiscard]] fixed_point_object& object() noexcept { return m_object; }
    /// The depth buffer cleared to 127.
    void clear_depth();
    /// The object's faces drawn on @p page as @p params says (mapped_span_filler::draw()).
    void draw(std::span <std::uint8_t> page, const span_fill_params& params);

private:
    void frame() final;

    std::vector <std::uint8_t> m_shades;    // PalConv
    std::vector <std::uint8_t> m_environment;
    std::vector <std::uint8_t> m_texture;
    std::vector <std::int8_t> m_depth;      // ZBuffer
    fixed_point_object m_object;
    mapped_span_filler m_spans;
    int m_number = 0;                       // the object: 0 BOINGTOR, 1 the cube, ...
    int m_angle = 0;                        // AngleX
    std::uint32_t m_pass = 0;               // Pics
};

} // namespace demoscene
