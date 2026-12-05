//
// Created by igor on 04/12/2026.
//

#include <neutrino/video/atlas/picture_loader.hh>
#include <neutrino/video/image/image_loader.hh>

namespace neutrino {
    atlas_address load_picture(const std::filesystem::path& path, atlas_texture_format format,
                               texture_filter filter) {
        return {register_atlas(build_atlas(load_image(path)), format, filter), 0};
    }

    atlas_address load_picture(std::span <const std::uint8_t> bytes, atlas_texture_format format,
                               texture_filter filter) {
        return {register_atlas(build_atlas(load_image(bytes)), format, filter), 0};
    }
}
