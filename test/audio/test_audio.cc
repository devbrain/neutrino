#include <doctest/doctest.h>
#include <neutrino/audio/audio.hh>
#include <neutrino/audio/sound_effect.hh>
#include <neutrino/audio/music_stream.hh>
#include <neutrino/audio/pc_speaker.hh>

#include "test_application.hh"
#include "audio/pc_speaker_access.hh"

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <cstdint>
#include <sstream>
#include <string>
#include <thread>

// Minimal valid WAV: 8000 Hz, mono, 16-bit PCM, @p samples of silence (200: 25 ms).
static std::string make_test_wav(std::uint32_t samples = 200) {
    std::string s;
    auto u32 = [&s](std::uint32_t v) {
        for (int i = 0; i < 4; i++) s.push_back(static_cast<char>((v >> (8 * i)) & 0xff));
    };
    auto u16 = [&s](std::uint16_t v) {
        for (int i = 0; i < 2; i++) s.push_back(static_cast<char>((v >> (8 * i)) & 0xff));
    };
    const std::uint32_t sample_rate = 8000;
    const std::uint16_t channels = 1;
    const std::uint16_t bits = 16;
    const std::uint32_t data_size = samples * channels * bits / 8;

    s += "RIFF"; u32(36 + data_size); s += "WAVE";
    s += "fmt "; u32(16); u16(1); u16(channels); u32(sample_rate);
    u32(sample_rate * channels * bits / 8); u16(channels * bits / 8); u16(bits);
    s += "data"; u32(data_size); s.append(data_size, '\0');
    return s;
}

