//
// Card 57, Mask: its frames against maskdemo's, in each of its modes and as its keys turn it.
//
#include <doctest/doctest.h>

#include <memory>
#include <vector>

#include <effects/effect_base.hh>
#include <neutrino/input/keys.hh>

#include "../harness.hh"

using namespace demoscene::test;

TEST_SUITE("demoscene::effects::mask") {
    // The hashes are of maskdemo's frames, built with Gardhage's RETRO library on a fixed clock
    // of 60 Hz, its keys pressed at the same frames: its help off, flat, Gouraud and Phong
    // shaded texture mapping, the bump map on and off, the metal and Phong environment maps,
    // dots, wireframe, texture mapping again, its rotation off, each turn key held 10 frames,
    // its help on and Gouraud again.
    TEST_CASE("maskdemo draws what its program drew, in each of its modes and as its keys turn it") {
        using neutrino::key;
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_card(57);
        REQUIRE(effect != nullptr);
        std::vector <frame_key> keys{
            {200, key::h}, {300, key::num_1}, {450, key::num_2}, {600, key::num_3}, {750, key::b}, {900, key::m},
            {1000, key::b}, {1100, key::p}, {1200, key::o}, {1250, key::b}, {1300, key::d}, {1400, key::w},
            {1500, key::t}, {1550, key::r}};
        int from = 1560;
        for (const key held : {key::i, key::k, key::x, key::z, key::j, key::l, key::comma, key::period}) {
            for (int n = 0; n < 10; ++n) {
                keys.push_back({from + n, held});
            }
            from += 15;
        }
        keys.insert(keys.end(), {{1700, key::h}, {1720, key::r}, {1750, key::num_2}});
        // the distance keys, held while it turns, leave it turning
        for (int n = 0; n < 10; ++n) {
            keys.push_back({1760 + n, key::period});
        }
        for (int n = 0; n < 5; ++n) {
            keys.push_back({1775 + n, key::comma});
        }
        check_frames(run, *effect, 60, {320, 240}, keys,
                     {{1, 0xca527911}, {199, 0x7c5cfecd}, {250, 0xf462d381}, {400, 0x2cbf266d}, {550, 0xd5e42511},
                      {700, 0x835079b9}, {850, 0xee428d2d}, {950, 0xec5d6bc9}, {1050, 0x6dbe3265},
                      {1150, 0x05f6288d}, {1240, 0x60771c45}, {1290, 0x0fb752b1}, {1350, 0x7cbaf3c5},
                      {1450, 0x96b138dd}, {1520, 0x0ea24339}, {1569, 0x2ef752f9}, {1599, 0x87c50b7d},
                      {1629, 0x1a612059}, {1659, 0x2313f1f9}, {1680, 0xb145f5d5}, {1710, 0x7f7b3a8d},
                      {1740, 0x211c9eb9}, {1765, 0xc1f874d1}, {1772, 0x7b4a1a31}, {1779, 0x18d4f7f1},
                      {1799, 0x1a0957c9}});
    }
}
