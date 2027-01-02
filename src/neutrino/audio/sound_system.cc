//
// Created by igor on 02/07/2026.
//

#include <algorithm>
#include <istream>
#include <optional>
#include <vector>

#include <neutrino/audio/audio.hh>
#include "sound_system.hh"
#include "callback_relay.hh"
#include "sdl_io_stream.hh"
#include "memory_io.hh"
#include "services/service_access.hh"
#include <neutrino/audio/sound_effect.hh>
#include <neutrino/audio/music_stream.hh>
#include <neutrino/audio/pc_speaker.hh>

#include <musac_backends/sdl3/sdl3_backend.hh>
#include <musac/audio_device.hh>
#include <musac/audio_source.hh>
#include <musac/audio_system.hh>
#include <musac/stream.hh>
#include <musac/pc_speaker_stream.hh>
#include <musac/codecs/register_codecs.hh>
#include <musac/sdk/decoders_registry.hh>
#include <failsafe/enforce.hh>
#include <failsafe/logger.hh>

namespace neutrino {
    static float clamp_volume(float volume) {
        if (volume < 0.0f) return 0.0f;
        if (volume > 1.0f) return 1.0f;
        return volume;
    }

    sound_system::sound_system() {
        try {
            m_backend = musac::create_sdl3_backend();
            m_codecs = musac::create_registry_with_all_codecs();
            if (!musac::audio_system::init(m_backend, m_codecs)) {
                LOG_ERROR("Failed to initialize audio system, audio is disabled");
                return;
            }
            m_system_up = true;
            auto device = musac::audio_device::open_default_device(m_backend);
            m_device = std::make_unique <musac::audio_device>(std::move(device));
            m_device->set_gain(m_master_volume);
        } catch (const std::exception& ex) {
            LOG_ERROR("No audio device available, audio is disabled:", ex.what());
            m_device.reset();
        }
    }

    sound_system::~sound_system() {
        m_retiring_music.reset();
        m_music_slot.reset();
        m_device.reset();
        if (m_system_up) {
            musac::audio_system::done();
        }
    }

    bool sound_system::active() const {
        return m_device != nullptr;
    }

    musac::audio_device* sound_system::device() const {
        return m_device.get();
    }

    std::shared_ptr <musac::decoders_registry> sound_system::registry() const {
        return m_codecs;
    }

    void sound_system::set_master_volume(float volume) {
        m_master_volume = clamp_volume(volume);
        if (m_device) {
            m_device->set_gain(m_master_volume);
        }
    }

    float sound_system::master_volume() const {
        return m_master_volume;
    }

    void sound_system::set_sfx_volume(float volume) {
        m_sfx_volume = clamp_volume(volume);
        for (auto* effect : m_effects) {
            effect->apply_group_volume(m_sfx_volume);
        }
        for (auto* speaker : m_speakers) {
            speaker->apply_group_volume(m_sfx_volume);
        }
    }

    float sound_system::sfx_volume() const {
        return m_sfx_volume;
    }

    void sound_system::set_music_volume(float volume) {
        m_music_volume = clamp_volume(volume);
        if (m_music_slot) {
            m_music_slot->set_volume(m_music_volume);
        }
        for (auto* music : m_musics) {
            music->apply_group_volume(m_music_volume);
        }
    }

    float sound_system::music_volume() const {
        return m_music_volume;
    }

    void sound_system::play_music(const std::string& path, bool loop, std::chrono::microseconds fade_time) {
        if (!active()) return;

        auto io = audio_detail::io_from_file(path);
        ENFORCE(io != nullptr, "Failed to open audio file: " + path);
        play_music(std::move(io), loop, fade_time);
    }

    void sound_system::play_music(std::unique_ptr <musac::io_stream> io, bool loop, std::chrono::microseconds fade_time) {
        if (!active() || !io) return;

        musac::audio_source source(std::move(io), m_codecs.get());
        auto stream = m_device->create_stream(std::move(source));
        auto next = std::make_unique <musac::audio_stream>(std::move(stream));
        next->open();

        if (m_music_slot) {
            m_music_slot->stop(fade_time);
            // Detach callbacks so the retiring track's fade-out doesn't fire a spurious
            // finished/looped for a slot the caller has already replaced.
            m_music_slot->remove_finish_callback();
            m_music_slot->remove_loop_callback();
            // Keep the old track alive so its fade-out is audible; it is
            // released on the next replacement.
            m_retiring_music = std::move(m_music_slot);
        }
        m_music_slot = std::move(next);
        // Route the new slot's finish/loop through the shared slot relay (see dispatch_callbacks).
        if (!m_slot_relay) {
            m_slot_relay = std::make_shared<audio_detail::callback_relay>();
        }
        audio_detail::arm_finish(*m_music_slot, m_slot_relay);
        audio_detail::arm_loop(*m_music_slot, m_slot_relay);
        m_music_slot->set_volume(m_music_volume);
        m_music_slot->play(loop ? 0 : 1, fade_time);
    }

