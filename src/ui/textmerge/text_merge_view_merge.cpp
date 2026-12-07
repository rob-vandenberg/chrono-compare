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

#include "textmerge/text_merge_view.h"

#include "frame/difference_files.h"
#include "text/grammar_syntax_source.h"
#include "text/line_details_view.h"
#include "text/syntax_refresher.h"
#include "text/thumbnail_widget.h"
#include "textcompare/details_grid.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_side_panel.h"
#include "textdocument/comparison_rows.h"

#include <QApplication>
#include <QFutureWatcher>
#include <QPromise>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// text_merge_view_merge.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

// How a Text Merge view merges, shows the rows and goes through them.
namespace chrono_compare {

namespace {

constexpr int quietMilliseconds = 400;

} // namespace

void TextMergeView::stopMerge()
{
    if (m_stop) {
        m_stop->store(true);
    }
    ++m_jobs;
    m_running = false;
    m_output->reset();
    m_rows->setRows({}, false);
    m_look.sections.clear();
    updateEditing();
}

void TextMergeView::startMerge()
{
    stopMerge();
    for (int input = 0; input < MergeOutputSide; ++input) {
        const TextFileSide::State state = file(input).state();
        if (state == TextFileSide::State::Failed || state == TextFileSide::State::Loading) {
            return;
        }
    }
    if (file(MergeLeft).state() == TextFileSide::State::Empty && file(MergeRight).state() == TextFileSide::State::Empty) {
        return;
    }
    const auto rules = std::make_shared<const TextCompareRules>(
        m_settings.text, QList<FileFormat>{file(0).format(), file(1).format(), file(2).format()});
    MergeSettings settings;
    settings.alignment = m_settings.text.alignment;
    settings.importance = rules->settings().importance;
    settings.leftRight = m_leftRight;
    settings.centerLeft = m_centerLeft;
    settings.centerRight = m_centerRight;
    settings.onlyDifferentChangeLines = m_settings.onlyDifferentChangeLines;
    settings.conflictDistance = m_settings.conflictDistance;
    std::array<ComparedText, 3> texts;
    for (int input = 0; input < MergeOutputSide; ++input) {
        texts[size_t(input)] = comparedText(file(input).document());
        texts[size_t(input)].ignoredLines = m_ignored[size_t(input)];
    }
    m_running = true;
    m_stop = std::make_shared<std::atomic_bool>(false);
    auto* watcher = new QFutureWatcher<Merged>(this);
    const int job = m_jobs;
    connect(watcher, &QFutureWatcher<Merged>::progressValueChanged, this, [this, job](int percent) {
        if (job == m_jobs && m_running && m_loadTime.isValid() && m_loadTime.elapsed() > quietMilliseconds) {
            m_sides[MergeLeft].panel->overlay().showProgress(tr("Merging..."), percent);
        }
    });
    connect(watcher, &QFutureWatcher<Merged>::finished, this, [this, watcher, job, rules] {
        watcher->deleteLater();
        if (job != m_jobs || watcher->future().resultCount() == 0) {
            return;
        }
        m_running = false;
        if (const Merged merged = watcher->result(); merged.merge) {
            onMerged(merged, rules);
        }
    });
    watcher->setFuture(QtConcurrent::run([rules, settings, texts, withCenter = hasCenter(),
                                          stopped = m_stop](QPromise<Merged>& promise) {
        promise.setProgressRange(0, 100);
        CompareControl control;
        control.isCancelled = [stopped] { return stopped->load(); };
        control.progress = [&promise](int percent) { promise.setProgressValue(percent); };
        Merged merged;
        bool complete = true;
        for (size_t input = 0; input < texts.size() && complete; ++input) {
            std::optional<AnalyzedText> analyzed = rules->analyze(texts[input], int(input), control);
            complete = analyzed.has_value();
            if (analyzed) {
                merged.inputs[input] = std::move(*analyzed);
            }
        }
        if (complete) {
            MergeSources sources{merged.inputs[MergeLeft].text, std::nullopt, merged.inputs[MergeRight].text};
            if (withCenter) {
                sources.center = merged.inputs[MergeCenter].text;
            }
            if (std::optional<TextMerge> made = TextMerge::merge(sources, settings, control)) {
                merged.merge = std::make_shared<const TextMerge>(std::move(*made));
            }
        }
        promise.addResult(merged);
    }));
    announce();
}

void TextMergeView::onMerged(const Merged& merged, const std::shared_ptr<const TextCompareRules>& rules)
{
    m_classifier = std::make_shared<const LineClassifier>(rules->settings().importance, QList<TextReplacement>());
    for (int side = 0; side < mergeSideCount; ++side) {
        m_sides[size_t(side)].decorator->setClassifier(m_classifier);
        if (side != MergeOutputSide) {
            const auto& classifier = rules->classifier(side);
            m_sides[size_t(side)].syntax->setStates(classifier->isEmpty() ? nullptr : classifier,
                                                    merged.inputs[size_t(side)].states);
            showInputState(side);
        }
    }
    // The output is a file like the center, or the left where there is none.
    const TextFileSide& like = file(hasCenter()                                                   ? MergeCenter
                                    : file(MergeLeft).state() == TextFileSide::State::Ready ? MergeLeft
                                                                                                  : MergeRight);
    const QString& path = m_paths[MergeOutputSide];
    std::optional<FileStamp> expected;
    for (int input = 0; input < MergeOutputSide; ++input) {
        if (!path.isEmpty() && file(input).path() == path) {
            expected = file(input).stamp();
        }
    }
    file(MergeOutputSide).becomeLike(like);
    file(MergeOutputSide).setTarget(path, expected);
    m_outputSaved = false;
    m_outputSyntax->setGrammar(like.format().text.grammar);
    m_look.filter.expanded.clear();
    m_output->setMerge(*merged.merge);
    m_sides[MergeOutputSide].decorator->update();
    updateEditing();
    if (m_loadTime.isValid()) {
        m_loadSeconds = double(m_loadTime.elapsed()) / 1000;
        m_loadTime.invalidate();
    }
    for (int side = 0; side < mergeSideCount; ++side) {
        pane(side).setCaretRow(0, 0);
        pane(side).showRow(0);
    }
    if (std::exchange(m_newFiles, false) && m_nextOptions.goToFirstWhenLoaded) {
        for (const MergeSection& section : std::as_const(m_look.sections)) {
            if (section.state != MergeState::Unchanged) {
                goToSource(section.firstRow);
                break;
            }
        }
    }
    announce();
    emit titleChanged();
}

void TextMergeView::applyRows()
{
    if (!m_output->hasMerge()) {
        return;
    }
    MergeRowFilter& filter = m_look.filter;
    filter.show = m_mergeState.show;
    filter.context = m_mergeState.context;
    filter.contextLines = m_editingOptions.contextLines;
    filter.ignoreUnimportant = m_mergeState.ignoreUnimportant;
    filter.ignoreSameChanges = m_mergeState.ignoreSame;
    filter.showFilteredLineCounts = m_editingOptions.showFilteredLineCounts;
    const TextMerge& merge = m_output->merge();
    m_look.sections = shownMergeSections(merge, filter);
    std::array<const TextDocument*, mergeSideCount> documents{};
    for (int side = 0; side < mergeSideCount; ++side) {
        documents[size_t(side)] = &file(side).document();
    }
    m_rows->setRows(mergeDisplayRows(*m_output, filter, documents), filter.show != MergeRowFilter::Show::All);
    QList<ThumbnailRow> thumbnail;
    thumbnail.reserve(qsizetype(m_rows->rows().size()));
    for (const AlignedRow& row : m_rows->rows()) {
        ThumbnailRow shown;
        if (row.hidden == 0 && row.source >= 0) {
            shown.element = mergeStateElement(shownMergeState(merge, row.source, filter));
        }
        thumbnail.append(shown);
    }
    m_outputPanel->thumbnail().setRows(thumbnail);
    for (const Side& side : m_sides) {
        side.decorator->update();
    }
    updateDetails();
}

void TextMergeView::updateThumbnail()
{
    const TextPane& active = pane(m_activeSide);
    m_outputPanel->thumbnail().setView(active.firstVisibleRow(), active.visibleRowCount());
    m_outputPanel->thumbnail().setCurrentRow(active.caretRow());
}

void TextMergeView::updateDetails()
{
    const int row = pane(m_activeSide).caretRow();
    QList<int> lines{-1, -1, -1, -1};
    if (row >= 0 && size_t(row) < m_rows->rows().size() && m_rows->rows()[size_t(row)].hidden == 0) {
        const auto& shown = m_rows->rows()[size_t(row)].lines;
        lines = {shown[0], shown[1], shown[2], shown[3]};
    }
    updateThumbnail();
    if (m_state.textDetails) {
        m_textDetails->showRow(row, lines);
    }
    if (m_state.hexDetails) {
        const auto textOf = [this, &lines](int side) {
            const TextDocument& document = file(side).document();
            return lines.at(side) >= 0 && lines.at(side) < document.lineCount() ? document.line(lines.at(side))
                                                                               : QString();
        };
        const QString left = textOf(MergeLeft);
        const QString right = textOf(MergeRight);
        QList<LineDifference> differences;
        if (m_classifier) {
            differences = lineDifferences(*m_classifier, {left, {}}, {right, {}});
        }
        m_hexDetails->setCells(hexCells(left, file(MergeLeft).encoding().name, differences, true),
                               hexCells(right, file(MergeRight).encoding().name, differences, false));
    }
}

int TextMergeView::sourceRowOf(int row) const
{
    if (!m_output->hasMerge() || row < 0 || size_t(row) >= m_rows->rows().size()) {
        return -1;
    }
    const int source = m_rows->rows()[size_t(row)].source;
    return size_t(source) < m_output->merge().rows().size() ? source : -1;
}

int TextMergeView::currentSource() const
{
    return sourceRowOf(pane(m_activeSide).caretRow());
}

std::optional<MergeSection> TextMergeView::currentSection() const
{
    const int index = mergeSectionAt(m_look.sections, currentSource());
    return index < 0 ? std::nullopt : std::optional(m_look.sections.at(index));
}

QList<RowRange> TextMergeView::currentRanges() const
{
    const TextPane& active = pane(m_activeSide);
    if (!active.hasSelection()) {
        const std::optional<MergeSection> section = currentSection();
        return section && section->state != MergeState::Unchanged
            ? QList<RowRange>{{section->firstRow, section->rowCount}}
            : QList<RowRange>();
    }
    // What a filter hides is not part of it.
    const auto [first, last] = active.selectedLines();
    QList<RowRange> ranges;
    for (int row = active.rows().rowOfLine(first); row <= active.rows().rowOfLine(last); ++row) {
        const int source = sourceRowOf(row);
        if (source < 0 || m_rows->rows()[size_t(row)].hidden > 0) {
            continue;
        }
        if (!ranges.isEmpty() && ranges.last().firstRow + ranges.last().rowCount >= source) {
            ranges.last().rowCount = std::max(ranges.last().rowCount, source - ranges.last().firstRow + 1);
        } else {
            ranges.append({source, 1});
        }
    }
    return ranges;
}

int TextMergeView::conflictSections() const
{
    return int(std::ranges::count(m_look.sections, MergeState::Conflict, &MergeSection::state));
}

void TextMergeView::goToSource(int source, int column)
{
    const int row = m_rows->rowOfSource(source);
    TextPane& active = pane(m_activeSide);
    active.setCaretRow(row, column);
    active.showRow(row);
    active.ensureCaretVisible();
}

void TextMergeView::noMore(bool forward)
{
    if (m_nextOptions.showMessage) {
        QApplication::beep();
        m_message->showText(forward ? tr("There are no more after this.") : tr("There are no more before this."));
    }
}

void TextMergeView::goToSection(bool forward, bool conflictsOnly)
{
    const int source = std::max(0, currentSource());
    const auto counts = [conflictsOnly](const MergeSection& section) {
        return conflictsOnly ? section.state == MergeState::Conflict : section.state != MergeState::Unchanged;
    };
    int before = -1;
    int after = -1;
    int first = -1;
    int last = -1;
    for (const MergeSection& section : std::as_const(m_look.sections)) {
        if (!counts(section)) {
            continue;
        }
        first = first < 0 ? section.firstRow : first;
        last = section.firstRow;
        if (section.lastRow() < source) {
            before = section.firstRow;
        } else if (section.firstRow > source && after < 0) {
            after = section.firstRow;
        }
    }
    int target = forward ? after : before;
    if (target < 0 && m_nextOptions.wrapAround) {
        target = forward ? first : last;
    }
    if (target < 0) {
        noMore(forward);
    } else {
        goToSource(target);
    }
}

void TextMergeView::goToTaken(MergeSource source, bool forward)
{
    if (!m_output->hasMerge()) {
        return;
    }
    const TextMerge& merge = m_output->merge();
    const int row = std::max(0, currentSource());
    const bool wrap = m_nextOptions.wrapAround;
    const int target = merge.rows().empty() ? -1
        : forward                           ? merge.nextTaken(source, row, wrap)
                                            : merge.previousTaken(source, row, wrap);
    if (target < 0) {
        noMore(forward);
    } else {
        goToSource(target);
    }
}

// The next text that differs in the active input, or in the one last used.
void TextMergeView::goToDifference(bool forward)
{
    const int side = m_activeSide == MergeOutputSide ? m_lastInput : m_activeSide;
    const MergeDecorator& decorator = *m_sides[size_t(side)].decorator;
    const int rowCount = int(m_rows->rows().size());
    const int start = pane(m_activeSide).caretRow();
    const int column = m_activeSide == side ? pane(side).caret().column : (forward ? -1 : 0);
    for (int step = 0; step < rowCount; ++step) {
        const int row = start + (forward ? step : -step);
        if (row < 0 || row >= rowCount) {
            break;
        }
        const QList<DecorationRun> runs = decorator.decoration(row).runs;
        for (qsizetype i = 0; i < runs.size(); ++i) {
            const DecorationRun& run = runs.at(forward ? i : runs.size() - 1 - i);
            if (step > 0 || (forward ? run.start > column : run.start < column)) {
                m_activeSide = side;
                pane(side).setFocus();
                pane(side).setCaretRow(row, run.start);
                pane(side).showRow(row);
                pane(side).ensureCaretVisible();
                return;
            }
        }
    }
    noMore(forward);
}

DifferenceFiles* TextMergeView::differenceFiles() const
{
    return dynamic_cast<DifferenceFiles*>(parentView());
}

void TextMergeView::goToFiles(bool forward)
{
    if (DifferenceFiles* files = differenceFiles()) {
        if (files->hasDifferenceFiles(*this, forward, m_nextOptions.onlyCurrentFolder)) {
            files->openDifferenceFiles(*this, forward, m_nextOptions.onlyCurrentFolder);
        } else {
            QApplication::beep();
            m_message->showText(tr("There are no more files with differences."));
        }
    }
}

} // namespace chrono_compare
