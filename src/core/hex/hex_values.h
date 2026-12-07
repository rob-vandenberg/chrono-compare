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

#include <QByteArray>
#include <QString>

// --- Version ------------------------------------------------------------
// hex_values.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// What the bytes at the cursor can mean.
enum class HexValue { Byte, TwoBytes, FourBytes, FloatingSingle, FloatingDouble };

constexpr qsizetype longestHexValue = 8;

// Empty when there are too few bytes.
QString hexValueText(HexValue value, const QByteArray& bytes, bool littleEndian);
// In capitals, at least eight digits.
QString hexAddress(qint64 offset, int digits = 8);

} // namespace chrono_compare
