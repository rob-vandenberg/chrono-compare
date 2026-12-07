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

#include "mediacompare/media_view_options.h"

#include "settings/program_scale.h"

#include <QSettings>

#include <algorithm>

// --- Version ------------------------------------------------------------
// media_view_options.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

const QString sideBySideKey = QStringLiteral("media-compare/side-by-side");
const QString showDetailsKey = QStringLiteral("media-compare/show-details");
const QString showFileInfoKey = QStringLiteral("media-compare/show-file-info");
const QString whitespaceKey = QStringLiteral("media-compare/visible-whitespace");
const QString ignoreKey = QStringLiteral("media-compare/ignore-unimportant");
const QString fontFamilyKey = QStringLiteral("media-compare/font-family");
const QString fontSizeKey = QStringLiteral("media-compare/font-size");

} // namespace

QFont MediaViewOptions::font() const
{
    QFont font = programFontAtFullSize();
    if (!fontFamily.isEmpty()) {
        font.setFamily(fontFamily);
    }
    if (fontSize > 0) {
        font.setPointSize(fontSize);
    }
    return font;
}

void MediaViewOptions::setFont(const QFont& font)
{
    const QFont own = programFontAtFullSize();
    const int size = font.pointSize();
    fontFamily = font.family() == own.family() ? QString() : font.family();
    fontSize = size == own.pointSize() || size <= 0 ? 0 : std::clamp(size, smallestMediaFont, largestMediaFont);
}

MediaViewOptions MediaViewOptions::load(const QSettings& settings)
{
    MediaViewOptions options;
    const auto flag = [&settings](const QString& key, bool& value) { value = settings.value(key, value).toBool(); };
    flag(sideBySideKey, options.sideBySide);
    flag(showDetailsKey, options.showDetails);
    flag(showFileInfoKey, options.showFileInfo);
    flag(whitespaceKey, options.visibleWhitespace);
    flag(ignoreKey, options.ignoreUnimportant);
    options.fontFamily = settings.value(fontFamilyKey).toString();
    const int size = settings.value(fontSizeKey, 0).toInt();
    options.fontSize = size <= 0 ? 0 : std::clamp(size, smallestMediaFont, largestMediaFont);
    return options;
}

void MediaViewOptions::save(QSettings& settings) const
{
    settings.setValue(sideBySideKey, sideBySide);
    settings.setValue(showDetailsKey, showDetails);
    settings.setValue(showFileInfoKey, showFileInfo);
    settings.setValue(whitespaceKey, visibleWhitespace);
    settings.setValue(ignoreKey, ignoreUnimportant);
    settings.setValue(fontFamilyKey, fontFamily);
    settings.setValue(fontSizeKey, fontSize);
}

} // namespace chrono_compare
