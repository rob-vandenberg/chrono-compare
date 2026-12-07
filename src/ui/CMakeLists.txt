# SPDX-License-Identifier: AGPL-3.0-only
#
# Chrono Compare, a program that compares and merges files and folders.
# Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
#
# This program is free software: you can redistribute it and/or modify it
# under the terms of the GNU Affero General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero
# General Public License for more details.
#
# You should have received a copy of the GNU Affero General Public License
# along with this program. If not, see <https://www.gnu.org/licenses/>.

# --- Version ------------------------------------------------------------
# src/ui/CMakeLists.txt 0.4.47

# --- Version history ----------------------------------------------------
# v0.4.47: The About box reads the installed LICENSE, no longer a resource; a development build reads the project's
# v0.4.40: Qt Network, for the update function; the LICENSE as a resource, for the About window
# v0.1.21: Two sets of icons
# v0.1.20: Qt D-Bus, for network places
# v0.0.5: An object library, so that files that only register themselves are linked
# v0.0.2: Every source file of the folder and its sub-folders is picked up by itself
# v0.0.1: Initial release

# The windows, in Qt Widgets (D-002). They only call the core. Every source of
# this folder and its sub-folders belongs to it.
chrono_compare_sources(ui_sources)
# Objects, not an archive: a session type that only registers itself from its
# own file would be left out of an archive by the linker.
qt_add_library(chrono_compare_ui OBJECT ${ui_sources})
target_include_directories(chrono_compare_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(chrono_compare_ui PUBLIC chrono_compare_core Qt6::Widgets Qt6::Svg Qt6::DBus Qt6::Network)
# The About box's licence when the program does not run from the package (a development build).
target_compile_definitions(chrono_compare_ui PRIVATE CHRONO_COMPARE_SOURCE_LICENSE="${PROJECT_SOURCE_DIR}/LICENSE")
# The two sets of icons, the program's own icon and the fonts (D-029). .gitignore names every image.
file(GLOB light_icons CONFIGURE_DEPENDS RELATIVE ${PROJECT_SOURCE_DIR}/art/icons-light
    ${PROJECT_SOURCE_DIR}/art/icons-light/*.svg)
file(GLOB dark_icons CONFIGURE_DEPENDS RELATIVE ${PROJECT_SOURCE_DIR}/art/icons-dark
    ${PROJECT_SOURCE_DIR}/art/icons-dark/*.svg)
set(only_light ${light_icons})
set(only_dark ${dark_icons})
list(REMOVE_ITEM only_light ${dark_icons})
list(REMOVE_ITEM only_dark ${light_icons})
if(only_light OR only_dark)
    message(FATAL_ERROR "Icons that are in one set only. Not in art/icons-dark: ${only_light}. "
                        "Not in art/icons-light: ${only_dark}.")
endif()
file(GLOB art_files CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/art/icons-light/*.svg
    ${PROJECT_SOURCE_DIR}/art/icons-dark/*.svg)
list(APPEND art_files ${PROJECT_SOURCE_DIR}/art/chrono-compare.svg)
qt_add_resources(chrono_compare_ui chrono_compare_assets
    PREFIX "/"
    BASE "${PROJECT_SOURCE_DIR}"
    FILES
        ${art_files}
        "${PROJECT_SOURCE_DIR}/fonts/NotoSans-Regular.ttf"
        "${PROJECT_SOURCE_DIR}/fonts/NotoSans-Bold.ttf"
        "${PROJECT_SOURCE_DIR}/fonts/NotoSansMono-Regular.ttf"
)
chrono_compare_strict_warnings(chrono_compare_ui)
