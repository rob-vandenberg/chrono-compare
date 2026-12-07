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

#include "tablecompare/table_alignment.h"

#include "compare/line_aligner.h"

#include <QSet>

#include <algorithm>
#include <numeric>

// --- Version ------------------------------------------------------------
// table_alignment.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr QChar cellSeparator(u'\x1f');

class RowAligner
{
public:
    RowAligner(const TableAlignmentRequest& request, const CompareControl& control)
        : m_request(request)
        , m_control(control)
    {
        for (const TableComparedColumn& column : request.columns) {
            if (column.place.left >= 0 && column.place.right >= 0) {
                m_shared.push_back(column);
                if (column.handling.key) {
                    m_keys.push_back(column);
                }
            }
        }
    }

    std::vector<TableComparedRow> run()
    {
        std::vector<int> left = placesOf(m_request.left);
        std::vector<int> right = placesOf(m_request.right);
        if (!m_keys.empty()) {
            return joinByKeys(left, right);
        }
        if (m_request.settings.method == TableRowMethod::Sorted) {
            sortRows(left, m_request.left, true, m_shared);
            sortRows(right, m_request.right, false, m_shared);
        }
        return alignByContent(left, right);
    }

private:
    using Keys = std::vector<TableCellKey>;

    static std::vector<int> placesOf(const TableSheet& sheet)
    {
        std::vector<int> places(sheet.rows.size() - std::min(sheet.rows.size(), size_t(sheet.headerRows)));
        std::iota(places.begin(), places.end(), sheet.headerRows);
        return places;
    }

    void countStep()
    {
        if ((++m_steps & 1023) == 0) {
            stopIfCancelled(m_control);
        }
    }

    Keys keysOf(const TableSheet& sheet, int row, bool isLeft, const std::vector<TableComparedColumn>& columns)
    {
        countStep();
        const QStringList cells = sheet.cells(row);
        Keys keys;
        keys.reserve(columns.size());
        for (const TableComparedColumn& column : columns) {
            const int place = isLeft ? column.place.left : column.place.right;
            keys.push_back(m_request.comparer.key(cells.value(place), isLeft, column.handling));
        }
        return keys;
    }

    static int compare(const Keys& left, const Keys& right)
    {
        for (size_t i = 0; i < left.size(); ++i) {
            if (const int order = compareKeys(left[i], right[i]); order != 0) {
                return order;
            }
        }
        return 0;
    }

    // The keys of the rows, in their new order.
    std::vector<Keys> sortRows(std::vector<int>& places, const TableSheet& sheet, bool isLeft,
                               const std::vector<TableComparedColumn>& columns)
    {
        std::vector<std::pair<Keys, int>> rows;
        rows.reserve(places.size());
        for (const int place : places) {
            rows.emplace_back(keysOf(sheet, place, isLeft, columns), place);
        }
        reportProgress(m_control, isLeft ? 15 : 35);
        std::ranges::stable_sort(rows, [this](const auto& one, const auto& other) {
            countStep();
            return compare(one.first, other.first) < 0;
        });
        std::vector<Keys> keys;
        keys.reserve(rows.size());
        for (size_t i = 0; i < rows.size(); ++i) {
            keys.push_back(std::move(rows[i].first));
            places[i] = rows[i].second;
        }
        return keys;
    }

    std::vector<TableComparedRow> joinByKeys(std::vector<int>& left, std::vector<int>& right)
    {
        // What the person put beside each other stands where the left row belongs.
        QHash<int, int> forced;
        QSet<int> forcedRight;
        for (const ManualAlignment& manual : m_request.manual) {
            if (std::ranges::binary_search(left, manual.left) && std::ranges::binary_search(right, manual.right)) {
                // A row stands once; what was put beside it last stays.
                forced.removeIf([&manual](const std::pair<const int&, int&>& pair) {
                    return pair.second == manual.right;
                });
                forced.insert(manual.left, manual.right);
            }
        }
        for (const int row : std::as_const(forced)) {
            forcedRight.insert(row);
        }
        std::erase_if(right, [&forcedRight](int row) { return forcedRight.contains(row); });
        const std::vector<Keys> leftKeys = sortRows(left, m_request.left, true, m_keys);
        const std::vector<Keys> rightKeys = sortRows(right, m_request.right, false, m_keys);
        std::vector<TableComparedRow> rows;
        size_t r = 0;
        for (size_t l = 0; l < left.size(); ++l) {
            countStep();
            if (const auto partner = forced.constFind(left[l]); partner != forced.constEnd()) {
                rows.push_back({left[l], *partner});
                continue;
            }
            while (r < right.size() && compare(rightKeys[r], leftKeys[l]) < 0) {
                rows.push_back({-1, right[r++]});
            }
            const bool isPair = r < right.size() && compare(rightKeys[r], leftKeys[l]) == 0;
            rows.push_back({left[l], isPair ? right[r++] : -1});
        }
        while (r < right.size()) {
            rows.push_back({-1, right[r++]});
        }
        return rows;
    }

