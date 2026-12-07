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

#include "hex/hex_formats.h"

// --- Version ------------------------------------------------------------
// hex_formats.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

HexFormatProvider& currentProvider()
{
    static HexFormatProvider provider = defaultFileFormats;
    return provider;
}

} // namespace

void setHexFormatProvider(HexFormatProvider provider)
{
    currentProvider() = std::move(provider);
}

FileFormatList hexFileFormats()
{
    return currentProvider()();
}

} // namespace chrono_compare
