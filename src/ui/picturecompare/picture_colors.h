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

#include "picturecompare/picture_comparison.h"

#include <QColor>
#include <QObject>

class QSettings;

// --- Version ------------------------------------------------------------
// picture_colors.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// The colors of the picture views; the pictures lie on the same background in every theme.
struct PictureColors
{
    QColor background{0x2e, 0x2e, 0x24};
    bool checkerboard = true; // where a picture is transparent
    QColor same{0xc0, 0xc0, 0xc0};
    QColor similar{0x00, 0x00, 0xff};
    QColor different{0xff, 0x00, 0x00};

    PictureDifferenceColors differenceColors() const;
    static PictureColors load(const QSettings& settings);
    void save(QSettings& settings) const;
};

// Tells the open views that the colors were changed.
class PictureColorsNotifier : public QObject
{
    Q_OBJECT

public:
    static PictureColorsNotifier& instance();
    void notify() { emit changed(); }

signals:
    void changed();
};

} // namespace chrono_compare