    QString alignmentText(const TableSheet& sheet, int row, bool isLeft)
    {
        countStep();
        const QStringList cells = sheet.cells(row);
        QString text;
        for (const TableComparedColumn& column : m_shared) {
            if (!column.handling.unimportant) {
                const int place = isLeft ? column.place.left : column.place.right;
                text += m_request.comparer.alignmentText(cells.value(place), isLeft, column.handling);
            }
            text += cellSeparator;
        }
        return text;
    }

    std::vector<TableComparedRow> alignByContent(const std::vector<int>& left, const std::vector<int>& right)
    {
        const bool byPlace = m_request.settings.method == TableRowMethod::Unaligned;
        size_t front = 0;
        size_t back = 0;
        std::vector<TableComparedRow> rows;
        // Most files are alike for the most part: what is the same at both ends needs no aligning.
        if (!byPlace && m_request.manual.isEmpty()) {
            const size_t shorter = std::min(left.size(), right.size());
            const auto isSame = [&](size_t l, size_t r) {
                countStep();
                return compareTableRows(m_request.left, m_request.right, left[l], right[r], m_request.columns,
                                        m_request.comparer)
                    != DifferenceKind::Important;
            };
            while (front < shorter && isSame(front, front)) {
                rows.push_back({left[front], right[front]});
                ++front;
            }
            while (back < shorter - front && isSame(left.size() - 1 - back, right.size() - 1 - back)) {
                ++back;
            }
        }
        reportProgress(m_control, 10);
        ComparedText leftText;
        ComparedText rightText;
        for (size_t i = front; i < left.size() - back; ++i) {
            leftText.lines.append(byPlace ? QString() : alignmentText(m_request.left, left[i], true));
        }
        for (size_t i = front; i < right.size() - back; ++i) {
            rightText.lines.append(byPlace ? QString() : alignmentText(m_request.right, right[i], false));
        }
        AlignmentConstraints constraints;
        if (!m_request.manual.isEmpty()) {
            const QHash<int, int> leftPlaces = indexOf(left);
            const QHash<int, int> rightPlaces = indexOf(right);
            for (const ManualAlignment& manual : m_request.manual) {
                if (leftPlaces.contains(manual.left) && rightPlaces.contains(manual.right)) {
                    constraints.alignments.append({leftPlaces.value(manual.left), rightPlaces.value(manual.right)});
                }
            }
        }
        ImportanceSettings everything;
        everything.leadingWhitespace = true;
        everything.trailingWhitespace = true;
        const LineClassifier classifier(everything, {});
        CompareControl control = m_control;
        control.progress = [this](int percent) { reportProgress(m_control, 10 + percent * 4 / 10); };
        const std::vector<LinePair> pairs =
            alignLines(leftText, rightText, {0, leftText.count(), 0, rightText.count()}, classifier,
                       alignmentSettings(), constraints, control);
        for (const LinePair& pair : pairs) {
            rows.push_back({pair.left < 0 ? -1 : left[front + size_t(pair.left)],
                            pair.right < 0 ? -1 : right[front + size_t(pair.right)]});
        }
        for (; back > 0; --back) {
            rows.push_back({left[left.size() - back], right[right.size() - back]});
        }
        return rows;
    }

    static QHash<int, int> indexOf(const std::vector<int>& places)
    {
        QHash<int, int> index;
        for (size_t i = 0; i < places.size(); ++i) {
            index.insert(places[i], int(i));
        }
        return index;
    }

    AlignmentSettings alignmentSettings() const
    {
        const TableRowAlignment& own = m_request.settings;
        AlignmentSettings settings;
        switch (own.method) {
        case TableRowMethod::Unaligned:
            settings.method = AlignmentMethod::Unaligned;
            break;
        case TableRowMethod::Myers:
            settings.method = AlignmentMethod::Myers;
            break;
        case TableRowMethod::Patience:
            settings.method = AlignmentMethod::Patience;
            break;
        case TableRowMethod::Standard:
        case TableRowMethod::Sorted:
            settings.method = AlignmentMethod::Standard;
            break;
        }
        settings.neverAlignDifferences = own.neverAlignDifferences;
        settings.skewTolerance = own.skewTolerance;
        settings.closenessMatching = own.closenessMatching;
        return settings;
    }

    const TableAlignmentRequest& m_request;
    const CompareControl& m_control;
    std::vector<TableComparedColumn> m_shared; // on both sides
    std::vector<TableComparedColumn> m_keys;
    quint64 m_steps = 0;
};

} // namespace

std::vector<TableComparedRow> alignTableRows(const TableAlignmentRequest& request, const CompareControl& control)
{
    return RowAligner(request, control).run();
}

} // namespace chrono_compare
