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

#include "hex/hex_colors.h"

#include <QPalette>

// --- Version ------------------------------------------------------------
// hex_colors.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

HexColors lightColors()
{
    return {.text = QColor(Qt::black),
            .background = QColor(0xffffff),
            .addressText = QColor(0x707070),
            .addressBackground = QColor(0xf0f0f0),
            .differenceText = QColor(0xf00000),
            .differenceBackground = QColor(0xffe6e6),
            .gap = QColor(0xb3b3b3),
            .endOfFile = QColor(0xe4e4e4),
            .selection = QColor(0xa8c8f0),
            .cursor = QColor(0x00f0f0),
            .breakLine = QColor(0x606060),
            .beyond = QColor(0xf0f0f0),
            .thumbnailDifference = QColor(0xff5a5a),
            .thumbnailView = QColor(0x404040)};
}

HexColors darkColors()
{
    return {.text = QColor(0xd8dbe0),
            .background = QColor(0x1e2126),
            .addressText = QColor(0x8d939c),
            .addressBackground = QColor(0x2a2e34),
            .differenceText = QColor(0xff8080),
            .differenceBackground = QColor(0x47282c),
            .gap = QColor(0x565c65),
            .endOfFile = QColor(0x30353c),
            .selection = QColor(0x2f5688),
            .cursor = QColor(0x0f7478),
            .breakLine = QColor(0xa0a6ae),
            .beyond = QColor(0x2a2e34),
            .thumbnailDifference = QColor(0xc85050),
            .thumbnailView = QColor(0xc0c6ce)};
}

} // namespace

HexColors HexColors::forPalette(const QPalette& palette)
{
    const bool isDark = palette.color(QPalette::Base).lightness() < palette.color(QPalette::Text).lightness();
    return isDark ? darkColors() : lightColors();
}

} // namespace chrono_compare
