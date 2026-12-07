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
# src/app/CMakeLists.txt 0.0.1

# --- Version history ----------------------------------------------------
# v0.0.1: Initial release

qt_add_executable(chrono-compare
    main.cpp
)
target_link_libraries(chrono-compare PRIVATE chrono_compare_ui)
chrono_compare_strict_warnings(chrono-compare)
add_dependencies(chrono-compare chrono_compare_icons)

install(TARGETS chrono-compare RUNTIME DESTINATION .)
chrono_compare_add_translations(chrono-compare)
