#pragma once

// Private access to a pc_speaker's stream: tests read its volume.
// Header-only, so the library and the tests see the same definition.

#include <neutrino/audio/pc_speaker.hh>
#include <musac/pc_speaker_stream.hh>

namespace neutrino::detail {
    struct pc_speaker_access {
        static const musac::pc_speaker_stream* stream(const pc_speaker& speaker) {
            return speaker.m_stream.get();
        }
    };
}
