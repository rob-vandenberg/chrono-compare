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

#include "picturecompare/picture_view_options.h"

#include "settings/program_scale.h"

#include <QSettings>

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_view_options.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

const QString showFileInfoKey = QStringLiteral("picture-compare/show-file-info");
const QString shadedKey = QStringLiteral("picture-compare/shaded");
const QString whitespaceKey = QStringLiteral("picture-compare/visible-whitespace");
const QString fontFamilyKey = QStringLiteral("picture-compare/font-family");
const QString fontSizeKey = QStringLiteral("picture-compare/font-size");

} // namespace

QFont PictureViewOptions::font() const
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

PictureViewOptions PictureViewOptions::load(const QSettings& settings)
{
    PictureViewOptions options;
    options.showFileInfo = settings.value(showFileInfoKey, options.showFileInfo).toBool();
    options.isShaded = settings.value(shadedKey, options.isShaded).toBool();
    options.visibleWhitespace = settings.value(whitespaceKey, options.visibleWhitespace).toBool();
    options.fontFamily = settings.value(fontFamilyKey).toString();
    options.fontSize = std::clamp(settings.value(fontSizeKey, 0).toInt(), 0, 48);
    return options;
}

void PictureViewOptions::save(QSettings& settings) const
{
    settings.setValue(showFileInfoKey, showFileInfo);
    settings.setValue(shadedKey, isShaded);
    settings.setValue(whitespaceKey, visibleWhitespace);
    settings.setValue(fontFamilyKey, fontFamily);
    settings.setValue(fontSizeKey, fontSize);
}

} // namespace chrono_compare
