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

#include "textcompare/text_compare_view.h"

#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "text/line_details_view.h"
#include "text/thumbnail_widget.h"
#include "textcompare/details_grid.h"
#include "textcompare/difference_navigation.h"
#include "textcompare/text_side_panel.h"

#include <QApplication>
#include <QScrollBar>

// --- Version ------------------------------------------------------------
// text_compare_view_compare.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Shared with the other views of text
// v0.0.15: Tells its result
// v0.0.12: Initial release

// How a Text Compare view compares, shows the rows, and goes through the differences.
namespace chrono_compare {

void TextCompareView::compare()
{
    // A side that could not be read has no text to compare with.
    for (int index = 0; index < 2; ++index) {
        if (side(index).state() == TextFileSide::State::Loading || side(index).state() == TextFileSide::State::Failed) {
            m_runner->reset();
            m_sections.clear();
            announce();
            return;
        }
    }
    m_failed = false;
    m_runner->compare(std::make_shared<const TextCompareRules>(m_settings, side(0).format(), side(1).format()));
}

void TextCompareView::onCompared()
{
    const auto& comparison = m_runner->comparison();
    m_sections = differenceSections(*comparison, {m_state.ignoreUnimportant, side(0).format().text.linesAreIndependent
                                                      || side(1).format().text.linesAreIndependent});
    for (int index = 0; index < 2; ++index) {
        const CompareSide compareSide = index == 0 ? CompareSide::Left : CompareSide::Right;
        m_sides[size_t(index)].decorator->setComparison(comparison);
        const AnalyzedText& analyzed = m_runner->analyzed(compareSide);
        // Without a grammar there is nothing to color.
        const bool hasGrammar = !side(index).format().text.grammar.isEmpty() && analyzed.states;
        m_sides[size_t(index)].syntax->setStates(hasGrammar ? std::make_shared<const GrammarClassifier>(
                                                                  side(index).format().text.grammar)
                                                            : nullptr,
                                                 hasGrammar ? analyzed.states : nullptr);
        showSideState(index);
    }
    applyRows();
    if (m_loadTime.isValid()) {
        m_loadSeconds = double(m_loadTime.elapsed()) / 1000;
        m_loadTime.invalidate();
        if (std::exchange(m_newFiles, false)) {
            for (int index = 0; index < 2; ++index) {
                pane(index).setCaretRow(0, 0);
                pane(index).showRow(0);
            }
            if (m_nextOptions.goToFirstWhenLoaded && !m_sections.isEmpty()) {
                goToSource(m_sections.first().firstRow);
            }
        }
    }
    while (!m_whenCurrent.isEmpty() && m_runner->isCurrent()) {
        m_whenCurrent.takeFirst()();
    }
    reportResult();
    announce();
}

// What is on disk was compared: edits that are not saved do not count.
void TextCompareView::reportResult()
{
    if (isModified() || !m_runner->isCurrent() || paths().value(0).isEmpty() || paths().value(1).isEmpty()) {
        return;
    }
    FilesCompared result = FilesCompared::Same;
    for (const ComparisonRow& row : m_runner->comparison()->rows()) {
        const DifferenceKind kind = row.effectiveKind();
        if (kind == DifferenceKind::Important) {
            result = FilesCompared::Different;
            break;
        }
        if (kind == DifferenceKind::Unimportant) {
            result = FilesCompared::OnlyUnimportantDifferences;
        }
    }
    emit filesCompared(result);
}

void TextCompareView::applyRows()
{
    const auto& comparison = m_runner->comparison();
    if (!comparison) {
        return;
    }
    m_filter.show = m_state.show;
    m_filter.context = m_state.context;
    m_filter.contextLines = m_editingOptions.contextLines;
    m_filter.ignoreUnimportant = m_state.ignoreUnimportant;
    m_filter.showFilteredLineCounts = m_editingOptions.showFilteredLineCounts;
    // Only when every line has a row there is none that is hidden.
    const bool hides = m_filter.show != ComparisonRowFilter::Show::All;
    m_rows->setRows(comparisonRows(*comparison, m_filter, side(0).document(), side(1).document()), hides);
    m_thumbnail->setLines(thumbnailOfRows(*comparison, m_rows->rows(), m_state.ignoreUnimportant));
    updateThumbnail();
    updateDetails();
}

void TextCompareView::setFilter(ComparisonRowFilter::Show show)
{
    const int source = currentSource();
    m_state.show = show;
    m_filter.expanded.clear();
    storeState();
    if (m_runner->isCurrent()) {
        applyRows();
        goToSource(std::max(0, source));
    }
}

void TextCompareView::updateThumbnail()
{
    const TextPane& active = pane(m_activeSide);
    m_thumbnail->setView(active.firstVisibleRow(), active.visibleRowCount());
    m_thumbnail->setCurrentRow(active.caretRow());
}

void TextCompareView::updateDetails()
{
    const int row = pane(m_activeSide).caretRow();
    QList<int> lines{-1, -1};
    QList<LineDifference> differences;
    if (row >= 0 && size_t(row) < m_rows->rows().size()) {
        const AlignedRow& aligned = m_rows->rows()[size_t(row)];
        if (aligned.hidden == 0) {
            lines = {aligned.lines[0], aligned.lines[1]};
            if (m_runner->isCurrent() && aligned.source >= 0) {
                differences = m_runner->comparison()->differences(aligned.source);
            }
        }
    }
    updateThumbnail();
    if (m_state.textDetails) {
        m_textDetails->showRow(row, lines);
    }
    const auto textOf = [this, &lines](int index) {
        const TextDocument& document = side(index).document();
        const int line = lines.at(index);
        return line >= 0 && line < document.lineCount() ? document.line(line) : QString();
    };
    if (m_state.hexDetails) {
        m_hexDetails->setCells(hexCells(textOf(0), side(0).encoding().name, differences, true),
                               hexCells(textOf(1), side(1).encoding().name, differences, false));
    }
    if (m_state.alignmentDetails) {
        const auto [left, right] = alignmentCells(textOf(0), textOf(1), differences);
        m_alignmentDetails->setCells(left, right);
    }
}

int TextCompareView::sourceRowOf(int row) const
{
    const auto& comparison = m_runner->comparison();
    if (!comparison || row < 0 || size_t(row) >= m_rows->rows().size()) {
        return -1;
    }
    const int source = m_rows->rows()[size_t(row)].source;
    return size_t(source) < comparison->rows().size() ? source : -1;
}

int TextCompareView::currentSource() const
{
    return sourceRowOf(pane(m_activeSide).caretRow());
}

std::optional<DifferenceSection> TextCompareView::currentSection() const
{
    const int row = pane(m_activeSide).caretRow();
    if (row < 0 || size_t(row) >= m_rows->rows().size() || m_rows->rows()[size_t(row)].hidden > 0) {
        return std::nullopt;
    }
    const int index = sectionAt(m_sections, sourceRowOf(row));
    return index < 0 ? std::nullopt : std::optional(m_sections.at(index));
}

QList<RowRange> TextCompareView::rangesOfSection(const DifferenceSection& section) const
{
    return {{section.firstRow, section.rowCount}};
}

// The rows of the comparison that are on display between two rows; what a
// filter hides is not part of it.
QList<RowRange> TextCompareView::rangesOfRows(int firstRow, int lastRow) const
{
    QList<RowRange> ranges;
    for (int row = firstRow; row <= lastRow; ++row) {
        const int source = sourceRowOf(row);
        if (source < 0 || m_rows->rows()[size_t(row)].hidden > 0) {
            continue;
        }
        if (!ranges.isEmpty() && ranges.last().firstRow + ranges.last().rowCount == source) {
            ++ranges.last().rowCount;
        } else {
            ranges.append({source, 1});
        }
    }
    return ranges;
}

QList<RowRange> TextCompareView::currentRanges() const
{
    const TextPane& active = pane(m_activeSide);
    if (active.hasSelection()) {
        const auto [first, last] = active.selectedLines();
        return rangesOfRows(active.rows().rowOfLine(first), active.rows().rowOfLine(last));
    }
    const std::optional<DifferenceSection> section = currentSection();
    return section ? rangesOfSection(*section) : QList<RowRange>();
}

void TextCompareView::goToSource(int source, int column)
{
    const int row = m_rows->rowOfSource(source);
    TextPane& active = pane(m_activeSide);
    active.setCaretRow(row, column);
    active.showRow(row);
    active.ensureCaretVisible();
}

bool TextCompareView::goToSection(bool forward)
{
    const int source = std::max(0, currentSource());
    // From inside a section the next one is behind it, and the previous one before it.
    const int index = forward ? nextSection(m_sections, source, m_nextOptions.wrapAround)
                              : previousSection(m_sections, source, m_nextOptions.wrapAround);
    if (index < 0) {
        noMoreDifferences(forward);
        return false;
    }
    goToSource(m_sections.at(index).firstRow);
    return true;
}

bool TextCompareView::goToDifference(bool forward, bool replacements)
{
    const auto& comparison = m_runner->comparison();
    const int source = currentSource();
    if (!comparison) {
        return false;
    }
    const TextPane& active = pane(m_activeSide);
    const bool left = m_activeSide == 0;
    const auto startOf = [left](const LineDifference& difference) {
        return left ? difference.leftStart : difference.rightStart;
    };
    const DifferencePosition from
        = differenceSearchStart(*comparison, source, active.caret().column, left, forward, m_visited);
    const bool wrap = m_nextOptions.wrapAround;
    const bool ignore = m_state.ignoreUnimportant;
    const std::optional<DifferencePosition> found = replacements
        ? (forward ? nextReplacement(*comparison, from, wrap) : previousReplacement(*comparison, from, wrap))
        : (forward ? chrono_compare::nextDifference(*comparison, from, ignore, wrap)
                   : chrono_compare::previousDifference(*comparison, from, ignore, wrap));
    if (!found) {
        noMoreDifferences(forward);
        return false;
    }
    m_visited = *found;
    const QList<LineDifference> differences = comparison->differences(found->row);
    goToSource(found->row, startOf(differences.value(found->difference)));
    return true;
}

void TextCompareView::noMoreDifferences(bool forward)
{
    if (!m_nextOptions.showMessage) {
        return;
    }
    QApplication::beep();
    showMessage(m_sections.isEmpty() ? tr("There are no differences.")
                    : forward        ? tr("There are no more differences after this.")
                                     : tr("There are no more differences before this."));
}

DifferenceFiles* TextCompareView::differenceFiles() const
{
    return dynamic_cast<DifferenceFiles*>(parentView());
}

void TextCompareView::goToFiles(bool forward)
{
    if (DifferenceFiles* files = differenceFiles()) {
        if (files->hasDifferenceFiles(*this, forward, m_nextOptions.onlyCurrentFolder)) {
            files->openDifferenceFiles(*this, forward, m_nextOptions.onlyCurrentFolder);
        } else {
            QApplication::beep();
            showMessage(tr("There are no more files with differences."));
        }
    }
}

} // namespace chrono_compare
