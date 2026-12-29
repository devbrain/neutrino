//
// The RETRO library's PCX loader.
//
#include <doctest/doctest.h>

#include <cstdint>
#include <stdexcept>
#include <vector>

#include <assets/retro_image.hh>

TEST_SUITE("demoscene::lib::retro_image") {
    TEST_CASE("RETRO's PCX loader reads the pixels right after the header and the palette from the file's end") {
        // a 3x2 picture, its window from (2, 5) to (4, 6): a run of three 5s, a 7, a run of one
        // 200 and a 9, then a palette whose first colour is 63, 1, 200
        std::vector <std::uint8_t> file(128, 0);
        file[0] = 10;
        file[4] = 2;
        file[6] = 5;
        file[8] = 4;
        file[10] = 6;
        for (const std::uint8_t b : {0xC3, 0x05, 0x07, 0xC1, 0xC8, 0x09}) {
            file.push_back(b);
        }
        std::vector <std::uint8_t> palette(768, 0);
        palette[0] = 63;
        palette[1] = 1;
        palette[2] = 200;
        palette[767] = 17;
        file.push_back(12);
        file.insert(file.end(), palette.begin(), palette.end());
        const demoscene::retro_image image = demoscene::load_retro_image(file);
        CHECK(image.width == 3);
        CHECK(image.height == 2);
        CHECK(image.data == std::vector <std::uint8_t>{5, 5, 5, 7, 200, 9});
        CHECK(image.palette[0].r == 63);
        CHECK(image.palette[0].g == 1);
        CHECK(image.palette[0].b == 200);
        CHECK(image.palette[255].b == 17);

        // not a PCX, a window of no pixels, a run past the picture, pixels cut short, a file
        // shorter than a palette
        std::vector <std::uint8_t> bad = file;
        bad[0] = 11;
        CHECK_THROWS_AS((void) demoscene::load_retro_image(bad), std::runtime_error);
        bad = file;
        bad[8] = 1;
        CHECK_THROWS_AS((void) demoscene::load_retro_image(bad), std::runtime_error);
        bad = file;
        bad[131] = 0xC3;                    // a run one past the picture's end
        CHECK_THROWS_AS((void) demoscene::load_retro_image(bad), std::runtime_error);
        bad[131] = 0xC2;                    // a run to its end: the 9 after it is not read
        CHECK(demoscene::load_retro_image(bad).data == std::vector <std::uint8_t>{5, 5, 5, 7, 200, 200});
        CHECK_THROWS_AS((void) demoscene::load_retro_image(std::span(file).first(132)), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::load_retro_image(std::span(file).first(127)), std::runtime_error);
        CHECK_THROWS_AS((void) demoscene::load_retro_image(std::span(file).first(134)), std::runtime_error);
        bad = file;
        bad[131] = 0xC0;                    // a run of none takes its value and adds nothing
        bad.insert(bad.begin() + 133, std::uint8_t{6});
        CHECK(demoscene::load_retro_image(bad).data == std::vector <std::uint8_t>{5, 5, 5, 7, 6, 9});
    }
}
