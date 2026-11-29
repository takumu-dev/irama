# SPDX-FileCopyrightText: 2026 takumu-dev
# SPDX-License-Identifier: GPL-3.0-or-later

# Irama Studio: the static library irama_studio_core, which holds all of Studio but main() and which
# Studio's tests link too, and the executable irama-studio. It draws Dear ImGui through SDL_GPU, so
# on Linux it needs a Vulkan driver.

find_package(SDL3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(inter CONFIG REQUIRED)
find_package(jetbrains-mono CONFIG REQUIRED)
find_package(Threads REQUIRED)
# miniaudio is a single header, with no CMake package of its own.
find_path(MINIAUDIO_INCLUDE_DIR miniaudio.h REQUIRED)

# The fonts are compiled into Studio, so there is no file to find beside the executable. Each is
# written into a generated source as the function irama_studio::<function> that ui/fonts.hpp
# declares, and the source is added to font_sources.
set(embed_file "${PROJECT_SOURCE_DIR}/cmake/embed_file.cmake")
set(font_sources "")
function(irama_embed_font function file)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/${function}.cpp")
    add_custom_command(
        OUTPUT "${source}"
        COMMAND "${CMAKE_COMMAND}"
            "-DINPUT=${file}"
            "-DOUTPUT=${source}"
            -DHEADER=ui/fonts.hpp
            "-DFUNCTION=irama_studio::${function}"
            -P "${embed_file}"
        DEPENDS "${file}" "${embed_file}"
        COMMENT "Embedding ${function}"
        VERBATIM
    )
    set(font_sources ${font_sources} "${source}" PARENT_SCOPE)
endfunction()
irama_embed_font(inter_regular_ttf "${INTER_REGULAR_TTF}")
irama_embed_font(jetbrains_mono_medium_ttf "${JETBRAINS_MONO_MEDIUM_TTF}")
# A list of bytes gives clang-tidy nothing to check, and takes it long to read.
set_source_files_properties(${font_sources} PROPERTIES SKIP_LINTING ON)

# miniaudio's implementation is a header too: it gives clang-tidy nothing of Irama's to check.
set_source_files_properties(src/audio/miniaudio.cpp PROPERTIES SKIP_LINTING ON)

add_library(irama_studio_core STATIC
    src/app/application.cpp
    src/app/config_files.cpp
    src/app/current_instrument.cpp
    src/app/options.cpp
    src/app/sequence_actions.cpp
    src/app/settings.cpp
    src/app/shortcut_actions.cpp
    src/app/song_editor.cpp
    src/audio/audio_device.cpp
    src/audio/audio_engine.cpp
    src/audio/create_player.cpp
    src/audio/device_choice.cpp
    src/audio/miniaudio.cpp
    src/audio/sent_song.cpp
    src/doc/changed_parts.cpp
    src/doc/document.cpp
    src/doc/edit_scope.cpp
    src/doc/edits.cpp
    src/doc/limits.cpp
    src/doc/part_copies.cpp
    src/doc/sequence_edits.cpp
    src/doc/undo_history.cpp
    src/input/chord.cpp
    src/input/key_map.cpp
    src/input/key_router.cpp
    src/input/note_keys.cpp
    src/input/shortcut_table.cpp
    src/pattern/grid_fields.cpp
    src/pattern/grid_layout.cpp
    src/pattern/pattern_editor.cpp
    src/ui/fonts.cpp
    src/ui/param_text.cpp
    src/ui/theme.cpp
    src/views/about.cpp
    src/views/audio_window.cpp
    src/views/instrument_layout.cpp
    src/views/instrument_window.cpp
    src/views/instruments_window.cpp
    src/views/pattern_window.cpp
    src/views/sequence_window.cpp
    src/views/status_bar.cpp
    src/views/workspace.cpp
    ${font_sources}
)
target_include_directories(irama_studio_core PUBLIC src)
target_include_directories(irama_studio_core SYSTEM PRIVATE "${MINIAUDIO_INCLUDE_DIR}")
# miniaudio loads each backend's library at run time, and runs its devices on threads of its own.
target_link_libraries(irama_studio_core
    PUBLIC irama::engine SDL3::SDL3 imgui::imgui
    PRIVATE Threads::Threads ${CMAKE_DL_LIBS}
)
target_compile_definitions(irama_studio_core PRIVATE IRAMA_VERSION_STRING="${PROJECT_VERSION}")
irama_target_conventions(irama_studio_core)

add_executable(irama-studio src/main.cpp)
target_link_libraries(irama-studio PRIVATE irama_studio_core)
irama_target_conventions(irama-studio)