    void sound_system::stop_music(std::chrono::microseconds fade_time) {
        if (m_music_slot) {
            m_music_slot->stop(fade_time);
            // A stopped track calls nothing, though while it fades out it may still reach its
            // end or wrap a loop: detach its callbacks.
            m_music_slot->remove_finish_callback();
            m_music_slot->remove_loop_callback();
            m_retiring_music = std::move(m_music_slot);
        }
    }

    void sound_system::pause_music(std::chrono::microseconds fade_time) {
        if (m_music_slot) {
            m_music_slot->pause(fade_time);
        }
    }

    void sound_system::resume_music(std::chrono::microseconds fade_time) {
        if (m_music_slot) {
            m_music_slot->resume(fade_time);
        }
    }

    bool sound_system::music_playing() const {
        return m_music_slot && m_music_slot->is_playing();
    }

    void sound_system::register_effect(sound_effect* effect) {
        if (std::find(m_effects.begin(), m_effects.end(), effect) == m_effects.end()) {
            m_effects.push_back(effect);
        }
    }

    void sound_system::unregister_effect(sound_effect* effect) {
        m_effects.erase(std::remove(m_effects.begin(), m_effects.end(), effect), m_effects.end());
    }

    void sound_system::register_music(music_stream* music) {
        if (std::find(m_musics.begin(), m_musics.end(), music) == m_musics.end()) {
            m_musics.push_back(music);
        }
    }

    void sound_system::unregister_music(music_stream* music) {
        m_musics.erase(std::remove(m_musics.begin(), m_musics.end(), music), m_musics.end());
    }

    void sound_system::register_speaker(pc_speaker* speaker) {
        if (std::find(m_speakers.begin(), m_speakers.end(), speaker) == m_speakers.end()) {
            m_speakers.push_back(speaker);
        }
    }

    void sound_system::unregister_speaker(pc_speaker* speaker) {
        m_speakers.erase(std::remove(m_speakers.begin(), m_speakers.end(), speaker), m_speakers.end());
    }

    bool sound_system::claim_codec_id(const std::string& codec_id) {
        if (std::find(m_codec_ids.begin(), m_codec_ids.end(), codec_id) != m_codec_ids.end()) {
            return false;
        }
        m_codec_ids.push_back(codec_id);
        return true;
    }

    void sound_system::set_music_finished_callback(std::function<void()> cb) {
        m_on_music_finished = std::move(cb);
    }

    void sound_system::set_music_looped_callback(std::function<void()> cb) {
        m_on_music_looped = std::move(cb);
    }

    void sound_system::dispatch_callbacks() {
        // All on the main thread: drain the lock-free relay counters the audio thread bumped
        // and fire each owner's consumer callback. Registries only mutate on this thread too,
        // but a callback may create or destroy owners, so the owners are walked in a copy of
        // each registry, and one that an earlier callback destroyed is skipped.
        m_dispatch_musics.assign(m_musics.begin(), m_musics.end());
        for (auto* music : m_dispatch_musics) {
            if (std::find(m_musics.begin(), m_musics.end(), music) != m_musics.end()) {
                music->dispatch_pending();
            }
        }
        m_dispatch_effects.assign(m_effects.begin(), m_effects.end());
        for (auto* effect : m_dispatch_effects) {
            if (std::find(m_effects.begin(), m_effects.end(), effect) != m_effects.end()) {
                effect->dispatch_pending();
            }
        }
        if (m_slot_relay) {
            const unsigned finished = audio_detail::take(m_slot_relay->finished);
            const unsigned looped = audio_detail::take(m_slot_relay->looped);
            if (finished > 0 || looped > 0) {
                // Copies, taken before either runs: a callback may replace them.
                const std::function<void()> on_finished = m_on_music_finished;
                const std::function<void()> on_looped = m_on_music_looped;
                audio_detail::call_times(on_finished, finished);
                audio_detail::call_times(on_looped, looped);
            }
        }
    }

    // ------------------------------------------------------------------
    // Public free functions
    // ------------------------------------------------------------------

    bool audio_active() {
        auto* ss = maybe_sound_system();
        return ss && ss->active();
    }

    void set_master_volume(float volume) {
        if (auto* ss = maybe_sound_system()) ss->set_master_volume(volume);
    }

    float get_master_volume() {
        auto* ss = maybe_sound_system();
        return ss ? ss->master_volume() : 1.0f;
    }

    void set_sfx_volume(float volume) {
        if (auto* ss = maybe_sound_system()) ss->set_sfx_volume(volume);
    }

    float get_sfx_volume() {
        auto* ss = maybe_sound_system();
        return ss ? ss->sfx_volume() : 1.0f;
    }

    void set_music_volume(float volume) {
        if (auto* ss = maybe_sound_system()) ss->set_music_volume(volume);
    }