TEST_SUITE("neutrino::audio") {
    // register_decoder appends unconditionally and the registry has no unregister, so a codec
    // registered from a per-level path piles up one duplicate per level. register_decoder_once
    // is the de-duplicating form; its whole contract is that the second call does nothing.
    TEST_CASE("register_decoder_once registers once per id and no-ops thereafter") {
        neutrino::test::test_application test_app("Codec registration test");
        REQUIRE(neutrino::audio_active());

        // accept never claims a stream, so the factory is never invoked -- an empty one is
        // enough, and keeps musac::decoder out of this TU (only a codec implementation has
        // business including it).
        const auto accept = [](musac::io_stream*) { return false; };
        const std::function<std::unique_ptr<musac::decoder>()> factory;

        CHECK(neutrino::register_decoder_once("test.codec.a", accept, factory));
        CHECK_FALSE(neutrino::register_decoder_once("test.codec.a", accept, factory));
        CHECK_FALSE(neutrino::register_decoder_once("test.codec.a", accept, factory));

        SUBCASE("a different id is a different codec") {
            CHECK(neutrino::register_decoder_once("test.codec.b", accept, factory));
            CHECK_FALSE(neutrino::register_decoder_once("test.codec.b", accept, factory));
        }

        SUBCASE("an empty id is rejected rather than silently sharing one slot") {
            CHECK_THROWS((void) neutrino::register_decoder_once("", accept, factory));
        }
    }

    TEST_CASE("audio lifecycle and speaker creation") {
        neutrino::test::test_application test_app("Audio test scaffolding");

        CHECK(neutrino::audio_active());

        // Volume controls
        neutrino::set_master_volume(0.8f);
        CHECK(neutrino::get_master_volume() == 0.8f);

        neutrino::set_sfx_volume(0.5f);
        CHECK(neutrino::get_sfx_volume() == 0.5f);

        neutrino::set_music_volume(0.7f);
        CHECK(neutrino::get_music_volume() == 0.7f);

        // Out-of-range volumes are clamped to [0, 1].
        neutrino::set_master_volume(-0.5f);
        CHECK(neutrino::get_master_volume() == 0.0f);
        neutrino::set_master_volume(1.5f);
        CHECK(neutrino::get_master_volume() == 1.0f);

        neutrino::set_sfx_volume(-0.5f);
        CHECK(neutrino::get_sfx_volume() == 0.0f);
        neutrino::set_sfx_volume(1.5f);
        CHECK(neutrino::get_sfx_volume() == 1.0f);

        neutrino::set_music_volume(-0.5f);
        CHECK(neutrino::get_music_volume() == 0.0f);
        neutrino::set_music_volume(1.5f);
        CHECK(neutrino::get_music_volume() == 1.0f);

        // PC Speaker Stream
        auto speaker = neutrino::create_pc_speaker();
        CHECK(speaker.is_queue_empty());

        speaker.beep(1200.0f);
        CHECK(speaker.queue_size() == 1);
        CHECK_FALSE(speaker.is_queue_empty());

        speaker.clear_queue();
        CHECK(speaker.is_queue_empty());

        // Test MML parsing
        bool ok = speaker.play_mml("T120 O4 L8 C D E F G A B >C");
        CHECK(ok);
        CHECK_FALSE(speaker.is_queue_empty());

        // Music slot is empty by default
        CHECK_FALSE(neutrino::is_music_playing());

        // ------------------------------------------------------------
        // istream-based loading. The stream is consumed during the call
        // and can go out of scope afterwards.
        // ------------------------------------------------------------
        const auto wav = make_test_wav();

        {
            std::istringstream in(wav);
            auto sfx = neutrino::load_sfx(in);
            CHECK_FALSE(sfx.is_playing());
            sfx.play();
            CHECK(sfx.is_playing());
            sfx.stop();
            CHECK_FALSE(sfx.is_playing());
        }

        {
            std::istringstream in(wav);
            auto music = neutrino::load_music(in);
            CHECK_FALSE(music.is_playing());
            music.play(/*loop=*/true);
            CHECK(music.is_playing());
            music.stop();
        }

        {
            std::istringstream in(wav);
            neutrino::play_music(in, /*loop=*/true);
            CHECK(neutrino::is_music_playing());
            neutrino::stop_music();
            CHECK_FALSE(neutrino::is_music_playing());
        }
    }

    // Finish callbacks are relayed off the audio thread and fired on the main thread by
    // sound_system::dispatch_callbacks (driven here via test_application::iterate, which runs
    // one on_update). The dummy audio driver advances the ~25 ms silent clip in real time.
    TEST_CASE("audio finish callbacks dispatch on the main thread") {
        neutrino::test::test_application test_app("Audio callback test");
        REQUIRE(neutrino::audio_active());

        const auto wav = make_test_wav();

        // Pump frames until pred() holds or we time out (~2 s).
        auto pump_until = [&](auto pred) {
            for (int i = 0; i < 400 && !pred(); ++i) {
                test_app.iterate();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return pred();
        };

        SUBCASE("music slot: on_music_finished") {
            int finished = 0;
            neutrino::on_music_finished([&] { ++finished; });
            {
                std::istringstream in(wav);
                neutrino::play_music(in, /*loop=*/false);
            }
            CHECK(pump_until([&] { return finished > 0; }));
            CHECK(finished == 1);
            neutrino::on_music_finished({});
        }

        SUBCASE("music_stream::on_finished") {
            int finished = 0;
            std::istringstream in(wav);
            auto music = neutrino::load_music(in);
            music.on_finished([&] { ++finished; });
            music.play(/*loop=*/false);
            CHECK(pump_until([&] { return finished > 0; }));
            CHECK(finished == 1);
        }

        SUBCASE("sound_effect::on_finished") {
            int finished = 0;
            std::istringstream in(wav);
            auto sfx = neutrino::load_sfx(in);
            sfx.on_finished([&] { ++finished; });
            sfx.play();
            CHECK(pump_until([&] { return finished > 0; }));
            CHECK(finished >= 1);
        }
    }

    // A callback may change anything on the main thread, the audio owners included: it may
    // replace callbacks, destroy its own owner or another, and create owners, which changes the
    // registries the dispatch walks.
    TEST_CASE("a finish callback may replace callbacks, and destroy and create owners") {
        neutrino::test::test_application test_app("Audio callback changes test");
        REQUIRE(neutrino::audio_active());

        const auto wav = make_test_wav();
        auto pump_until = [&](auto pred) {
            for (int i = 0; i < 400 && !pred(); ++i) {
                test_app.iterate();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return pred();
        };
        auto pump = [&](int frames) {
            for (int i = 0; i < frames; ++i) {
                test_app.iterate();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        };

        SUBCASE("the music slot's callback clears itself") {
            int finished = 0;
            neutrino::on_music_finished([&] {
                ++finished;
                neutrino::on_music_finished({});
            });
            std::istringstream in(wav);
            neutrino::play_music(in, /*loop=*/false);
            CHECK(pump_until([&] { return finished > 0; }));
            CHECK(finished == 1);
        }

        SUBCASE("a music stream's callback destroys the stream") {
            int finished = 0;
            std::istringstream in(wav);
            std::optional <neutrino::music_stream> music{neutrino::load_music(in)};
            music->on_finished([&] {
                ++finished;
                music.reset();
            });
            music->on_looped([&] { FAIL("a track that does not loop never loops"); });
            music->play(/*loop=*/false);
            CHECK(pump_until([&] { return !music.has_value(); }));
            CHECK(finished == 1);
        }

        SUBCASE("an effect's callback destroys both effects and loads music") {
            std::istringstream in1(wav);
            std::istringstream in2(wav);
            std::istringstream in3(wav);
            std::optional <neutrino::sound_effect> first{neutrino::load_sfx(in1)};
            std::optional <neutrino::sound_effect> second{neutrino::load_sfx(in2)};
            std::optional <neutrino::music_stream> loaded;
            int finished = 0;
            auto on_end = [&] {
                ++finished;
                first.reset();  // this callback's own owner, or the other one
                second.reset();
                if (!loaded) {
                    loaded.emplace(neutrino::load_music(in3)); // a new owner, mid-dispatch
                }
            };
            first->on_finished(on_end);
            second->on_finished(on_end);
            first->play();
            second->play();
            CHECK(pump_until([&] { return finished > 0; }));
            pump(10); // later frames walk the changed registries
            CHECK(finished >= 1);
            CHECK_FALSE(first.has_value());
            CHECK_FALSE(second.has_value());
            CHECK(loaded.has_value());
        }
    }

    // A stop or a pause, with a fade or without one, is no end of the sound: it calls no finish
    // callback. play() continues a paused track, and starts one that played to its end again.
    TEST_CASE("stop and pause call no finish callback; play() continues, or starts again") {
        using namespace std::chrono_literals;
        neutrino::test::test_application test_app("Audio stop and pause test");
        REQUIRE(neutrino::audio_active());

        const auto one_second = make_test_wav(8000);
        auto pump_until = [&](auto pred) {
            for (int i = 0; i < 400 && !pred(); ++i) {
                test_app.iterate();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return pred();
        };
        auto pump_for = [&](std::chrono::milliseconds time) {
            const auto end = std::chrono::steady_clock::now() + time;
            while (std::chrono::steady_clock::now() < end) {
                test_app.iterate();
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        };

        SUBCASE("music_stream: a faded pause, then play()") {
            int finished = 0;
            std::istringstream in(one_second);
            auto music = neutrino::load_music(in);
            music.on_finished([&] { ++finished; });
            music.play(/*loop=*/false);
            pump_for(50ms);
            music.pause(50ms);
            CHECK(pump_until([&] { return music.is_paused(); }));
            pump_for(100ms);
            CHECK(finished == 0);

            music.play(/*loop=*/false);
            CHECK_FALSE(music.is_paused());
            CHECK(music.is_playing());
            CHECK(pump_until([&] { return finished > 0; }));
            CHECK(finished == 1);
        }

        SUBCASE("music_stream: a faded stop") {
            int finished = 0;
            std::istringstream in(one_second);
            auto music = neutrino::load_music(in);
            music.on_finished([&] { ++finished; });
            music.play(/*loop=*/false);
            pump_for(50ms);
            music.stop(50ms);
            CHECK(pump_until([&] { return !music.is_playing(); }));
            pump_for(100ms);
            CHECK(finished == 0);
        }

        SUBCASE("music_stream: a track that played to its end plays again") {
            int finished = 0;
            std::istringstream in(make_test_wav(4000)); // half a second
            auto music = neutrino::load_music(in);
            music.on_finished([&] { ++finished; });
            music.play(/*loop=*/false);
            CHECK(pump_until([&] { return finished == 1; }));

            const auto again = std::chrono::steady_clock::now();
            music.play(/*loop=*/false);
            CHECK(pump_until([&] { return finished == 2; }));
            // The whole half second again, not an end reached at once.
            CHECK(std::chrono::steady_clock::now() - again >= 300ms);
        }

        SUBCASE("the music slot: a faded pause") {
            int finished = 0;
            neutrino::on_music_finished([&] { ++finished; });
            {
                std::istringstream in(one_second);
                neutrino::play_music(in, /*loop=*/false);
            }
            pump_for(50ms);
            neutrino::pause_music(50ms);
            pump_for(200ms);
            CHECK_FALSE(neutrino::is_music_playing());
            CHECK(finished == 0);
            neutrino::on_music_finished({});
        }

        SUBCASE("sound_effect: a faded stop") {
            int finished = 0;
            std::istringstream in(one_second);
            auto sfx = neutrino::load_sfx(in);
            sfx.on_finished([&] { ++finished; });
            sfx.play();
            pump_for(50ms);
            sfx.stop(50ms);
            CHECK(pump_until([&] { return !sfx.is_playing(); }));
            pump_for(100ms);
            CHECK(finished == 0);
        }
    }

    TEST_CASE("the PC speaker: pause and play, stop, and the effects volume") {
        using namespace std::chrono_literals;
        neutrino::test::test_application test_app("PC speaker test");
        REQUIRE(neutrino::audio_active());

        auto wait_until = [](auto pred) {
            for (int i = 0; i < 400 && !pred(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return pred();
        };

        SUBCASE("play() continues a paused speaker") {
            auto speaker = neutrino::create_pc_speaker();
            speaker.sound(440.0f, 100ms);
            speaker.sound(660.0f, 100ms);
            speaker.sound(880.0f, 100ms);
            speaker.play();
            speaker.pause();
            const std::size_t queued = speaker.queue_size();
            std::this_thread::sleep_for(300ms);
            CHECK(speaker.queue_size() == queued); // paused: no queued tone starts
            speaker.play();
            CHECK(wait_until([&] { return speaker.is_queue_empty(); }));
        }

        SUBCASE("stop() drops the queue") {
            auto speaker = neutrino::create_pc_speaker();
            speaker.sound(440.0f, 1s);
            speaker.sound(660.0f, 1s);
            speaker.play();
            speaker.stop();
            CHECK(speaker.is_queue_empty());
        }

        SUBCASE("the speaker plays at the effects volume, and follows its changes") {
            neutrino::set_sfx_volume(0.25f);
            auto speaker = neutrino::create_pc_speaker();
            const auto* stream = neutrino::detail::pc_speaker_access::stream(speaker);
            REQUIRE(stream != nullptr);
            CHECK(speaker.play_mml("T120 L1 C"));
            CHECK(stream->volume() == doctest::Approx(0.25f));
            neutrino::set_sfx_volume(0.5f);
            CHECK(stream->volume() == doctest::Approx(0.5f));

            // The registration follows the stream through moves.
            neutrino::pc_speaker moved = std::move(speaker);
            neutrino::set_sfx_volume(0.75f);
            CHECK(stream->volume() == doctest::Approx(0.75f));
            neutrino::pc_speaker assigned;
            assigned = std::move(moved);
            neutrino::set_sfx_volume(1.0f);
            CHECK(stream->volume() == doctest::Approx(1.0f));
            assigned.stop();
        }
    }

    // NEUTRINO_MAIN's application is one object, run again on every SDL_AppInit (KE's tests run
    // it several times). SDL_Quit closes the audio device at each end, so each run opens its own.
    TEST_CASE("an application run a second time plays its sounds") {
        neutrino::test::test_application test_app("Audio rerun test");
        const auto wav = make_test_wav();

        SUBCASE("after a first run that played nothing") {
        }
        SUBCASE("after a first run that played a sound") {
            REQUIRE(neutrino::audio_active());
            std::istringstream in(wav);
            auto sfx = neutrino::load_sfx(in);
            sfx.play();
            sfx.stop();
        }

        test_app.restart();
        REQUIRE(neutrino::audio_active());

        int finished = 0;
        std::istringstream in(wav);
        auto sfx = neutrino::load_sfx(in);
        sfx.on_finished([&] { ++finished; });
        sfx.play();
        for (int i = 0; i < 400 && finished == 0; ++i) {
            test_app.iterate();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(finished >= 1);
    }
}
