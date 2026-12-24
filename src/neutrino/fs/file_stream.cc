//
// Created by igor on 24/12/2026.
//

#include <neutrino/fs/file_stream.hh>

#include <cerrno>
#include <limits>
#include <string>
#include <system_error>
#include <utility>

#include <failsafe/exception.hh>

#include "fs/stream_buffs/disk_stream_buffer.hh"
#include "fs/stream_buffs/memory_stream_buffer.hh"
#include "utils/encoding.hh"

namespace neutrino {
    // std::istream's move hands the state over (position, flags, exceptions mask), not the
    // buffer: the stream moved from would still read the buffer it gave away. So the moved-to
    // stream is pointed at the buffer it now owns, and the one moved from at none.
    file_stream::file_stream(file_stream&& other) noexcept
        : std::istream(std::move(other)),
          m_buf(std::move(other.m_buf)),
          m_size(std::exchange(other.m_size, 0)) {
        // Without a buffer (other was itself moved from) this stream keeps the null buffer
        // std::istream's move gave it, and other's badbit
        if (m_buf) {
            set_rdbuf(m_buf.get());
        }
        other.detach();
    }

    file_stream& file_stream::operator=(file_stream&& other) noexcept {
        if (this != &other) {
            std::istream::operator=(std::move(other)); // swaps the states, not the buffers
            m_buf = std::move(other.m_buf);
            m_size = std::exchange(other.m_size, 0);
            if (m_buf) {
                set_rdbuf(m_buf.get());
            } else {
                detach();
            }
            other.detach();
        }
        return *this;
    }

    file_stream::~file_stream() = default;

    void file_stream::detach() noexcept {
        // rdbuf(nullptr) sets badbit, which an exceptions() mask asking for it would throw out of
        // the noexcept move: the mask goes first
        exceptions(std::ios_base::goodbit);
        rdbuf(nullptr);
    }

    std::uint64_t file_stream::size() const {
        return m_size;
    }

    std::vector <std::uint8_t> file_stream::read_all() {
        if (!good()) {
            return {};
        }

        const pos_type current_pos = tellg();
        if (current_pos == pos_type(-1)) {
            return {};
        }

        const auto offset = static_cast <std::uint64_t>(current_pos);
        if (offset >= m_size) {
            return {};
        }

        // More than a vector or one read() can hold (a 32-bit target): a failed read, as the
        // stream reports every other
        const std::uint64_t remaining = m_size - offset;
        std::vector <std::uint8_t> result;
        if (remaining > result.max_size()
            || remaining > static_cast <std::uint64_t>(std::numeric_limits <std::streamsize>::max())) {
            setstate(std::ios_base::failbit);
            return {};
        }

        result.resize(static_cast <std::size_t>(remaining));
        read(reinterpret_cast <char*>(result.data()), static_cast <std::streamsize>(remaining));
        result.resize(static_cast <std::size_t>(gcount()));
        return result;
    }

    file_stream::file_stream(std::unique_ptr <std::streambuf> buf, std::uint64_t size)
        : std::istream(buf.get()),
          m_buf(std::move(buf)),
          m_size(size) {
    }

    file_stream file_stream::from_bytes(std::shared_ptr <const std::vector <std::uint8_t>> bytes) {
        const std::uint64_t size = bytes ? bytes->size() : 0;
        return {std::make_unique <detail::memory_stream_buffer>(std::move(bytes)), size};
    }

    file_stream file_stream::from_file(const std::filesystem::path& path) {
        const std::string name = utils::path_to_utf8(path);

        // A folder or a device opens as a std::filebuf on POSIX, then fails at the first read
        std::error_code error;
        const std::filesystem::file_status status = std::filesystem::status(path, error);
        if (status.type() == std::filesystem::file_type::not_found) {
            THROW_RUNTIME("Cannot open", name + ":", "no such file");
        }
        if (error) {
            THROW_RUNTIME("Cannot open", name + ":", error.message());
        }
        if (!std::filesystem::is_regular_file(status)) {
            THROW_RUNTIME("Cannot open", name + ":", "not a file");
        }

        errno = 0;
        auto buffer = std::make_unique <detail::disk_stream_buffer>(path);
        if (!buffer->is_open()) {
            const int cause = errno;
            THROW_RUNTIME("Cannot open", name + ":",
                          cause != 0 ? std::generic_category().message(cause) : std::string("it cannot be read"));
        }
        const std::uint64_t size = buffer->size();
        return {std::move(buffer), size};
    }
}
