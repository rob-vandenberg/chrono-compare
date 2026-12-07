// SPDX-License-Identifier: AGPL-3.0-only
//
// Chrono Compare, a program that compares and merges files and folders.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
//
// This program is free software: you can redistribute it and/or modify it
// under the terms of the GNU Affero General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero
// General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "formats/file_format_list.h"

#include <functional>

// --- Version ------------------------------------------------------------
// hex_formats.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// Where the Hex Compare takes the file formats from; the built-in ones until the program sets it.
using HexFormatProvider = std::function<FileFormatList()>;
void setHexFormatProvider(HexFormatProvider provider);
FileFormatList hexFileFormats();

} // namespace chrono_compare
