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

#include "textmerge/merge_decorator.h"

// --- Version ------------------------------------------------------------
// merge_decorator.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

namespace {

const ComparedText* textOf(const TextMerge& merge, MergeSide side)
{
    const MergeSources& sources = merge.sources();
    switch (side) {
    case MergeLeft:
        return &sources.left;
    case MergeCenter:
        return sources.center ? &*sources.center : nullptr;
    case MergeRight:
        return &sources.right;
    case MergeOutputSide:
        break;
    }
    return nullptr;
}

} // namespace

std::optional<TextElement> mergeStateElement(MergeState state)
{
    switch (state) {
    case MergeState::Unchanged:
        return std::nullopt;
    case MergeState::SameChange:
    case MergeState::DifferentChange:
        return TextElement::SameChange;
    case MergeState::LeftChange:
        return TextElement::LeftChange;
    case MergeState::RightChange:
        return TextElement::RightChange;
    case MergeState::Conflict:
        return TextElement::Conflict;
    }
    return std::nullopt;
}

MergeDecorator::MergeDecorator(const AlignedRows& rows, const MergeOutput& output, const MergeLook& look,
                               MergeSide side, QObject* parent)
    : TextDecorator(parent)
    , m_rows(rows)
    , m_output(output)
    , m_look(look)
    , m_side(side)
{
}

void MergeDecorator::setClassifier(std::shared_ptr<const LineClassifier> classifier)
{
    m_classifier = std::move(classifier);
    update();
}

void MergeDecorator::update()
{
    m_runs.clear();
    emit changed();
}

int MergeDecorator::buttonCount() const
{
    if (m_side != MergeOutputSide) {
        return 1;
    }
    return m_output.hasMerge() && m_output.merge().sources().center ? 4 : 3;
}

// Nothing for hidden rows and the ends of the files.
const AlignedRow* MergeDecorator::shownRow(int row) const
{
    if (!m_output.hasMerge() || row < 0 || size_t(row) >= m_rows.rows().size()) {
        return nullptr;
    }
    const AlignedRow& aligned = m_rows.rows()[size_t(row)];
    const bool isShown = aligned.hidden == 0 && aligned.source >= 0
        && size_t(aligned.source) < m_output.merge().rows().size();
    return isShown ? &aligned : nullptr;
}

std::optional<TextElement> MergeDecorator::elementOf(MergeState state, const AlignedRow& row) const
{
    if (m_side == MergeOutputSide) {
        const int line = row.lines[MergeOutputSide];
        const bool isLine = line >= 0 && line < int(m_rows.document(MergeOutputSide).fileLineCount());
        const MergeSource source = isLine ? m_output.sourceOfLine(line) : MergeSource::Center;
        if (isLine && source == MergeSource::Edited) {
            return TextElement::EditedOutput;
        }
        if (state == MergeState::Unchanged || (m_look.favorLeft && state == MergeState::LeftChange)
            || (m_look.favorRight && state == MergeState::RightChange)) {
            return std::nullopt;
        }
        if (!isLine) {
            return mergeStateElement(state);
        }
        if (state == MergeState::SameChange || source == MergeSource::Center) {
            return TextElement::SameChange;
        }
        return source == MergeSource::Left ? TextElement::LeftChange : TextElement::RightChange;
    }
    if (state == MergeState::DifferentChange && m_side != MergeCenter) {
        return m_side == MergeLeft ? TextElement::LeftChange : TextElement::RightChange;
    }
    const bool otherSideOnly = (state == MergeState::LeftChange && m_side == MergeRight)
        || (state == MergeState::RightChange && m_side == MergeLeft);
    return otherSideOnly ? std::nullopt : mergeStateElement(state);
}

