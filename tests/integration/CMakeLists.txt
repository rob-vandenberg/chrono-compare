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
# tests/integration/CMakeLists.txt 0.2.31

# --- Version history ----------------------------------------------------
# v0.2.31: libarchive, for the test that makes archives
# v0.2.29: libarchive, for the test that makes spreadsheets
# v0.0.19: The test of the file manager menu starts the program itself
# v0.0.2: Every source file of the folder and its sub-folders is picked up by itself
# v0.0.1: Initial release

# Every test_*.cpp here is one test of the windows.
file(GLOB integration_tests CONFIGURE_DEPENDS test_*.cpp)
foreach(source IN LISTS integration_tests)
    get_filename_component(name "${source}" NAME_WE)
    qt_add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE chrono_compare_ui Qt6::Test)
    chrono_compare_strict_warnings(${name})
    chrono_compare_add_test(${name})
endforeach()

target_compile_definitions(test_file_manager_menu PRIVATE
    CHRONO_COMPARE_PROGRAM="$<TARGET_FILE:chrono-compare>"
    CHRONO_COMPARE_PACKAGING="${PROJECT_SOURCE_DIR}/packaging")
add_dependencies(test_file_manager_menu chrono-compare)

# It makes its spreadsheets itself.
target_link_libraries(test_table_compare PRIVATE chrono_compare_libraries::archive)
target_link_libraries(test_archives_in_views PRIVATE chrono_compare_libraries::archive)
