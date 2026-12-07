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

#include "mediacompare/media_row_model.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// media_row_model.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr qsizetype longestShown = 10000;

} // namespace

QString mediaDisplayText(const QString& value)
{
    QString text = value.first(std::min(value.size(), longestShown));
    text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    text.replace(QLatin1Char('\n'), QChar(0x21b5));
    text.replace(QLatin1Char('\r'), QChar(0x21b5));
    text.replace(QChar(0), QChar(0x00b7));
    return text;
}

MediaRowModel::MediaRowModel(MediaSide side, QObject* parent)
    : QAbstractItemModel(parent)
    , m_side(side)
{
}

void MediaRowModel::setRows(const QList<MediaRow>& rows, MediaFilter filter, bool ignoreUnimportant)
{
    beginResetModel();
    m_rows = rows;
    m_ignoreUnimportant = ignoreUnimportant;
    m_differences.clear();
    m_groups.clear();
    for (const MediaGroup group : {MediaGroup::Metadata, MediaGroup::Audio}) {
        QList<int> shown;
        bool hasRows = false;
        for (int i = 0; i < int(rows.size()); ++i) {
            if (rows.at(i).group != group) {
                continue;
            }
            hasRows = true;
            const bool isSame = rows.at(i).effectiveKind(ignoreUnimportant) == DifferenceKind::Same;
            if (filter == MediaFilter::All || (filter == MediaFilter::Differences && !isSame)
                || (filter == MediaFilter::Same && isSame)) {
                shown.append(i);
            }
        }
        m_shown[m_groups.size()] = shown;
        if (hasRows) {
            m_groups.append(group);
        }
    }
    for (qsizetype i = m_groups.size(); i < 2; ++i) {
        m_shown[i].clear();
    }
    endResetModel();
}

const MediaRow& MediaRowModel::shown(int place) const
{
    const int first = int(m_shown[0].size());
    return m_rows.at(place < first ? m_shown[0].at(place) : m_shown[1].at(place - first));
}

QModelIndex MediaRowModel::indexOfShown(int place) const
{
    const int first = int(m_shown[0].size());
    if (place < 0 || place >= shownCount()) {
        return {};
    }
    return place < first ? index(place, 0, index(0, 0)) : index(place - first, 0, index(1, 0));
}

int MediaRowModel::placeOf(const QModelIndex& index) const
{
    if (!index.isValid() || index.internalId() == 0) {
        return -1;
    }
    return index.row() + (index.internalId() == 2 ? int(m_shown[0].size()) : 0);
}

const MediaRow* MediaRowModel::rowAt(const QModelIndex& index) const
{
    const int place = placeOf(index);
    return place < 0 ? nullptr : &shown(place);
}

DifferenceKind MediaRowModel::kindAt(const QModelIndex& index) const
{
    const MediaRow* row = rowAt(index);
    return row == nullptr ? DifferenceKind::Same : row->effectiveKind(m_ignoreUnimportant);
}

QList<LineDifference> MediaRowModel::differencesAt(const QModelIndex& index) const
{
    const MediaRow* row = rowAt(index);
    if (row == nullptr || row->isOrphan() || kindAt(index) == DifferenceKind::Same) {
        return {};
    }
    const int place = placeOf(index);
    const auto known = m_differences.constFind(place);
    if (known != m_differences.constEnd()) {
        return *known;
    }
    const QString left = mediaDisplayText(row->left->value);
    const QString right = mediaDisplayText(row->right->value);
    QList<LineDifference> differences = mediaValueDifferences(left, right);
    // Nothing to see, as of two pictures or sounds of the same size: all of it differs.
    if (differences.isEmpty()) {
        differences.append({0, int(left.size()), 0, int(right.size())});
    }
    m_differences.insert(place, differences);
    return differences;
}

QModelIndex MediaRowModel::index(int row, int column, const QModelIndex& parent) const
{
    if (!hasIndex(row, column, parent)) {
        return {};
    }
    return createIndex(row, column, parent.isValid() ? quintptr(parent.row()) + 1 : quintptr(0));
}

QModelIndex MediaRowModel::parent(const QModelIndex& child) const
{
    return child.isValid() && child.internalId() > 0 ? createIndex(int(child.internalId()) - 1, 0, quintptr(0))
                                                     : QModelIndex();
}

int MediaRowModel::rowCount(const QModelIndex& parent) const
{
    if (!parent.isValid()) {
        return int(m_groups.size());
    }
    return parent.internalId() == 0 && parent.column() == 0 ? int(m_shown[parent.row()].size()) : 0;
}

int MediaRowModel::columnCount(const QModelIndex&) const
{
    return 2;
}

QVariant MediaRowModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || (role != Qt::DisplayRole && role != Qt::ToolTipRole)) {
        return {};
    }
    const MediaRow* row = rowAt(index);
    if (row == nullptr) {
        const bool isMetadata = m_groups.at(index.row()) == MediaGroup::Metadata;
        return index.column() == 0 && role == Qt::DisplayRole ? (isMetadata ? tr("Metadata") : tr("Audio"))
                                                              : QVariant();
    }
    const std::optional<MediaField>& field = row->field(m_side);
    if (!field) {
        return {};
    }
    if (role == Qt::ToolTipRole && index.column() == 1) {
        return {};
    }
    return index.column() == 0 ? field->caption : mediaDisplayText(field->value);
}

QVariant MediaRowModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }
    return section == 0 ? tr("Name") : tr("Value");
}

} // namespace chrono_compare
