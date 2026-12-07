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

#include "formats/format_buttons.h"

#include "frame/command_icon.h"

#include <QToolButton>

// --- Version ------------------------------------------------------------
// format_buttons.cpp 0.1.21

// --- Version history ----------------------------------------------------
// v0.1.21: The icons of the theme in use
// v0.0.6: Initial release

namespace chrono_compare {

QToolButton* newFormatButton(const char* image, const QString& tip)
{
    auto* button = new QToolButton;
    button->setIcon(artIcon(QStringLiteral("formats-") + QLatin1String(image)));
    button->setToolTip(tip);
    button->setAccessibleName(tip);
    return button;
}

QIcon fileFormatKindIcon(FileFormatKind kind)
{
    switch (kind) {
    case FileFormatKind::Text:
        return artIcon(QStringLiteral("formats-kind-text"));
    case FileFormatKind::Table:
        return artIcon(QStringLiteral("formats-kind-table"));
    case FileFormatKind::Hex:
        return artIcon(QStringLiteral("formats-kind-hex"));
    case FileFormatKind::Picture:
        return artIcon(QStringLiteral("formats-kind-picture"));
    case FileFormatKind::Media:
        return artIcon(QStringLiteral("formats-kind-media"));
    case FileFormatKind::External:
        return artIcon(QStringLiteral("formats-kind-external"));
    }
    return {};
}

} // namespace chrono_compare
