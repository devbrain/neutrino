//
// Created by igor on 24/12/2026.
//

#include "disk_stream_buffer.hh"

namespace neutrino::detail {
    disk_stream_buffer::disk_stream_buffer(const std::filesystem::path& path) {
        if (!open(path, std::ios_base::in | std::ios_base::binary)) {
            return;
        }
        // Measured with std::filebuf's own seeks: this class's refuse what lies past m_size,
        // which is not known yet
        const pos_type end = std::filebuf::seekoff(0, std::ios_base::end, std::ios_base::in);
        if (end == pos_type(off_type(-1))
            || std::filebuf::seekpos(0, std::ios_base::in) == pos_type(off_type(-1))) {
            close();
            return;
        }
        m_size = static_cast <off_type>(end);
    }

    std::uint64_t disk_stream_buffer::size() const noexcept {
        return static_cast <std::uint64_t>(m_size);
    }

    disk_stream_buffer::off_type disk_stream_buffer::position() {
        // std::filebuf tells without moving, and keeps what it has read ahead
        const pos_type here = std::filebuf::seekoff(0, std::ios_base::cur, std::ios_base::in);
        return here == pos_type(off_type(-1)) ? off_type(-1) : static_cast <off_type>(here);
    }

    disk_stream_buffer::off_type disk_stream_buffer::length() const {
        return m_size;
    }

    bool disk_stream_buffer::move_to(off_type offset) {
        return std::filebuf::seekpos(pos_type(offset), std::ios_base::in) != pos_type(off_type(-1));
    }
}