QList<DecorationRun> MergeDecorator::runsOf(const AlignedRow& row) const
{
    const ComparedText* own = textOf(m_output.merge(), m_side);
    const int line = row.lines[size_t(m_side)];
    if (own == nullptr || line < 0 || line >= own->count() || !m_classifier) {
        return {};
    }
    if (const auto* known = m_runs.object(row.source)) {
        return *known;
    }
    const TextMerge& merge = m_output.merge();
    const MergeRow& source = merge.rows()[size_t(row.source)];
    // The sides against the center, the center against the side that changed it.
    MergeSide otherSide = MergeCenter;
    if (m_side == MergeCenter) {
        otherSide = source.change == MergeChange::RightChange ? MergeRight : MergeLeft;
    } else if (!merge.sources().center) {
        otherSide = m_side == MergeLeft ? MergeRight : MergeLeft;
    } else if (source.center < 0 && source.change == MergeChange::DifferentChange) {
        otherSide = m_side == MergeLeft ? MergeRight : MergeLeft;
    }
    const ComparedText* other = textOf(merge, otherSide);
    const int otherLine = row.lines[size_t(otherSide)];
    QList<DecorationRun> runs;
    if (other == nullptr || otherLine < 0 || otherLine >= other->count()) {
        runs.append({0, int(own->lines.at(line).size()),
                     source.important ? TextElement::ImportantDifference : TextElement::UnimportantDifference});
    } else {
        const QList<LineDifference> differences
            = lineDifferences(*m_classifier, {other->lines.at(otherLine), other->elementRanges(otherLine)},
                              {own->lines.at(line), own->elementRanges(line)});
        for (const LineDifference& difference : differences) {
            if (difference.rightLength > 0
                && (difference.kind == DifferenceKind::Important || !m_look.filter.ignoreUnimportant)) {
                runs.append({difference.rightStart, difference.rightLength,
                             difference.kind == DifferenceKind::Important ? TextElement::ImportantDifference
                                                                          : TextElement::UnimportantDifference});
            }
        }
    }
    m_runs.insert(row.source, new QList<DecorationRun>(runs));
    return runs;
}

QList<GutterButton> MergeDecorator::buttonsOf(MergeState state) const
{
    const GutterButton left{TakeLeft, QStringLiteral("merge-take-left"), tr("Take Left")};
    const GutterButton center{TakeCenter, QStringLiteral("merge-take-center"), tr("Take Center")};
    const GutterButton right{TakeRight, QStringLiteral("merge-take-right"), tr("Take Right")};
    switch (m_side) {
    case MergeLeft:
        return {left};
    case MergeCenter:
        return {center};
    case MergeRight:
        return {right};
    case MergeOutputSide:
        break;
    }
    const bool isConflict = state == MergeState::Conflict;
    QList<GutterButton> buttons{{Conflict, QStringLiteral("merge-conflict"),
                                 isConflict ? tr("Clear Conflict") : tr("Set Conflict"), isConflict},
                                left};
    if (m_output.merge().sources().center) {
        buttons.append(center);
    }
    buttons.append(right);
    return buttons;
}

RowDecoration MergeDecorator::decoration(int row) const
{
    RowDecoration decoration;
    const AlignedRow* shown = shownRow(row);
    if (shown == nullptr) {
        return decoration;
    }
    const int section = mergeSectionAt(m_look.sections, shown->source);
    if (section < 0) {
        return decoration;
    }
    const MergeState state = m_look.sections.at(section).state;
    decoration.element = elementOf(state, *shown);
    if (state == MergeState::Unchanged) {
        return decoration;
    }
    if (decoration.element && m_side != MergeOutputSide) {
        decoration.runs = runsOf(*shown);
        decoration.differs = true;
    }
    const auto isSameSection = [&](int other) {
        const AlignedRow* beside = shownRow(other);
        return beside != nullptr && mergeSectionAt(m_look.sections, beside->source) == section;
    };
    const bool starts = !isSameSection(row - 1);
    const bool ends = !isSameSection(row + 1);
    decoration.section = starts ? (ends ? SectionPart::Single : SectionPart::First)
                                : (ends ? SectionPart::Last : SectionPart::Middle);
    decoration.conflict = state == MergeState::Conflict;
    if (starts && m_buttonsShown) {
        decoration.buttons = buttonsOf(state);
    }
    return decoration;
}

} // namespace chrono_compare
