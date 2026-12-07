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

#include "text/comparison_decorator.h"

// --- Version ------------------------------------------------------------
// comparison_decorator.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

ComparisonDecorator::ComparisonDecorator(const AlignedRows& rows, CompareSide side, QObject* parent)
    : TextDecorator(parent)
    , m_rows(rows)
    , m_side(side)
{
}

void ComparisonDecorator::setComparison(std::shared_ptr<const TextComparison> comparison)
{
    m_comparison = std::move(comparison);
    m_differences.clear();
    emit changed();
}

void ComparisonDecorator::setOptions(const Options& options)
{
    m_options = options;
    emit changed();
}

DifferenceKind ComparisonDecorator::kindOf(int row) const
{
    if (row < 0 || row >= int(m_rows.rows().size())) {
        return DifferenceKind::Same;
    }
    const AlignedRow& aligned = m_rows.rows()[size_t(row)];
    if (aligned.hidden > 0 || aligned.source < 0 || !m_comparison
        || size_t(aligned.source) >= m_comparison->rows().size()) {
        return DifferenceKind::Same;
    }
    return m_comparison->rows()[size_t(aligned.source)].effectiveKind(m_options.ignoreUnimportant);
}

const QList<LineDifference>& ComparisonDecorator::differencesOf(int source) const
{
    if (const auto* known = m_differences.object(source)) {
        return *known;
    }
    auto* made = new QList<LineDifference>(m_comparison->differences(source));
    m_differences.insert(source, made);
    return *made;
}

RowDecoration ComparisonDecorator::decoration(int row) const
{
    RowDecoration decoration;
    const DifferenceKind kind = kindOf(row);
    if (kind == DifferenceKind::Same) {
        return decoration;
    }
    const int source = m_rows.rows()[size_t(row)].source;
    const bool isOrphan = m_options.useOrphanColor && m_comparison->rows()[size_t(source)].isOrphan();
    const bool isImportant = kind == DifferenceKind::Important;
    decoration.differs = true;
    decoration.element = isImportant ? (isOrphan ? TextElement::Orphan : TextElement::ImportantDifference)
                                     : TextElement::UnimportantDifference;
    for (const LineDifference& difference : differencesOf(source)) {
        const bool left = m_side == CompareSide::Left;
        const int length = left ? difference.leftLength : difference.rightLength;
        const bool important = difference.kind == DifferenceKind::Important;
        if (length == 0 || (!important && m_options.ignoreUnimportant)) {
            continue;
        }
        TextElement element = isOrphan && isImportant ? TextElement::Orphan : TextElement::ImportantDifference;
        if (difference.replacement) {
            element = TextElement::Replacement;
        } else if (!important) {
            element = TextElement::UnimportantDifference;
        }
        decoration.runs.append({left ? difference.leftStart : difference.rightStart, length, element});
    }

    const bool starts = m_options.linesAreIndependent || kindOf(row - 1) == DifferenceKind::Same;
    const bool ends = m_options.linesAreIndependent || kindOf(row + 1) == DifferenceKind::Same;
    decoration.section = starts ? (ends ? SectionPart::Single : SectionPart::First)
                                : (ends ? SectionPart::Last : SectionPart::Middle);
    if (starts && m_options.copyButtons) {
        const bool left = m_side == CompareSide::Left;
        decoration.buttons.append({CopySection,
                                   left ? QStringLiteral("gutter-copy-right") : QStringLiteral("gutter-copy-left"),
                                   left ? tr("Copy to Right") : tr("Copy to Left")});
    }
    return decoration;
}

} // namespace chrono_compare
