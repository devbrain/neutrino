//
// Created by igor on 04/12/2026.
//

#include <neutrino/video/atlas/picture_loader.hh>
#include <neutrino/video/image/image_loader.hh>

#include <memory>
#include <system_error>
#include <vector>

#include "video/texture/texture_record.hh"

namespace neutrino {
    atlas_address load_picture(const std::filesystem::path& path, atlas_texture_format format,
                               texture_filter filter, std::source_location where) {
        // Read again after a device reset: from the same file, wherever the working directory
        // is by then.
        std::error_code ec;
        auto absolute = std::filesystem::absolute(path, ec);
        if (ec) {
            absolute = path;
        }
        atlas_producer producer = [absolute] { return build_atlas(load_image(absolute)); };
        return {register_atlas(build_atlas(load_image(path)), format, filter, std::move(producer), where), 0};
    }

    atlas_address load_picture(std::span <const std::uint8_t> bytes, atlas_texture_format format,
                               texture_filter filter, std::source_location where) {
        // Decoded again after a device reset, from a copy: the caller's bytes are only borrowed.
        // Under texture_loss_policy::abend no reset is survived, so nothing is kept.
        atlas_producer producer;
        if (detail::get_texture_loss_policy() != texture_loss_policy::abend) {
            auto kept = std::make_shared <const std::vector <std::uint8_t>>(bytes.begin(), bytes.end());
            producer = [kept] { return build_atlas(load_image(std::span <const std::uint8_t>(*kept))); };
        }
        return {register_atlas(build_atlas(load_image(bytes)), format, filter, std::move(producer), where), 0};
    }
}
