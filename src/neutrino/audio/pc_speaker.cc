//
// Created by igor on 02/07/2026.
//

#include <neutrino/audio/pc_speaker.hh>
#include "sound_system.hh"
#include "services/service_access.hh"
#include <musac/pc_speaker_stream.hh>

namespace neutrino {
    namespace {
        float sfx_group_volume() {
            auto* ss = maybe_sound_system();
            return ss ? ss->sfx_volume() : 1.0f;
        }
    }

    pc_speaker::pc_speaker()
        : m_stream(nullptr) {
    }

    pc_speaker::pc_speaker(std::unique_ptr<musac::pc_speaker_stream> stream)
        : m_stream(std::move(stream)) {
        if (m_stream) {
            m_stream->open();
            if (auto* ss = maybe_sound_system()) {
                ss->register_speaker(this);
            }
        }
    }

    pc_speaker::~pc_speaker() {
        if (auto* ss = maybe_sound_system()) {
            ss->unregister_speaker(this);
        }
        m_stream.reset();
    }

    pc_speaker::pc_speaker(pc_speaker&& other) noexcept
        : m_stream(std::move(other.m_stream)) {
        // other stays registered until its destructor runs; its stream is null now, so that
        // registration is harmless.
        if (m_stream) {
            if (auto* ss = maybe_sound_system()) {
                ss->register_speaker(this);
            }
        }
    }

    pc_speaker& pc_speaker::operator=(pc_speaker&& other) noexcept {
        // A speaker is registered while it holds a stream, so the registration follows the
        // stream: drop it, move, and register again if a stream came.
        if (this != &other) {
            if (auto* ss = maybe_sound_system()) {
                ss->unregister_speaker(this);
            }
            m_stream = std::move(other.m_stream);
            if (m_stream) {
                if (auto* ss = maybe_sound_system()) {
                    ss->register_speaker(this);
                }
            }
        }
        return *this;
    }

    void pc_speaker::apply_group_volume(float group) {
        if (m_stream) {
            m_stream->set_volume(group);
        }
    }

    void pc_speaker::play() {
        if (m_stream) {
            m_stream->set_volume(sfx_group_volume());
            m_stream->play();
        }
    }

    void pc_speaker::pause() {
        if (m_stream) {
            m_stream->pause();
        }
    }

    void pc_speaker::stop() {
        if (m_stream) {
            // The queue first, so the audio thread starts no queued tone after the cut.
            m_stream->clear_queue();
            m_stream->stop();
        }
    }

    void pc_speaker::sound(float frequency_hz, std::chrono::milliseconds duration) {
        if (m_stream) {
            m_stream->sound(frequency_hz, duration);
        }
    }

    void pc_speaker::beep(float frequency_hz) {
        if (m_stream) {
            m_stream->beep(frequency_hz);
        }
    }

    void pc_speaker::silence(std::chrono::milliseconds duration) {
        if (m_stream) {
            m_stream->silence(duration);
        }
    }

    void pc_speaker::clear_queue() {
        if (m_stream) {
            m_stream->clear_queue();
        }
    }

    bool pc_speaker::play_mml(const std::string& mml, bool strict) {
        if (m_stream) {
            m_stream->set_volume(sfx_group_volume());
            return m_stream->play_mml(mml, strict);
        }
        return false;
    }

    bool pc_speaker::is_queue_empty() const {
        return m_stream ? m_stream->is_queue_empty() : true;
    }

    size_t pc_speaker::queue_size() const {
        return m_stream ? m_stream->queue_size() : 0;
    }
}
