//
// Card 8, Fire: the programs Space cycles, the burning cubes' and the fires' frames
// against their programs', the cubes' pace, and the keys of the gallery's own fire, of fire and
// of BURN.
//
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <SDL3/SDL.h>
#include <gallery/effects.hh>
#include <gallery/effect_base.hh>
#include <effects/fire/fires.hh>
#include <neutrino/input/keys.hh>
#include <neutrino/video/color.hh>

#include "../harness.hh"

using namespace demoscene::test;

namespace {

/// What 3D_FCUBE showed after each of its first 300 frames, its program built with Bas's units and
/// run in DOSBox: FNV-1a over the red, green and blue of its 320x200 pixels, row by row.
constexpr std::array <std::uint32_t, 300> fcube_frames{
    0xa2cad353, 0x5ace04c2, 0x3acdb619, 0x5a150573, 0xc3a3636f, 0xae5f4729, 0x86991f97, 0xdb9b3736,
    0xa350e98b, 0xceb47948, 0x350962d2, 0x1ad544db, 0x2434e79d, 0x922f611a, 0x4423f0af, 0x77888d45,
    0x8f79f5ad, 0x15fe4219, 0xef501a5e, 0x8f4a526c, 0xd20e1200, 0x73242edd, 0xb8c2947f, 0xccb28259,
    0x8272a07c, 0x65de178d, 0x3c639879, 0x27bc1835, 0xd182f791, 0x9f832a60, 0x9d3b6872, 0x70d6cb31,
    0xfc2e76ac, 0xa8d3f46a, 0xf285cabd, 0xc6d5c8e6, 0x8663dc8d, 0xa7a990a9, 0x153e2657, 0xce01e2d9,
    0x1ed58320, 0xda23e656, 0xc2b1406d, 0x00d052c4, 0xdb2602c9, 0x9851f64f, 0x10262c81, 0xd0851faf,
    0x0e8bd8f8, 0xc8ac4c66, 0x98b117b5, 0x0597a1fd, 0x5581dc28, 0xd28df960, 0x637aebe7, 0xc6f343d1,
    0xe64ccadb, 0x88891425, 0xfbd82aa3, 0xbf33dbd7, 0x76d8caed, 0x07ad2888, 0xd4e693b1, 0xb49bcc85,
    0x7eeb58de, 0x8aa318f4, 0xa110d5e7, 0xedeab7e9, 0xf0ae2e01, 0x8d0481cd, 0x6e509434, 0xca65f405,
    0x6df31286, 0x2c513c02, 0x09bde439, 0x0c345a5f, 0xff913b96, 0x0e5a62ec, 0x010a8806, 0x3a2eda33,
    0x15418800, 0x9483b642, 0x564a6b20, 0xaf78e656, 0x898a4193, 0xc4d3e4c3, 0x1345fb4b, 0x18df61fc,
    0x6101bab7, 0x2dc8f6e5, 0xf57c79a7, 0xfd719142, 0xadcd6d73, 0xd27e0d61, 0x2bc60789, 0x16910264,
    0xb9ccdbcb, 0x08b68987, 0x6c7687af, 0x113bffcb, 0x79831c04, 0xfd2ec58c, 0x7dd36b74, 0x6cd9dff4,
    0x609653e7, 0xd857abb3, 0x9892f7c1, 0xbc063bb2, 0x4888e430, 0xf205f569, 0x3bcf4d12, 0x0b49d25c,
    0x96317e59, 0x745efb33, 0xcc23ed0a, 0xe1f206ab, 0x7555fff0, 0xb46d2d60, 0x7b2d141d, 0x04888360,
    0x01b396c0, 0x1ec182db, 0x74804233, 0xf03a1bdd, 0x831071e6, 0xa41f2ecd, 0x2221e719, 0x972340e0,
    0x11b4e965, 0xa0ab7ecc, 0x19f323c9, 0x19c7a5a1, 0xd83dc81b, 0xcc812ed2, 0xe73ebf23, 0xfa5452cd,
    0x20eb7f2b, 0xe0a935df, 0xb93632b9, 0xff5fc783, 0x93bdf54b, 0xd3e19bc7, 0x0d03ef80, 0xf8f314c4,
    0xd96b8bd8, 0x90a977b6, 0xf1fef12f, 0x0e67f4cf, 0x3b3c226c, 0x9d224bae, 0x1544db01, 0x1c10c910,
    0x315d3029, 0x3e73aee6, 0x7b8e1b93, 0xbaa2defb, 0x2546236b, 0xa07b2d7d, 0xc32fc5f4, 0x102248a1,
    0xa43b7cef, 0x49c33fc1, 0x914722b9, 0x12f29141, 0x762bf964, 0x7c4cb255, 0x1af19294, 0x0ee5686f,
    0x84001e46, 0x9fa8d518, 0x5233dbee, 0xf759787f, 0x45cbe6e4, 0xd217c5ba, 0x3d2ecc5a, 0x0a559529,
    0x71d5c802, 0x8ab86679, 0x5ae9007b, 0x33d33f16, 0x606ed60d, 0x40292cd9, 0xce408099, 0x84e3e18c,
    0x82286417, 0x1d0ff6ba, 0xa4c33cfd, 0xa7fde26c, 0xb5c36395, 0x0b79183d, 0x4737be9f, 0xd489ab98,
    0xe2075d89, 0x24241292, 0x19bdf924, 0x7a9a3bc2, 0xae33a2ee, 0x3c96b7c1, 0x45e1d597, 0xa9ae8068,
    0x058408d2, 0x2b5137fd, 0x99995522, 0xf6158dad, 0x7a477c5f, 0xd0b19a7e, 0x53f0f949, 0xd23563a3,
    0x97643243, 0x256bcdef, 0xb5fd5428, 0xe4d0cee9, 0x923fc544, 0xecf2dad3, 0xaae73026, 0x62927c02,
    0xb75fe82c, 0x319dc4fe, 0x9f00a975, 0x4bd5e62d, 0x7d89ed17, 0xfd9d8d83, 0xc4f82904, 0x40c0f710,
    0x620fd806, 0x7868d329, 0x59429377, 0x4294714d, 0x9c796c26, 0x50560d91, 0x72d55ee7, 0x0c75b0ae,
    0x21082d6d, 0xe6630af5, 0x9d4a182d, 0x091b8ff9, 0x9b0b1524, 0xb5f22bfd, 0x3b7c10f0, 0x8a7c3973,
    0x8565d032, 0xb7a53dee, 0xa253fa47, 0x0bc10ab5, 0xc15a8216, 0xaba08996, 0x8bb9aa40, 0x96eaa5b1,
    0x46d98836, 0xefb57aa9, 0xa09aeff1, 0x6ff2cc59, 0xe70a13e2, 0xd4856d17, 0x1534a646, 0x13141a6e,
    0x019898df, 0x4122e509, 0x618502a4, 0x77390fd4, 0xec628b54, 0x4122b24e, 0x6021cc34, 0x659cb9d0,
    0xaa1242dd, 0x84ad1289, 0xdd8129d7, 0xb67ca7d6, 0x2e933f3f, 0x537b5e99, 0x50484967, 0x27dd7de8,
    0xd9c2c46f, 0x95fdfdb0, 0x70ba7b39, 0xbce71d9f, 0x6521c5e9, 0x45f9870a, 0xf69041bc, 0x9299e1d4,
    0x61ab7587, 0x0dc18244, 0x582c28d8, 0xc800f589, 0x1b234324, 0x374bef31, 0xd94104c1, 0xf5b90f16,
    0x4a624f1a, 0x82c592ac, 0xfc3bb111, 0x0b7166cd, 0xa333d478, 0xc6ebb67e, 0x5de8c621, 0x5b4693cf,
    0x1ec1aa4b, 0x459b25ca, 0x3ba2bbe0, 0xf106d6b4,
};

/// The frame of @p frames that @p shot shows, counted from 1; none of them.
std::optional <int> frame_shown(std::span <const std::uint32_t> frames, const std::vector <neutrino::color>& shot) {
    const auto at = std::ranges::find(frames, fnv1a(shot));
    if (at == frames.end()) {
        return std::nullopt;
    }
    return static_cast <int>(at - frames.begin()) + 1;
}

/// What firecube.cpp showed after each of its first 300 frames, its program built with the RETRO
/// library and run with rand() from seed 1, the first frame told 0 s and the others 1/60 s:
/// FNV-1a over the red, green and blue of its 320x240 pixels, row by row.
constexpr std::array <std::uint32_t, 300> burning_wireframe_frames{
    0x97bc59ad, 0x2899cf61, 0xa8379405, 0x7f9a24fd, 0x3a5c5585, 0x14d131c9, 0xb8f75ddd, 0xcb9af58d,
    0xccc0bbd5, 0x5b2b17fd, 0x3bb68a61, 0xba2a7aad, 0x76f2365d, 0x53e7daed, 0x1c0864e5, 0x8f64bc61,
    0xc610c36d, 0x132fff6d, 0xdb9b014d, 0x5330a741, 0x5fd98961, 0xbfdee3bd, 0xf9d3eb19, 0xe658b089,
    0x5f98d751, 0x7ddae981, 0xa6e7d705, 0xfdfc98f5, 0x5c7b6fb9, 0x3194cb81, 0x8dc78315, 0x39d899a5,
    0xd74855b9, 0x91f9c351, 0xc44f33ad, 0x28d5dbb9, 0x4a9a3771, 0x1870d41d, 0x4ade7da5, 0xe76caffd,
    0x57f9c3f9, 0x6e9d513d, 0x5dfa7255, 0x6c3b9141, 0x211887ed, 0xbbaf9ae5, 0x572c49cd, 0x5ce6fd6d,
    0xaa745421, 0x0a4bce69, 0x2f370f39, 0x8f9dc1a1, 0x4bab5e3d, 0x38d1c655, 0x999e4f79, 0xd8b2225d,
    0x9504fa09, 0xce5ddc59, 0x73619891, 0xec6a7cdd, 0x8671c099, 0xbbe0e9c1, 0xffd481a1, 0xbd633365,
    0xdd3e56c1, 0xf8357361, 0x37694595, 0xb81522cd, 0xb07fa415, 0xb019c839, 0xf2e77b31, 0xca451989,
    0x7f4250b1, 0xfdfca571, 0xd8599bb1, 0xe1125c59, 0x0a0604f1, 0xe8499e91, 0xdfdafe51, 0xb6468065,
    0x0f6d6aad, 0xc8311fc5, 0xb91a2e89, 0x859c30d9, 0xa67172dd, 0x243c7d7d, 0xed7de7e5, 0x2893fbf5,
    0x6ed4c101, 0x6e55ae29, 0x5ce5a421, 0xe2e5e881, 0xb93f3f59, 0xe0cace1d, 0x1b68b2d5, 0x5e7dc76d,
    0x757afc49, 0x468be04d, 0xb48db5f1, 0x190426b5, 0xe864bf09, 0x07b726ed, 0x9b9cb325, 0xdb51fc39,
    0xc8f8fa35, 0xdf04bc6d, 0xea72bac5, 0x69d54379, 0x75bac831, 0xe4e3b579, 0x74c000a5, 0x5febea8d,
    0xb8661a71, 0xf106ed91, 0x6a124e95, 0x73a58d0d, 0x08682891, 0x79f6161d, 0x81c20dc9, 0x2e2521b9,
    0x7d5983c5, 0xf73ff54d, 0xb90d8815, 0x1323c761, 0x3c1766c5, 0x4a066291, 0x58b1092d, 0x43ac1e3d,
    0x912a266d, 0x26fdbf6d, 0x9e902b99, 0xb561c4a9, 0x22d259ad, 0x4b3c54c5, 0x389526d5, 0x41ee8f6d,
    0x4a0fa619, 0xea8f6ebd, 0x79b7e52d, 0x5a1b5631, 0xb8240889, 0x589fa53d, 0xc427319d, 0xbcf84431,
    0x6e71db51, 0x217eb099, 0xd8f2dfd9, 0x1fd48095, 0xe514ea9d, 0x113e9255, 0xeef900c5, 0xa262286d,
    0xc94db379, 0x2533be81, 0xd23f524d, 0x0542e9e1, 0xc4c2bf71, 0x48b7e075, 0xd28ed819, 0xe409ed65,
    0xebd66cad, 0x6a9ea9e9, 0xb4c34195, 0x0cda5cdd, 0xe39055e9, 0x0c113e25, 0x8e2b76fd, 0x6a9d1f51,
    0x2d472ee5, 0xf38977a5, 0xbfede68d, 0x3184941d, 0x9d7e2f8d, 0x93723d15, 0x2c665351, 0xcdb4e449,
    0x2fe8d125, 0xd80f60f1, 0x574d5e95, 0xf3080d91, 0x2c1bc4ed, 0xd8b2c899, 0x0f32d065, 0x37f639b9,
    0x2f325db5, 0xc90d4a35, 0x77698865, 0xbefcaf29, 0x03936639, 0xb498bfd5, 0xef231ffd, 0x10cb7ffd,
    0x0fc84c01, 0x0142c055, 0xac4d8829, 0x031fa585, 0x48edf199, 0x5ddc7d55, 0x5bd974b9, 0x8236b109,
    0x7127b109, 0x7ca4e359, 0xe54b5509, 0x40e7ec45, 0x92441ba1, 0x9c4bf799, 0x4e2c4389, 0x315a1271,
    0xf102b245, 0x770dce9d, 0xa4f4c4c1, 0x05055f5d, 0xebbf62bd, 0xb98c593d, 0xdb0070c9, 0x61697c71,
    0xdb4ef629, 0x6c1dd5ed, 0x1c8d2e6d, 0xb63c5fd5, 0x8eb4284d, 0x2666fb3d, 0x8b8d3205, 0x36f243dd,
    0xb8ba1575, 0xd8a788d5, 0x31b80fd9, 0xacfd4fa5, 0xb1fbba99, 0xd9083d59, 0x076c8419, 0x56fc3891,
    0x43cf1649, 0xe8336be5, 0x6675a1f1, 0x09bc76f9, 0xf69fb8ad, 0xdbd1fec9, 0xfc531af1, 0x3c88f1b5,
    0x53437ead, 0x186d0a65, 0x45b37829, 0xff5489f1, 0x23c1645d, 0xeb50bf51, 0x23aaedfd, 0x99a457cd,
    0x1d8587f9, 0x1e89df2d, 0x02a9660d, 0xa319869d, 0xb00bfd65, 0x08f74c91, 0x2d420bd9, 0x88f2c06d,
    0xcb02174d, 0x78d69161, 0xc1e0290d, 0x9e44d38d, 0xa2cceb81, 0x863f0d45, 0x16577aa5, 0x1f1155cd,
    0x1e3e8609, 0x58f0f2d9, 0xbff91d2d, 0xf19356c9, 0x5f7260a9, 0x8e6b04ed, 0x9b3c40e9, 0x0e15b795,
    0x8d451979, 0x736336ed, 0x59e793bd, 0x189a5d81, 0x5f15f3d1, 0x4480f16d, 0x6e597ee1, 0x650547d9,
    0x90a63415, 0xe8e4d9bd, 0x4bdf3449, 0x1dc3696d, 0xd84fbc75, 0x599551c9, 0xa47d1fad, 0xca33a1dd,
    0x68fd7c35, 0x768e6e11, 0xaa1937c1, 0xedc633b1, 0x3ee17a81, 0xf7a376cd, 0x60571b09, 0x414e7bd5,
    0x70a1ac69, 0xcd6d069d, 0x9c0bc5a5, 0xe772c599,
};

} // namespace

