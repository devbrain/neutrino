//
// Created by igor on 24/12/2026.
//

#pragma once

#include <ios>

namespace neutrino::detail {
    /// What every read-only buffer of the layer does the same, whatever holds its bytes:
    /// - a position from 0 to the length is reached, any other fails (F28);
    /// - telling the position (an offset of 0 from cur) never moves the buffer;
    /// - a byte is put back only over the same byte, so the bytes never change.
    ///
    /// @tparam Buffer the std buffer extended: std::streambuf, or std::filebuf (which derives from
    ///         std::streambuf, so no class can sit under both: hence a template)
    /// @tparam Derived the buffer itself, which gives, to this class as its friend:
    ///         off_type position() — the offset reached, -1 if it cannot tell;
    ///         off_type length() — the bytes in all;
    ///         bool move_to(off_type offset) — moves to an offset from 0 to length().
    template <typename Buffer, typename Derived>
    class bounded_stream_buffer : public Buffer {
        protected:
            using typename Buffer::int_type;
            using typename Buffer::off_type;
            using typename Buffer::pos_type;
            using typename Buffer::traits_type;

            pos_type seekoff(off_type off,
                             std::ios_base::seekdir dir,
                             std::ios_base::openmode which) override;

            pos_type seekpos(pos_type pos, std::ios_base::openmode which) override;

            /// sputbackc and sungetc call this when the byte before the position is not in the
            /// get area, or (sputbackc) is not @p c.
            int_type pbackfail(int_type c) override;

        private:
            static pos_type failed() {
                return pos_type(off_type(-1));
            }

            Derived& self() {
                return static_cast <Derived&>(*this);
            }
    };

    template <typename Buffer, typename Derived>
    typename bounded_stream_buffer <Buffer, Derived>::pos_type
    bounded_stream_buffer <Buffer, Derived>::seekoff(off_type off, std::ios_base::seekdir dir,
                                                     std::ios_base::openmode which) {
        if ((which & std::ios_base::in) == 0) {
            return failed();
        }

        const off_type length = self().length();
        off_type base_offset = 0;
        switch (dir) {
            case std::ios_base::beg:
                break;
            case std::ios_base::cur:
                base_offset = self().position();
                if (base_offset < 0) {
                    return failed();
                }
                if (off == 0) {
                    return pos_type(base_offset);
                }
                break;
            case std::ios_base::end:
                base_offset = length;
                break;
            default:
                return failed();
        }

        // Checked before adding: base_offset + off overflows for offsets near the type's limits
        // (a damaged file's header can give one)
        if (off < -base_offset || off > length - base_offset) {
            return failed();
        }
        const off_type target = base_offset + off;
        return self().move_to(target) ? pos_type(target) : failed();
    }

    template <typename Buffer, typename Derived>
    typename bounded_stream_buffer <Buffer, Derived>::pos_type
    bounded_stream_buffer <Buffer, Derived>::seekpos(pos_type pos, std::ios_base::openmode which) {
        return seekoff(static_cast <off_type>(pos), std::ios_base::beg, which);
    }

    template <typename Buffer, typename Derived>
    typename bounded_stream_buffer <Buffer, Derived>::int_type
    bounded_stream_buffer <Buffer, Derived>::pbackfail(int_type c) {
        // Back to the byte before, through this class's own seek, not the std buffer's
        // pbackfail: std::filebuf's writes a different byte into its buffer (libstdc++), or steps
        // back over a refill on some libraries and not on others
        if (bounded_stream_buffer::seekoff(-1, std::ios_base::cur, std::ios_base::in) == failed()) {
            return traits_type::eof();
        }
        if (traits_type::eq_int_type(c, traits_type::eof())) {
            return traits_type::not_eof(c);   // an unget: any byte
        }
        if (traits_type::eq_int_type(this->sgetc(), c)) {
            return c;
        }
        this->sbumpc();   // not c: back where it was
        return traits_type::eof();
    }
}