    float get_music_volume() {
        auto* ss = maybe_sound_system();
        return ss ? ss->music_volume() : 1.0f;
    }

    sound_effect load_sfx(const std::string& path) {
        // Validate the path eagerly so a typo surfaces at load time, not at
        // the first play() deep inside the game.
        auto io = audio_detail::io_from_file(path);
        ENFORCE(io != nullptr, "Failed to open audio file: " + path);
        return sound_effect(path);
    }

    music_stream load_music(const std::string& path) {
        auto io = audio_detail::io_from_file(path);
        ENFORCE(io != nullptr, "Failed to open audio file: " + path);

        auto* ss = maybe_sound_system();
        if (!ss || !ss->active()) {
            return music_stream{};
        }
        musac::audio_source source(std::move(io), ss->registry().get());
        auto stream = ss->device()->create_stream(std::move(source));
        return music_stream(std::make_unique <musac::audio_stream>(std::move(stream)));
    }

    sound_effect load_sfx(std::istream& is) {
        auto data = audio_detail::read_all(is);
        ENFORCE(!data->empty(), "Failed to read audio data from stream");
        // Lazy cache: the effect's first play() decodes + resamples it to the device rate once
        // and caches that, so replays (and overlapping channels) cost no decode or resampler,
        // while an effect that is never played is never resampled. Long or undecodable samples
        // fall back to per-play streaming. Music is never routed here (see load_music).
        return sound_effect(std::move(data));
    }

    music_stream load_music(std::istream& is) {
        auto data = audio_detail::read_all(is);
        ENFORCE(!data->empty(), "Failed to read audio data from stream");

        auto* ss = maybe_sound_system();
        if (!ss || !ss->active()) {
            return music_stream{};
        }
        musac::audio_source source(audio_detail::io_from_buffer(std::move(data)), ss->registry().get());
        auto stream = ss->device()->create_stream(std::move(source));
        return music_stream(std::make_unique <musac::audio_stream>(std::move(stream)));
    }

    pc_speaker create_pc_speaker() {
        auto* ss = maybe_sound_system();
        if (!ss || !ss->active()) {
            return pc_speaker{};
        }
        return pc_speaker(std::unique_ptr <musac::pc_speaker_stream>(
            new musac::pc_speaker_stream(ss->device()->create_pc_speaker_stream())
        ));
    }

    void play_music(const std::string& path, bool loop, std::chrono::microseconds fade_time) {
        if (auto* ss = maybe_sound_system()) ss->play_music(path, loop, fade_time);
    }

    void play_music(std::istream& is, bool loop, std::chrono::microseconds fade_time) {
        auto data = audio_detail::read_all(is);
        ENFORCE(!data->empty(), "Failed to read audio data from stream");
        if (auto* ss = maybe_sound_system()) {
            ss->play_music(audio_detail::io_from_buffer(std::move(data)), loop, fade_time);
        }
    }

    void stop_music(std::chrono::microseconds fade_time) {
        if (auto* ss = maybe_sound_system()) ss->stop_music(fade_time);
    }

    void pause_music(std::chrono::microseconds fade_time) {
        if (auto* ss = maybe_sound_system()) ss->pause_music(fade_time);
    }

    void resume_music(std::chrono::microseconds fade_time) {
        if (auto* ss = maybe_sound_system()) ss->resume_music(fade_time);
    }

    bool is_music_playing() {
        auto* ss = maybe_sound_system();
        return ss && ss->music_playing();
    }

    void on_music_finished(std::function<void()> cb) {
        if (auto* ss = maybe_sound_system()) ss->set_music_finished_callback(std::move(cb));
    }

    void on_music_looped(std::function<void()> cb) {
        if (auto* ss = maybe_sound_system()) ss->set_music_looped_callback(std::move(cb));
    }

    void register_decoder(
        const std::function <bool(musac::io_stream*)>& accept_func,
        const std::function <std::unique_ptr <musac::decoder>()>& factory_func,
        int priority
    ) {
        auto* ss = maybe_sound_system();
        ENFORCE(ss != nullptr, "Cannot register decoder: application is not running");
        auto registry = ss->registry();
        ENFORCE(registry != nullptr, "Decoders registry is null");
        registry->register_decoder(accept_func, factory_func, priority);
    }

    bool register_decoder_once(
        const std::string& codec_id,
        const std::function <bool(musac::io_stream*)>& accept_func,
        const std::function <std::unique_ptr <musac::decoder>()>& factory_func,
        int priority
    ) {
        ENFORCE(!codec_id.empty(), "register_decoder_once needs a non-empty codec id");
        auto* ss = maybe_sound_system();
        ENFORCE(ss != nullptr, "Cannot register decoder: application is not running");
        if (!ss->claim_codec_id(codec_id)) {
            return false; // already registered under this id -- nothing to do
        }
        register_decoder(accept_func, factory_func, priority);
        return true;
    }
}
