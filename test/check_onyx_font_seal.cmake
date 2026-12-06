# Guard: programs built on neutrino never use onyx_font directly.
#
#   cmake -DROOT=<repo> [-DMODE=warn|fail] -P check_onyx_font_seal.cmake
#
# neutrino owns the font vocabulary (font_plan.md: fonts, draw_text, render_text, text_mask);
# onyx_font is reached only through neutrino's plugin point, neutrino::bitmap_font_decoder. Since
# neutrino links onyx_font PUBLIC (font.hh needs the decoder type), the build itself would let any
# program include onyx_font's headers; this check does not.
#
# Scanned: games/, demos/, tutorials/ and examples/ -- their C++ sources and CMake files. Any line
# naming onyx_font is flagged, except in the files allowed below.
#
# Allowed:
#   games/ke/ke_collage.cc  an offline tool, a plain main() without an application, so it cannot
#                           register a font; it draws its labels from onyx_font's BIOS font
#                           (agreed 2026-12-06, font_plan.md FM3 item 4)
#
# MODE=warn (default) reports and passes; MODE=fail fails when anything is flagged.

if(NOT ROOT)
    message(FATAL_ERROR "check_onyx_font_seal: pass -DROOT=<repository root>")
endif()
if(NOT MODE)
    set(MODE warn)
endif()

set(allowed
    "games/ke/ke_collage.cc")

set(files "")
foreach(dir IN ITEMS games demos tutorials examples)
    file(GLOB_RECURSE found
         "${ROOT}/${dir}/*.cc" "${ROOT}/${dir}/*.cpp" "${ROOT}/${dir}/*.hh" "${ROOT}/${dir}/*.h"
         "${ROOT}/${dir}/*.hpp" "${ROOT}/${dir}/*CMakeLists.txt" "${ROOT}/${dir}/*.cmake")
    list(APPEND files ${found})
endforeach()

set(total 0)
set(report "")
foreach(file IN LISTS files)
    file(RELATIVE_PATH rel "${ROOT}" "${file}")
    if(rel IN_LIST allowed)
        continue()
    endif()
    # Split into lines ourselves, as check_sdlpp_seal.cmake does: a C++ line's ';' and '[' / ']'
    # would otherwise act as CMake list syntax.
    file(READ "${file}" content)
    string(REPLACE ";" "<semi>" content "${content}")
    string(REPLACE "[" "<lb>" content "${content}")
    string(REPLACE "]" "<rb>" content "${content}")
    string(REPLACE "\n" ";" lines "${content}")
    set(count 0)
    foreach(line IN LISTS lines)
        if(line MATCHES "onyx_font")
            math(EXPR count "${count} + 1")
        endif()
    endforeach()
    if(count GREATER 0)
        string(APPEND report "  ${count}\t${rel}\n")
        math(EXPR total "${total} + ${count}")
    endif()
endforeach()

if(total EQUAL 0)
    message(STATUS "onyx_font seal: clean")
    return()
endif()

set(summary "onyx_font seal: ${total} line(s) name onyx_font outside neutrino -- use neutrino's fonts, draw_text, render_text or text_mask\n${report}")
if(MODE STREQUAL "fail")
    message(FATAL_ERROR "${summary}")
else()
    message(WARNING "${summary}")
endif()
