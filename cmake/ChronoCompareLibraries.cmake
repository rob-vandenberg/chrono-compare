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
# ChronoCompareLibraries.cmake 0.4.40

# --- Version history ----------------------------------------------------
# v0.4.40: build_libraries.sh moved to packaging/builder
# v0.2.29: Initial release

# The libraries packaging/builder/build_libraries.sh has built, as targets to
# link statically. Nothing is fetched here.

set(CHRONO_COMPARE_LIBRARIES "${PROJECT_SOURCE_DIR}/build-libraries" CACHE PATH
    "Where packaging/builder/build_libraries.sh put its libraries")

# chrono_compare_library(<target> <file> [targets and system libraries it needs])
function(chrono_compare_library target file)
    set(library "${CHRONO_COMPARE_LIBRARIES}/lib/${file}")
    if(NOT EXISTS "${library}")
        message(FATAL_ERROR
            "${library} is missing. Build the libraries once with\n"
            "  packaging/builder/build_libraries.sh \"${CHRONO_COMPARE_LIBRARIES}\"\n"
            "or name the folder that has them with -DCHRONO_COMPARE_LIBRARIES=<folder>.")
    endif()
    add_library(chrono_compare_libraries::${target} STATIC IMPORTED GLOBAL)
    # A library of the system that is loaded into the program must never find these functions as its own.
    set_target_properties(chrono_compare_libraries::${target} PROPERTIES
        IMPORTED_LOCATION "${library}"
        INTERFACE_INCLUDE_DIRECTORIES "${CHRONO_COMPARE_LIBRARIES}/include"
        INTERFACE_LINK_OPTIONS "LINKER:--exclude-libs,${file}"
        INTERFACE_LINK_LIBRARIES "${ARGN}")
endfunction()

find_package(Threads REQUIRED)
set(system_libraries Threads::Threads ${CMAKE_DL_LIBS})
chrono_compare_library(zlib libz.a)
chrono_compare_library(bzip2 libbz2.a)
chrono_compare_library(lzma liblzma.a ${system_libraries})
chrono_compare_library(zstd libzstd.a ${system_libraries})
chrono_compare_library(crypto libcrypto.a ${system_libraries})
chrono_compare_library(ssl libssl.a chrono_compare_libraries::crypto)
chrono_compare_library(archive libarchive.a chrono_compare_libraries::crypto chrono_compare_libraries::zlib
    chrono_compare_libraries::bzip2 chrono_compare_libraries::lzma chrono_compare_libraries::zstd)
chrono_compare_library(wim libwim.a ${system_libraries})
chrono_compare_library(chm libchm.a ${system_libraries})
chrono_compare_library(ssh2 libssh2.a chrono_compare_libraries::ssl chrono_compare_libraries::zlib)
chrono_compare_library(curl libcurl.a chrono_compare_libraries::ssh2 chrono_compare_libraries::ssl
    chrono_compare_libraries::zlib ${system_libraries})
set_target_properties(chrono_compare_libraries::curl PROPERTIES INTERFACE_COMPILE_DEFINITIONS CURL_STATICLIB)
chrono_compare_library(miniaudio libminiaudio.a ${system_libraries} m)
# As the library was built: they decide what miniaudio.h holds.
set_target_properties(chrono_compare_libraries::miniaudio PROPERTIES INTERFACE_COMPILE_DEFINITIONS
    "MA_NO_ENCODING;MA_NO_WAV;MA_NO_GENERATION;MA_NO_RESOURCE_MANAGER;MA_NO_NODE_GRAPH;MA_NO_ENGINE;MA_ENABLE_ONLY_SPECIFIC_BACKENDS;MA_ENABLE_PULSEAUDIO;MA_ENABLE_ALSA;MA_ENABLE_NULL")
chrono_compare_library(faad libfaad.a m)
chrono_compare_library(xls libxlsreader.a)
chrono_compare_library(sevenzip libsevenzip.a ${system_libraries})
set_target_properties(chrono_compare_libraries::sevenzip PROPERTIES INTERFACE_INCLUDE_DIRECTORIES
    "${CHRONO_COMPARE_LIBRARIES}/include/sevenzip")
