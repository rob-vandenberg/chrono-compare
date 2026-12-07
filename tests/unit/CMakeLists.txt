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
# tests/unit/CMakeLists.txt 0.2.32

# --- Version history ----------------------------------------------------
# v0.2.32: The small FTP server of the remote services
# v0.2.31: libarchive, for the tests that make archives
# v0.2.29: libarchive, for the test that makes spreadsheets
# v0.0.2: Every source file of the folder and its sub-folders is picked up by itself
# v0.0.1: Initial release

# Every test_*.cpp here is one test of the core.
file(GLOB unit_tests CONFIGURE_DEPENDS test_*.cpp)
foreach(source IN LISTS unit_tests)
    get_filename_component(name "${source}" NAME_WE)
    qt_add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE chrono_compare_core Qt6::Test)
    target_compile_definitions(${name} PRIVATE CHRONO_COMPARE_PROJECT_VERSION="${PROJECT_VERSION}")
    chrono_compare_strict_warnings(${name})
    chrono_compare_add_test(${name})
endforeach()

# They make their spreadsheets and archives themselves.
foreach(name test_spreadsheet_source test_archives test_snapshots)
    target_link_libraries(${name} PRIVATE chrono_compare_libraries::archive)
endforeach()

target_sources(test_remote_services PRIVATE small_ftp_server.cpp)
target_link_libraries(test_remote_services PRIVATE chrono_compare_libraries::curl)
