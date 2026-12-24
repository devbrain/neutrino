//
// Created by igor on 24/12/2026.
//

#pragma once

#include <cstdint>
#include <filesystem>
#include <istream>
#include <memory>
#include <streambuf>
#include <vector>

#include <neutrino/neutrino_export.h>

namespace neutrino {
    /// The bytes of one opened file, as an std::istream: read(), gcount(), seekg(), tellg(), and
    /// every parser that takes an std::istream (load_sfx, KE's, warlords'). Move-only; owns its
    /// stream buffer. A stream moved from has no buffer: it is bad(), and reads nothing.
    class NEUTRINO_EXPORT file_stream : public std::istream {
        public:
            file_stream(file_stream&& other) noexcept;
            file_stream& operator=(file_stream&& other) noexcept;

            ~file_stream() override;

            /// The file's size in bytes, wherever the position is.
            [[nodiscard]] std::uint64_t size() const;

            /// Everything from the position to the end, as bytes: for the loaders that take
            /// bytes (load_image, font::create, load_palette). The position is then the end.
            [[nodiscard]] std::vector <std::uint8_t> read_all();

            // For sources (§3.1):
            /// Bytes in memory, shared, not copied.
            [[nodiscard]] static file_stream
            from_bytes(std::shared_ptr <const std::vector <std::uint8_t>> bytes);

            /// The file @p path on disk, read in binary, by the name as written (no case folding:
            /// that is directory's work). Its size is the one it has now; seeking past it fails.
            /// Throws if the file is missing, is not a file, or cannot be opened.
            [[nodiscard]] static file_stream from_file(const std::filesystem::path& path);

        private:
            file_stream(std::unique_ptr <std::streambuf> buf, std::uint64_t size);

            /// Leaves this stream without a buffer, as a move leaves the stream moved from.
            void detach() noexcept;

            std::unique_ptr <std::streambuf> m_buf;
            std::uint64_t m_size;
    };
}
