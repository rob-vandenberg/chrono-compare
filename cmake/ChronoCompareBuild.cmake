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
# ChronoCompareBuild.cmake 0.0.18

# --- Version history ----------------------------------------------------
# v0.0.18: Warnings as errors only where asked: an older compiler warns of what cannot be
# v0.0.3: The sources of a folder, picked up
# v0.0.1: Initial release

# The build settings every target of our own shares: warnings treated as
# errors, so a clean build is checked by the build itself, and the
# sanitizer build when CHRONO_COMPARE_SANITIZE is on.

if(CHRONO_COMPARE_SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
    add_link_options(-fsanitize=address,undefined)
endif()

function(chrono_compare_strict_warnings target)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(CHRONO_COMPARE_WARNINGS_AS_ERRORS)
        target_compile_options(${target} PRIVATE -Werror)
    endif()
endfunction()

# Every source of the current folder and its sub-folders. The list is written
# to a file that is included, because Qt's code generator runs again when a
# list file of the folder changes, not when a source is merely picked up.
macro(chrono_compare_sources variable)
    file(GLOB_RECURSE ${variable} CONFIGURE_DEPENDS *.cpp *.h)
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/sources.cmake" CONTENT "set(${variable} \"${${variable}}\")\n")
    include("${CMAKE_CURRENT_BINARY_DIR}/sources.cmake")
endmacro()
