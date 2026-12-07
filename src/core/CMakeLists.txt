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
# src/core/CMakeLists.txt 0.2.32

# --- Version history ----------------------------------------------------
# v0.2.32: curl, libssh2 and OpenSSL, and the registration numbers of cloud services
# v0.2.31: The libraries of archives
# v0.2.30: miniaudio and FAAD2
# v0.2.29: libarchive and libxls
# v0.0.3: The code generator looks again when a file is added
# v0.0.2: Every source file of the folder and its sub-folders is picked up by itself
# v0.0.1: Initial release

# The core: plain C++ with Qt Core only, no window code (D-010). Every source
# of this folder and its sub-folders belongs to it.
chrono_compare_sources(core_sources)
qt_add_library(chrono_compare_core STATIC ${core_sources})
target_include_directories(chrono_compare_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(chrono_compare_core PUBLIC Qt6::Core Qt6::Concurrent
    PRIVATE chrono_compare_libraries::archive chrono_compare_libraries::xls chrono_compare_libraries::wim
        chrono_compare_libraries::chm chrono_compare_libraries::sevenzip
        chrono_compare_libraries::miniaudio chrono_compare_libraries::faad
        chrono_compare_libraries::curl chrono_compare_libraries::ssh2 chrono_compare_libraries::ssl)
# What the program is registered under at the cloud services; without one, the service is shown as not available.
# Registered with it: Dropbox http://127.0.0.1:53127/ and OneDrive http://localhost:53127/ as the address to go back to.
set(CHRONO_COMPARE_DROPBOX_KEY "" CACHE STRING "The app key of this program at Dropbox")
set(CHRONO_COMPARE_ONEDRIVE_KEY "" CACHE STRING "The client ID of this program at OneDrive")
set_source_files_properties(remote/cloud_sign_in.cpp PROPERTIES COMPILE_DEFINITIONS
    "CHRONO_COMPARE_DROPBOX_KEY=\"${CHRONO_COMPARE_DROPBOX_KEY}\";CHRONO_COMPARE_ONEDRIVE_KEY=\"${CHRONO_COMPARE_ONEDRIVE_KEY}\"")
# The one place the version lives is the project() line (CPP-2).
target_compile_definitions(chrono_compare_core PRIVATE CHRONO_COMPARE_VERSION="${PROJECT_VERSION}")
chrono_compare_strict_warnings(chrono_compare_core)
