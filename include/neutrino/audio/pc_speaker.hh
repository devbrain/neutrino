//
// Created by igor on 02/07/2026.
//

#pragma once

#include <memory>
#include <string>
#include <chrono>
#include <neutrino/neutrino_export.h>

namespace musac {
    class pc_speaker_stream;
}

namespace neutrino {
    namespace detail {
        struct pc_speaker_access;
    }

    /// @brief Retro PC-speaker style tone generator, obtained from create_pc_speaker().
    ///
    /// Tones, beeps and silences are appended to an internal queue and played
    /// back in order. Move-only, non-copyable. A default-constructed (inert)
    /// speaker, as returned when audio is inactive, accepts every call as a
    /// silent no-op. Its volume is the sfx group volume, and a change of that volume
    /// reaches a speaker that plays at once.
    class NEUTRINO_EXPORT pc_speaker {
    public:
        /// @brief Construct an inert speaker (no backing stream; all calls are no-ops).
        pc_speaker();
        /// @brief Wrap an opened backing stream; used internally by create_pc_speaker().
        explicit pc_speaker(std::unique_ptr<musac::pc_speaker_stream> stream);
        ~pc_speaker();

        pc_speaker(pc_speaker&&) noexcept;
        pc_speaker& operator=(pc_speaker&&) noexcept;

        pc_speaker(const pc_speaker&) = delete;
        pc_speaker& operator=(const pc_speaker&) = delete;

        /// @brief Start playing the queued tones at the sfx group volume. After pause(), the
        /// speaker continues where the pause left off.
        void play();

        /// @brief Pause playback; the queue and the place in the tone that sounds are kept
        /// for the next play().
        void pause();

        /// @brief Stop playback at once: cut the tone that sounds and discard the queue.
        void stop();

        /// @brief Append a tone of @p frequency_hz lasting @p duration to the queue.
        void sound(float frequency_hz, std::chrono::milliseconds duration);

        /// @brief Convenience: queue a short fixed-length beep at @p frequency_hz.
        void beep(float frequency_hz = 1000.0f);

        /// @brief Append a silent gap of @p duration to the queue.
        void silence(std::chrono::milliseconds duration);

        /// @brief Discard all pending queued commands without stopping current playback.
        void clear_queue();

        /// @brief Parse an MML (Music Macro Language) string, replace the queue with the
        /// tune's tones and rests, and start the speaker at the sfx group volume. The tone
        /// that sounds plays out first.
        /// @param mml the MML string.
        /// @param strict when true, any syntax error aborts parsing and the call
        /// fails; when false (default), the parser is lenient and skips over
        /// malformed tokens.
        /// @return true if the tune was read and plays; false when it could not be read
        /// (the queue is then empty) or on an inert speaker.
        bool play_mml(const std::string& mml, bool strict = false);

        /// @brief True if no commands are pending (also true for an inert speaker).
        [[nodiscard]] bool is_queue_empty() const;
        /// @brief Number of commands currently pending in the queue (0 for an inert speaker).
        [[nodiscard]] size_t queue_size() const;

    private:
        friend class sound_system;
        friend struct detail::pc_speaker_access;

        /// Set the stream's volume to the sfx group volume @p group.
        void apply_group_volume(float group);

        std::unique_ptr<musac::pc_speaker_stream> m_stream;
    };
}
