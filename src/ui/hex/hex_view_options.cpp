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

#include "hex/hex_view_options.h"

#include <QSettings>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_view_options.cpp 0.0.14

// --- Version history ----------------------------------------------------
// v0.0.14: The backup settings are read by their own file
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

const QString bytesPerRowKey = QStringLiteral("hex-compare/bytes-per-row");
const QString bytesPerGroupKey = QStringLiteral("hex-compare/bytes-per-group");
const QString showAddressesKey = QStringLiteral("hex-compare/show-addresses");
const QString sideBySideKey = QStringLiteral("hex-compare/side-by-side");
const QString showThumbnailKey = QStringLiteral("hex-compare/show-thumbnail");
const QString showFileInfoKey = QStringLiteral("hex-compare/show-file-info");
const QString fontFamilyKey = QStringLiteral("hex-compare/font-family");
const QString fontSizeKey = QStringLiteral("hex-compare/font-size");
const QString cornerKey = QStringLiteral("hex-compare/corner");

} // namespace

QFont HexViewOptions::font() const
{
    QFont font(fontFamily.isEmpty() ? QStringLiteral("Noto Sans Mono") : fontFamily, fontSize);
    font.setStyleHint(QFont::Monospace);
    return font;
}

HexViewOptions HexViewOptions::load(const QSettings& settings)
{
    HexViewOptions options;
    const auto number = [&settings](const QString& key, int standard, int least, int most) {
        return std::clamp(settings.value(key, standard).toInt(), least, most);
    };
    options.bytesPerRow = number(bytesPerRowKey, options.bytesPerRow, 0, 256);
    options.bytesPerGroup = number(bytesPerGroupKey, options.bytesPerGroup, 0, 256);
    options.showAddresses = settings.value(showAddressesKey, options.showAddresses).toBool();
    options.sideBySide = settings.value(sideBySideKey, options.sideBySide).toBool();
    options.showThumbnail = settings.value(showThumbnailKey, options.showThumbnail).toBool();
    options.showFileInfo = settings.value(showFileInfoKey, options.showFileInfo).toBool();
    options.fontFamily = settings.value(fontFamilyKey).toString();
    options.fontSize = number(fontSizeKey, options.fontSize, 5, 48);
    options.corner = number(cornerKey, options.corner, 0, 10);
    return options;
}

void HexViewOptions::save(QSettings& settings) const
{
    settings.setValue(bytesPerRowKey, bytesPerRow);
    settings.setValue(bytesPerGroupKey, bytesPerGroup);
    settings.setValue(showAddressesKey, showAddresses);
    settings.setValue(sideBySideKey, sideBySide);
    settings.setValue(showThumbnailKey, showThumbnail);
    settings.setValue(showFileInfoKey, showFileInfo);
    settings.setValue(fontFamilyKey, fontFamily);
    settings.setValue(fontSizeKey, fontSize);
    settings.setValue(cornerKey, corner);
}

} // namespace chrono_compare
