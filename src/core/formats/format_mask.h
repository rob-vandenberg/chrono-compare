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

#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>

// --- Version ------------------------------------------------------------
// format_mask.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// The file masks of a file format: "*.c;*.h". Upper and lower case are the
// same here, because PHOTO.JPG is a picture too.
class FormatMask
{
public:
    FormatMask() = default;
    explicit FormatMask(const QString& masks);

    // A name or a whole path; only masks with a folder in them look at the folders.
    bool matches(const QString& path) const;

    static QStringList split(const QString& masks);
    // Whether every name that specific matches is matched by general too.
    static bool covers(const QString& general, const QString& specific);

private:
    bool m_everything = false;
    QSet<QString> m_extensions; // of the masks that are only "*.extension"
    QList<QRegularExpression> m_expressions;
    QList<QRegularExpression> m_excluding;
};

} // namespace chrono_compare
