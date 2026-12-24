//
// Created by igor on 24/12/2026.
//

#include "memory_stream_buffer.hh"

#include <utility>

namespace neutrino::detail {
    memory_stream_buffer::memory_stream_buffer(std::shared_ptr <const std::vector <std::uint8_t>> bytes)
        : m_bytes(std::move(bytes)) {
        if (m_bytes && !m_bytes->empty()) {
            // setg takes char*, but nothing writes through it: the buffer has no put area, and
            // a putback of a different byte fails (bounded_stream_buffer) instead of writing it
            auto* begin = const_cast <char*>(reinterpret_cast <const char*>(m_bytes->data()));
            setg(begin, begin, begin + m_bytes->size());
        } else {
            setg(nullptr, nullptr, nullptr);
        }
    }

    memory_stream_buffer::off_type memory_stream_buffer::position() const {
        return gptr() - eback();
    }

    memory_stream_buffer::off_type memory_stream_buffer::length() const {
        return egptr() - eback();
    }

    bool memory_stream_buffer::move_to(off_type offset) {
        setg(eback(), eback() + offset, egptr());
        return true;
    }
}
