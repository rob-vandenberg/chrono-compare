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

#include "mediacompare/media_comparison.h"

#include <QAbstractItemModel>
#include <QHash>

// --- Version ------------------------------------------------------------
// media_row_model.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

enum class MediaFilter { All, Differences, Same, None };

// How a value is shown in one line: without line ends, and not longer than anyone reads.
QString mediaDisplayText(const QString& value);

// The rows of one side, below their two groups. Both sides have the same rows in the same places.
class MediaRowModel : public QAbstractItemModel
{
    Q_OBJECT

public:
    explicit MediaRowModel(MediaSide side, QObject* parent = nullptr);

    MediaSide side() const { return m_side; }
    void setRows(const QList<MediaRow>& rows, MediaFilter filter, bool ignoreUnimportant);
    bool ignoresUnimportant() const { return m_ignoreUnimportant; }

    // The rows that are shown, from the top down.
    int shownCount() const { return int(m_shown[0].size() + m_shown[1].size()); }
    const MediaRow& shown(int place) const;
    QModelIndex indexOfShown(int place) const;
    int placeOf(const QModelIndex& index) const; // -1: a group, or nothing

    // Null for a group.
    const MediaRow* rowAt(const QModelIndex& index) const;
    DifferenceKind kindAt(const QModelIndex& index) const;
    // The parts of the shown value that differ from the other side.
    QList<LineDifference> differencesAt(const QModelIndex& index) const;

    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
    QModelIndex parent(const QModelIndex& child) const override;
    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

private:
    const MediaSide m_side;
    QList<MediaRow> m_rows;
    QList<MediaGroup> m_groups;             // those that have rows
    QList<int> m_shown[2];                  // of each group in m_groups
    bool m_ignoreUnimportant = false;
    mutable QHash<int, QList<LineDifference>> m_differences; // worked out when they are drawn
};

} // namespace chrono_compare
