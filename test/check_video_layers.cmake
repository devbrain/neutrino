# Guard: the video module's directories depend only downward.
#
#   cmake -DROOT=<repo> [-DMODE=warn|fail] -P check_video_layers.cmake
#
# The directories of include/neutrino/video/ and src/neutrino/video/, lowest first:
#
#   (root)    value types (color, blend_mode, flip_mode, alpha_mode, line_style, anchor), device.hh;
#             in src also the draw-failure counter, fullscreen, the window accessor and the SDL mappings (sdl/)
#   image     CPU pixels
#   texture   GPU pixels
#   atlas     pictures packed into pages, and their upload
#   painter   the painter state, the draw calls, layers and the compositor
#   text, sprite   side by side: neither includes the other
#   world, canvas   side by side: tile-world rendering and the old sprite layer it draws with (until
#             the world's refactor); CPU pixels drawn by the program and shown through the painter
#
# A file may include its own directory and the ones below it. The umbrella headers at the root
# (video/<dir>.hh) and their definitions (video/<dir>.cc) belong to the directory they are
# named after. Same-directory includes without a path are not checked.
#
# MODE=warn (default) reports and passes; MODE=fail fails when anything is flagged.

if(NOT ROOT)
    message(FATAL_ERROR "check_video_layers: pass -DROOT=<repository root>")
endif()
if(NOT MODE)
    set(MODE warn)
endif()

set(rank_root 0)
set(rank_image 1)
set(rank_texture 2)
set(rank_atlas 3)
set(rank_painter 4)
set(rank_text 5)
set(rank_sprite 5)
set(rank_world 6)
set(rank_canvas 6)
set(dirs image texture atlas painter text sprite world canvas)

# Known exceptions, "<file relative to ROOT> -> <included path>", each with its reason.
set(allowed
    # The internal unregister_atlas() refuses to drop an atlas an old sprite sheet still uses;
    # the old sprite layer lives in world/ and goes with the world's refactor.
    "src/neutrino/video/atlas/atlas.cc -> video/world/sprites_manager.hh"
)

# group_of(<path below video/> <out>): the directory a path belongs to.
function(group_of rel out)
    if(rel MATCHES "^([a-z_]+)/")
        set(group "${CMAKE_MATCH_1}")
        if(group STREQUAL "sdl")
            set(group root)
        endif()
    elseif(rel MATCHES "^([a-z_]+)\\.(hh|cc)$" AND CMAKE_MATCH_1 IN_LIST dirs)
        set(group "${CMAKE_MATCH_1}")      # an umbrella, or its definitions
    else()
        set(group root)
    endif()
    if(NOT DEFINED rank_${group})
        message(FATAL_ERROR "check_video_layers: no rank for directory '${group}' (${rel}); add it")
    endif()
    set(${out} "${group}" PARENT_SCOPE)
endfunction()

set(total 0)
set(report "")
foreach(tree IN ITEMS include/neutrino/video src/neutrino/video)
    file(GLOB_RECURSE files "${ROOT}/${tree}/*.hh" "${ROOT}/${tree}/*.cc")
    foreach(file IN LISTS files)
        file(RELATIVE_PATH rel_file "${ROOT}" "${file}")
        file(RELATIVE_PATH below "${ROOT}/${tree}" "${file}")
        group_of("${below}" from)
        file(STRINGS "${file}" lines REGEX "^[ \t]*#[ \t]*include")
        foreach(line IN LISTS lines)
            if(NOT line MATCHES "#[ \t]*include[ \t]*[<\"](neutrino/)?video/([^>\"]+)[>\"]")
                continue()
            endif()
            set(target "${CMAKE_MATCH_2}")
            group_of("${target}" to)
            if(from STREQUAL to)
                continue()
            endif()
            if(rank_${to} LESS rank_${from})
                continue()
            endif()
            if("${rel_file} -> video/${target}" IN_LIST allowed)
                continue()
            endif()
            string(APPEND report "  ${rel_file} (${from}) includes video/${target} (${to})\n")
            math(EXPR total "${total} + 1")
        endforeach()
    endforeach()
endforeach()

if(total GREATER 0)
    set(msg "check_video_layers: ${total} include(s) against the video layer order:\n${report}")
    if(MODE STREQUAL "fail")
        message(FATAL_ERROR "${msg}")
    endif()
    message(WARNING "${msg}")
else()
    message(STATUS "check_video_layers: every video include points downward")
endif()
