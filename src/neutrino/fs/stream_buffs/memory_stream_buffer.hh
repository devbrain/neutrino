//
// Created by igor on 24/12/2026.
//

#pragma once

#include <cstdint>
#include <memory>
#include <streambuf>
#include <vector>

#include "bounded_stream_buffer.hh"

namespace neutrino::detail {
    /// A read-only stream buffer over shared bytes: its get area is the bytes themselves (no
    /// copy), and it keeps them alive. Seeking and putting back are bounded_stream_buffer's.
    class memory_stream_buffer final : public bounded_stream_buffer <std::streambuf, memory_stream_buffer> {
        public:
            explicit memory_stream_buffer(std::shared_ptr <const std::vector <std::uint8_t>> bytes);

        private:
            using base = bounded_stream_buffer <std::streambuf, memory_stream_buffer>;
            friend base;

            [[nodiscard]] off_type position() const;
            [[nodiscard]] off_type length() const;
            bool move_to(off_type offset);

            std::shared_ptr <const std::vector <std::uint8_t>> m_bytes;
    };
}
