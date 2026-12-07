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

#include "compare/byte_comparison.h"

#include <QJsonObject>
#include <QString>

// --- Version ------------------------------------------------------------
// hex_settings.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// What a Hex Compare session remembers besides its files.
struct HexSettings
{
    bool leftEditingDisabled = false;
    bool rightEditingDisabled = false;
    QString description{};
    QString leftFormat{};  // the id of a file format; empty: detected
    QString rightFormat{};
    bool sameFormat = true; // the right one is the left one
    ByteAlignment alignment = ByteAlignment::Complete;
    int memoryLimit = 2; // megabytes; files up to this size are read as a whole

    bool operator==(const HexSettings& other) const = default;

    QJsonObject toJson() const;
    // What is missing or makes no sense is the default.
    static HexSettings fromJson(const QJsonObject& object);
};

} // namespace chrono_compare
