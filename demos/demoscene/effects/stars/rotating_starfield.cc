#include "stars.hh"
#include "../../bas_program.hh"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <span>

namespace demoscene {

namespace {

// ROT2.PAS's SinTab: 128·sin(2πi/256), rounded
constexpr std::array <int, 256> sin_tab{
    0, 3, 6, 9, 13, 16, 19, 22, 25, 28, 31, 34, 37, 40, 43, 46, 49, 52, 55, 58, 60, 63, 66, 68,
    71, 74, 76, 79, 81, 84, 86, 88, 91, 93, 95, 97, 99, 101, 103, 105, 106, 108, 110, 111,
    113, 114, 116, 117, 118, 119, 121, 122, 122, 123, 124, 125, 126, 126, 127, 127, 127,
    128, 128, 128, 128, 128, 128, 128, 127, 127, 127, 126, 126, 125, 124, 123, 122, 122,
    121, 119, 118, 117, 116, 114, 113, 111, 110, 108, 106, 105, 103, 101, 99, 97, 95, 93,
    91, 88, 86, 84, 81, 79, 76, 74, 71, 68, 66, 63, 60, 58, 55, 52, 49, 46, 43, 40, 37, 34, 31,
    28, 25, 22, 19, 16, 13, 9, 6, 3, 0, -3, -6, -9, -13, -16, -19, -22, -25, -28, -31, -34,
    -37, -40, -43, -46, -49, -52, -55, -58, -60, -63, -66, -68, -71, -74, -76, -79, -81,
    -84, -86, -88, -91, -93, -95, -97, -99, -101, -103, -105, -106, -108, -110, -111,
    -113, -114, -116, -117, -118, -119, -121, -122, -122, -123, -124, -125, -126,
    -126, -127, -127, -127, -128, -128, -128, -128, -128, -128, -128, -127, -127,
    -127, -126, -126, -125, -124, -123, -122, -122, -121, -119, -118, -117, -116,
    -114, -113, -111, -110, -108, -106, -105, -103, -101, -99, -97, -95, -93, -91,
    -88, -86, -84, -81, -79, -76, -74, -71, -68, -66, -63, -60, -58, -55, -52, -49,
    -46, -43, -40, -37, -34, -31, -28, -25, -22, -19, -16, -13, -9, -6, -3};

/**
 * @brief ROT2 by Bas van Gaalen: 101 stars streaming through a box towards the viewer, the box
 *        turning about all three axes a step of 256 a retrace, each star in a cyan as bright as
 *        it is near.
 *
 * The program's own sines: the cosine is the table 192 on, modulo 255, as it has it. Each star
 * is put out where it was and drawn where it is, one after another. A star's screen position is
 * a word, so one off the left or the top wraps and is not drawn; its colour is its depth shifted
 * as an unsigned word, kept to a byte. The program ran until a key; one that ends starts again.
 */
class rotating_starfield final : public bas_program {
public:
    [[nodiscard]] std::string_view math_formula() const noexcept override {
        return "x' = 160 + 250·x / (250 - z), z ← z + 2 (to -125 past 125), (x, y, z) turned by φ++ about x, y and z";
    }
    [[nodiscard]] std::string_view description() const noexcept override {
        return "ROT2: a starfield streaming at the viewer while the box it fills turns about all three axes.";
    }

private:
    struct point {
        int x = 0, y = 0, z = 0;
    };

    static constexpr int points = 100;              // NofPoints: the stars are 0 to 100
    static constexpr int speed = 2;
    static constexpr int zc = 250;

    retrace_task run() override;
};

retrace_task rotating_starfield::run() {
    setvideo();
    // Init
    randomize();
    std::array <point, points + 1> star{};
    for (point& p : star) {
        p.x = random(250) - 125;
        p.y = random(250) - 125;
        p.z = random(250) - 125;
    }
    for (int i = 0; i <= 63; ++i) {
        setrgb(static_cast <std::uint8_t>(i), 0, i, i);
    }
    // DoRotation
    const auto sinus = [](std::uint8_t idx) { return sin_tab[idx]; };
    const auto cosin = [](std::uint8_t idx) { return sin_tab[static_cast <std::size_t>((idx + 192) % 255)]; };
    // where the stars were drawn: words, as the program's arrays are, 0 before the first
    std::array <std::uint16_t, points + 1> xp{};
    std::array <std::uint16_t, points + 1> yp{};
    std::uint8_t phi_x = 0;
    std::uint8_t phi_y = 0;
    std::uint8_t phi_z = 0;
    const std::span <std::uint8_t> pixels = screen().pixels();
    do {
        co_await vretrace();
        for (std::size_t i = 0; i < star.size(); ++i) {
            if (yp[i] < 200 && xp[i] < 320) {
                pixels[static_cast <std::size_t>(yp[i] * 320 + xp[i])] = 0;
            }
            point& p = star[i];
            const int x1 = (cosin(phi_y) * p.x - sinus(phi_y) * p.z) / 128;
            const int y1 = (cosin(phi_z) * p.y - sinus(phi_z) * x1) / 128;
            const int z1 = (cosin(phi_y) * p.z + sinus(phi_y) * p.x) / 128;
            const int x = (cosin(phi_z) * x1 + sinus(phi_z) * p.y) / 128;
            const int y = (cosin(phi_x) * y1 + sinus(phi_x) * z1) / 128;
            const int z = (cosin(phi_x) * z1 - sinus(phi_x) * y1) / 128;
            // longint divisions, the words keeping their low 16 bits
            xp[i] = static_cast <std::uint16_t>(160 + (0 * z - x * zc) / (z - zc));
            yp[i] = static_cast <std::uint16_t>(100 + (0 * z - y * zc) / (z - zc));
            if (yp[i] < 200 && xp[i] < 320) {
                pixels[static_cast <std::size_t>(yp[i] * 320 + xp[i])] =
                    static_cast <std::uint8_t>((static_cast <std::uint16_t>(z) >> 3) + 30);
            }
            p.z += speed;
            if (p.z > 125) {
                p.z = -125;
            }
        }
        ++phi_x;
        ++phi_y;
        ++phi_z;
    } while (!keypressed());
}

} // namespace

std::unique_ptr <effect_base> make_rotating_starfield() {
    return std::make_unique <rotating_starfield>();
}

} // namespace demoscene
