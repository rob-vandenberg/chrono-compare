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

#include "picturecompare/picture_colors.h"

#include <QSettings>

// --- Version ------------------------------------------------------------
// picture_colors.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

const QString backgroundKey = QStringLiteral("picture-compare/colors/background");
const QString checkerboardKey = QStringLiteral("picture-compare/colors/checkerboard");
const QString sameKey = QStringLiteral("picture-compare/colors/same");
const QString similarKey = QStringLiteral("picture-compare/colors/similar");
const QString differentKey = QStringLiteral("picture-compare/colors/different");

} // namespace

PictureDifferenceColors PictureColors::differenceColors() const
{
    return {same.rgba(), similar.rgba(), different.rgba()};
}

PictureColors PictureColors::load(const QSettings& settings)
{
    PictureColors colors;
    const auto color = [&settings](const QString& key, QColor& target) {
        if (const QColor stored(settings.value(key).toString()); stored.isValid()) {
            target = stored;
        }
    };
    color(backgroundKey, colors.background);
    color(sameKey, colors.same);
    color(similarKey, colors.similar);
    color(differentKey, colors.different);
    colors.checkerboard = settings.value(checkerboardKey, true).toBool();
    return colors;
}

// Only what is not standard, so that better standard colors reach everyone else.
void PictureColors::save(QSettings& settings) const
{
    const PictureColors standard;
    const auto color = [&settings](const QString& key, const QColor& own, const QColor& usual) {
        if (own == usual) {
            settings.remove(key);
        } else {
            settings.setValue(key, own.name());
        }
    };
    color(backgroundKey, background, standard.background);
    color(sameKey, same, standard.same);
    color(similarKey, similar, standard.similar);
    color(differentKey, different, standard.different);
    settings.setValue(checkerboardKey, checkerboard);
}

PictureColorsNotifier& PictureColorsNotifier::instance()
{
    static PictureColorsNotifier notifier;
    return notifier;
}

} // namespace chrono_compare
