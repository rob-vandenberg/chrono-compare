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

#include "hex/hex_alignment.h"

// --- Version ------------------------------------------------------------
// hex_comparison.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// The stretch of both sides that is compared.
struct HexWindow
{
    qint64 leftStart = 0;
    qint64 leftEnd = 0;
    qint64 rightStart = 0;
    qint64 rightEnd = 0;
};

// The ranges count from the start of the window. Not for the GUI thread.
ByteComparison compareHexContents(const HexContent& left, const HexContent& right, const HexWindow& window,
                                  ByteAlignment alignment, const CompareControl& control);

} // namespace chrono_compare
