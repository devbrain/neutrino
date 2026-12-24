//
// Created by igor on 24/12/2026.
//

#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>

#include "bounded_stream_buffer.hh"

namespace neutrino::detail {
    /// A file on disk, read in binary: a std::filebuf bounded by the size the file had when it was
    /// opened. Seeking and putting back are bounded_stream_buffer's; std::filebuf alone seeks
    /// anywhere.
    class disk_stream_buffer final : public bounded_stream_buffer <std::filebuf, disk_stream_buffer> {
        public:
            /// Opens @p path for reading; is_open() tells whether it worked (errno says why not).
            explicit disk_stream_buffer(const std::filesystem::path& path);

            /// The file's size when it was opened, in bytes.
            [[nodiscard]] std::uint64_t size() const noexcept;

        private:
            using base = bounded_stream_buffer <std::filebuf, disk_stream_buffer>;
            friend base;

            [[nodiscard]] off_type position();
            [[nodiscard]] off_type length() const;
            bool move_to(off_type offset);

            off_type m_size = 0;
    };
}
