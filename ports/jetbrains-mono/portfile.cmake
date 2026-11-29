# SPDX-FileCopyrightText: 2026 takumu-dev
# SPDX-License-Identifier: Zlib

# JetBrains Mono Medium, the static TTF from the release's archive, and its licence. vcpkg has no
# port for it. A font is data, the same for every build type, so the port installs it once, beside
# a CMake package that gives its path:
#
#   find_package(jetbrains-mono CONFIG REQUIRED)  sets JETBRAINS_MONO_MEDIUM_TTF
set(VCPKG_BUILD_TYPE release)
set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)

vcpkg_download_distfile(ARCHIVE
    URLS "https://github.com/JetBrains/JetBrainsMono/releases/download/v${VERSION}/JetBrainsMono-${VERSION}.zip"
    FILENAME "jetbrains-mono-${VERSION}.zip"
    SHA512 1889354a5ab1b20a523eccd67686dd6c5aea550a7e9b84d0301b1dac9193c4dde4b6bdac3892bf10603dc0c5f13f2e68363c70c294cc123b91196901f793bdab
)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}" NO_REMOVE_ONE_LEVEL)

file(INSTALL "${SOURCE_PATH}/fonts/ttf/JetBrainsMono-Medium.ttf"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}"
)
file(WRITE "${CURRENT_PACKAGES_DIR}/share/${PORT}/${PORT}-config.cmake"
    "set(JETBRAINS_MONO_MEDIUM_TTF \"\${CMAKE_CURRENT_LIST_DIR}/JetBrainsMono-Medium.ttf\")\n"
)
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/OFL.txt")
