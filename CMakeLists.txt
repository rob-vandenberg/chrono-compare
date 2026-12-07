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

cmake_minimum_required(VERSION 3.21)

project(chrono-compare VERSION 0.4.45 LANGUAGES CXX)

# --- Version ------------------------------------------------------------
# CMakeLists.txt 0.4.45

# --- Version history ----------------------------------------------------
# v0.4.45: Version 0.4.45
# v0.4.44: Version 0.4.44
# v0.4.43: Version 0.4.43
# v0.4.42: Version 0.4.42
# v0.4.41: Version 0.4.41
# v0.4.40: Qt Network, for the update function
# v0.4.39: Version 0.4.39
# v0.3.38: Version 0.3.38
# v0.2.37: Version 0.2.37
# v0.2.36: Version 0.2.36
# v0.2.35: Version 0.2.35
# v0.2.34: Version 0.2.34
# v0.2.32: Version 0.2.32
# v0.2.31: Version 0.2.31
# v0.2.30: Version 0.2.30
# v0.2.29: Version 0.2.29
# v0.2.29: The libraries of packaging/libraries/build_libraries.sh
# v0.2.27: Version 0.2.27
# v0.2.26: Version 0.2.26
# v0.2.25: Version 0.2.25
# v0.0.18: Version 0.0.18
# v0.0.17: Version 0.0.17
# v0.0.16: Version 0.0.16
# v0.0.15: Version 0.0.15
# v0.0.14: Version 0.0.14
# v0.0.13: Version 0.0.13
# v0.0.12: Version 0.0.12
# v0.0.11: Version 0.0.11
# v0.0.10: Version 0.0.10
# v0.0.9: Version 0.0.9
# v0.0.8: Version 0.0.8
# v0.0.7: Version 0.0.7
# v0.0.6: Version 0.0.6
# v0.0.5: Version 0.0.5
# v0.0.4: Version 0.0.4
# v0.0.3: Version 0.0.3
# v0.0.2: Version 0.0.2
# v0.0.1: Initial release

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CHRONO_COMPARE_BUILD_TESTS "Build the tests (a release build leaves them out)" ON)
option(CHRONO_COMPARE_WARNINGS_AS_ERRORS "Treat warnings as errors (the release builder prints them only)" ON)
option(CHRONO_COMPARE_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Svg Concurrent DBus Network Test LinguistTools)
qt_standard_project_setup(REQUIRES 6.8)

include(cmake/ChronoCompareBuild.cmake)
include(cmake/ChronoCompareLibraries.cmake)
include(cmake/ChronoCompareTranslations.cmake)

add_subdirectory(src/tools)
add_subdirectory(src/core)
add_subdirectory(src/ui)
add_subdirectory(src/app)

if(CHRONO_COMPARE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