TEST_SUITE("demoscene::effects::fire") {
    TEST_CASE("Space cycles the card's seven fires, 3D_FCUBE to the gallery's own, each with its texts") {
        launcher_run run({});                   // the canvas needs the application
        const demoscene::effect_info* card = find_card(8);
        REQUIRE(card != nullptr);
        CHECK(card->author == "Bas van Gaalen, Johan Gardhage, Pierre-Jean Turpeau, Frank Jan Sorensen, Joachim "
                              "Fenkes & Stefan Goehler");
        CHECK(check_variants(8, {"3D_FCUBE:", "firecube.cpp:", "firelogo.cpp:", "fire.cpp:", "fire:", "BURN:",
                                 "The gallery's own"}) == variants_shown{.formulas = 7, .files = 7});
    }

    TEST_CASE("3D_FCUBE draws what its program drew, frame for frame") {
        launcher_run run({"8"});
        REQUIRE(run.shown() == 8);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        // At most 5 steps of 1/120 s a frame at 70 frames a second: 62 frames are at most 181 of
        // the program's, and 92 at most 269, inside the 300 the table holds
        run.frames(60);
        const std::optional <int> first = frame_shown(fcube_frames, window_shot({320, 200}));
        run.frames(30);
        const std::optional <int> later = frame_shown(fcube_frames, window_shot({320, 200}));
        REQUIRE(first.has_value());
        REQUIRE(later.has_value());
        CAPTURE(*first);
        // Each frame runs at least 1/60 s: 70 a second are at least 70 in the 61 since the card came
        CHECK(*first >= 70);
        CHECK(*later > *first);
    }

    TEST_CASE("firecube.cpp draws what its program drew, frame for frame") {
        launcher_run run({"8"});
        REQUIRE(run.shown() == 8);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        run.press(SDL_SCANCODE_SPACE);
        // At most 5 steps of 1/120 s a frame at 60 frames a second: 92 frames are at most 230 of the
        // program's, inside the 300 the table holds
        run.frames(60);
        const std::optional <int> first = frame_shown(burning_wireframe_frames, window_shot({320, 240}, fit::aspect));
        run.frames(30);
        const std::optional <int> later = frame_shown(burning_wireframe_frames, window_shot({320, 240}, fit::aspect));
        REQUIRE(first.has_value());
        REQUIRE(later.has_value());
        CAPTURE(*first);
        CHECK(*first >= 59);                    // 60 a second in the 61 frames since Space
        CHECK(*later > *first);
    }

    TEST_CASE("3D_FCUBE draws a frame a retrace, 70 a second, and firecube.cpp 60, each its program's frame") {
        launcher_run run({});                   // the renderer needs the application
        const std::unique_ptr <demoscene::effect_base> fcube = demoscene::make_fired_cube();
        const std::unique_ptr <demoscene::effect_base> burning_wireframe = demoscene::make_burning_wireframe();
        for (const int second : {1, 2}) {
            CAPTURE(second);
            tick_second(*fcube);
            tick_second(*burning_wireframe);
            CHECK(fnv1a(drawn(run, *fcube, {320, 200})) == fcube_frames[static_cast <std::size_t>(70 * second - 1)]);
            CHECK(fnv1a(drawn(run, *burning_wireframe, {320, 240})) ==
                  burning_wireframe_frames[static_cast <std::size_t>(60 * second - 1)]);
        }
    }

    TEST_CASE("B, not Space, bursts the gallery's own fire: Space is the card's") {
        launcher_run run({"8"});
        REQUIRE(run.shown() == 8);
        run.press(SDL_SCANCODE_F1);             // the HUD hides
        for (int i = 0; i < 6; ++i) {
            run.press(SDL_SCANCODE_SPACE);      // on to the gallery's own
        }
        // The floor's sparks leave about a fifth of the bottom two rows black; a burst fills them
        const auto black_at_floor = [] {
            const std::vector <neutrino::color> shot = window_shot({320, 200});
            return static_cast <std::size_t>(std::count_if(shot.begin() + 198 * 320, shot.end(),
                                                           [](const neutrino::color& c) {
                                                               return c.r + c.g + c.b < 30;
                                                           }));
        };
        run.frames(30);
        const std::size_t steady = black_at_floor();
        run.press(SDL_SCANCODE_B);
        run.frames(5);
        const std::size_t burst = black_at_floor();
        CAPTURE(steady);
        CHECK(steady > 40);
        CHECK(burst == 0);
        CHECK(run.shown() == 8);
    }

    TEST_CASE("firelogo.cpp, fire.cpp and fire draw what their programs drew; A changes fire's") {
        launcher_run run({});
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(8, 2);  // firelogo.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0x5c740855}, {300, 0xf7afc4c3}, {599, 0x3b2f59de}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(8, 3);  // fire.cpp
            check_frames(run, *effect, 60, {320, 240}, {}, {{1, 0xb16eb56d}, {300, 0xffb6b261}, {599, 0xf774611f}});
        }
        {
            const std::unique_ptr <demoscene::effect_base> effect = make_variant(8, 4);  // fire
            check_frames(run, *effect, 70, {320, 200}, {{700, neutrino::key::a}},
                         {{350, 0x9ab133a4}, {1399, 0xba9453d4}});
        }
    }

    TEST_CASE("BURN draws what its program drew, its keys pressed as the reference run pressed them") {
        // A match on M, water, intensity up twice, burnability 9, intensity down, the fire
        // cleared, a match and burnability 1; compared over all of the reference run's 1480
        // passes, the port matched every one
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(8, 5);
        check_frames(run, *effect, 70, {320, 200},
                     {{200, neutrino::key::m}, {500, neutrino::key::w}, {600, neutrino::key::equals},
                      {620, neutrino::key::kp_plus}, {680, neutrino::key::num_9}, {880, neutrino::key::minus},
                      {980, neutrino::key::c}, {1030, neutrino::key::m}, {1080, neutrino::key::num_1}},
                     {{150, 0xedc42592}, {450, 0x726a47c1}, {650, 0xa52d679e}, {990, 0x9e462578},
                      {1060, 0xb98684fc}, {1479, 0x6acf31e8}});
    }

    TEST_CASE("BURN's matches burn up to its edges, and its intensity stops at 4 and at -2") {
        // A match every 8 passes, some by the edges, then + past 4 and - past -2; compared over
        // all of the reference run's 780 passes, the port matched every one
        launcher_run run({});
        const std::unique_ptr <demoscene::effect_base> effect = make_variant(8, 5);
        std::vector <frame_key> keys;
        for (int frame = 80; frame <= 480; frame += 8) {
            keys.push_back({frame, neutrino::key::m});
        }
        for (int frame = 500; frame <= 530; frame += 10) {
            keys.push_back({frame, neutrino::key::equals});
        }
        for (int frame = 580; frame <= 660; frame += 10) {
            keys.push_back({frame, neutrino::key::minus});
        }
        check_frames(run, *effect, 70, {320, 200}, keys,
                     {{110, 0xed4671d3}, {300, 0xf02980f2}, {470, 0x847bcc17}, {545, 0x1db558bf}, {640, 0x52691c7a},
                      {779, 0x982e5935}});
    }
}
