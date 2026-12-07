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

#include <QColor>

// --- Version ------------------------------------------------------------
// about_colors.h 0.4.47

// --- Version history ----------------------------------------------------
// v0.4.47: Initial release: the About box's colours of both themes (the application requirements, 6.1)

namespace chrono_compare {

struct AboutColors
{
    QColor window;
    QColor text;
    QColor licenceBackground;
    QColor border;
    QColor scrollHandle;
    QColor buttonTop;
    QColor buttonBottom;
    QColor link;
    QColor buttonText;
    QColor buttonOutline;
    QColor selection;
    QColor selectedText;
};

inline AboutColors aboutColors(bool dark)
{
    if (dark) {
        return {QColor(0x2B2D30), QColor(0xE8E8E8), QColor(0x1F2124), QColor(0x222427), QColor(0x707173), QColor(0x4B4E52),
                QColor(0x404347), QColor(0x5A88B5), QColor(0xE8E8E8), QColor(0x212224), QColor(0x3D81C9), QColor(0xFFFFFF)};
    }
    return {QColor(0xEFEFEF), QColor(0x1C1C1C), QColor(0xFFFFFF), QColor(0xB8B8B8), QColor(0xA4A4A4), QColor(0xFEFEFE),
            QColor(0xE4E4E4), QColor(0x5E8ABE), QColor(0x1C1C1C), QColor(0xAFAFAF), QColor(0x2D6FB8), QColor(0xFFFFFF)};
}

} // namespace chrono_compare
