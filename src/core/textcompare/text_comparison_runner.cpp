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

#include "textcompare/text_comparison_runner.h"

#include "textdocument/comparison_rows.h"

#include <QPointer>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// text_comparison_runner.cpp 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

// Where a line went; -1 when the edit took it away.
int movedLine(int line, const LineEdit& edit)
{
    if (line < edit.firstLine || edit.insertedCount == edit.removedCount) {
        return line;
    }
    if (line >= edit.firstLine + edit.removedCount) {
        return line + edit.insertedCount - edit.removedCount;
    }
    return line < edit.firstLine + std::min(edit.removedCount, edit.insertedCount) ? line : -1;
}

} // namespace

TextComparisonRunner::TextComparisonRunner(TextDocument& left, TextDocument& right, QObject* parent)
    : QObject(parent)
    , m_documents{&left, &right}
{
    for (const CompareSide side : {CompareSide::Left, CompareSide::Right}) {
        TextDocument* document = m_documents[index(side)];
        connect(document, &TextDocument::changed, this, [this, side](const TextChange& change) { follow(side, change); });
        connect(document, &TextDocument::editingFinished, this, &TextComparisonRunner::startEdits);
    }
}

TextComparisonRunner::~TextComparisonRunner()
{
    stop();
}

ComparedText TextComparisonRunner::textOf(CompareSide side) const
{
    ComparedText text = comparedText(*m_documents[index(side)]);
    text.ignoredLines = m_ignored[index(side)];
    return text;
}

void TextComparisonRunner::compare(std::shared_ptr<const TextCompareRules> rules)
{
    stop();
    m_rules = std::move(rules);
    m_active = true;
    m_edits = {};
    for (size_t side = 0; side < m_documents.size(); ++side) {
        m_lineCounts[side] = m_documents[side]->fileLineCount();
    }
    start(
        [rules = m_rules, left = textOf(CompareSide::Left), right = textOf(CompareSide::Right),
         constraints = m_constraints](const CompareControl& control) -> Result {
            Job job;
            std::optional<AnalyzedText> analyzedLeft = rules->analyze(left, CompareSide::Left, control);
            std::optional<AnalyzedText> analyzedRight
                = analyzedLeft ? rules->analyze(right, CompareSide::Right, control) : std::nullopt;
            if (!analyzedRight) {
                return std::nullopt;
            }
            TextCompareSettings settings = rules->settings();
            settings.constraints = constraints;
            std::optional<TextComparison> made
                = TextComparison::compare(analyzedLeft->text, analyzedRight->text, settings, control);
            if (!made) {
                return std::nullopt;
            }
            job.analyzed = {std::move(*analyzedLeft), std::move(*analyzedRight)};
            job.comparison = std::make_shared<const TextComparison>(std::move(*made));
            return job;
        },
        true);
}

void TextComparisonRunner::start(const std::function<Result(const CompareControl&)>& work, bool whole)
{
    m_running = true;
    m_stop = std::make_shared<std::atomic_bool>(false);
    m_watcher = new QFutureWatcher<Result>(this);
    connect(m_watcher, &QFutureWatcher<Result>::finished, this, &TextComparisonRunner::onFinished);
    const QPointer<QFutureWatcher<Result>> watcher(m_watcher);
    connect(m_watcher, &QFutureWatcher<Result>::progressValueChanged, this, [this, watcher](int percent) {
        if (watcher == m_watcher) {
            emit progress(percent);
        }
    });
    m_watcher->setFuture(QtConcurrent::run([work, stopped = m_stop](QPromise<Result>& promise) {
        promise.setProgressRange(0, 100);
        CompareControl control;
        control.isCancelled = [stopped] { return stopped->load(); };
        control.progress = [&promise](int percent) { promise.setProgressValue(percent); };
        promise.addResult(work(control));
    }));
    emit started(whole);
}

void TextComparisonRunner::startEdits()
{
    if (!m_active || m_running || !hasEdits() || m_scheduled) {
        return;
    }
    // Several edits of one command are taken together.
    m_scheduled = true;
    QMetaObject::invokeMethod(
        this,
        [this] {
            m_scheduled = false;
            if (!m_active || m_running || !hasEdits() || !m_comparison) {
                return;
            }
            std::array<std::optional<ComparedText>, 2> texts;
            for (const CompareSide side : {CompareSide::Left, CompareSide::Right}) {
                if (m_edits[index(side)]) {
                    texts[index(side)] = textOf(side);
                }
            }
            Job base{m_comparison, m_analyzed};
            const auto edits = std::exchange(m_edits, {});
            start(
                [rules = m_rules, base, edits, texts](const CompareControl& control) -> Result {
                    Job job = base;
                    for (size_t side = 0; side < texts.size(); ++side) {
                        if (!texts[side]) {
                            continue;
                        }
                        std::optional<AnalyzedEdit> analyzed
                            = rules->analyzeEdit(job.analyzed[side], *texts[side], *edits[side], control);
                        std::optional<TextComparison> made
                            = analyzed ? job.comparison->afterEdit(analyzed->text.text, analyzed->edit, control)
                                       : std::nullopt;
                        if (!made) {
                            return std::nullopt;
                        }
                        job.analyzed[side] = std::move(analyzed->text);
                        job.comparison = std::make_shared<const TextComparison>(std::move(*made));
                    }
                    return job;
                },
                false);
        },
        Qt::QueuedConnection);
}

void TextComparisonRunner::onFinished()
{
    auto* watcher = static_cast<QFutureWatcher<Result>*>(sender());
    if (watcher != m_watcher) {
        return;
    }
    m_watcher = nullptr;
    m_running = false;
    watcher->deleteLater();
    if (watcher->future().resultCount() == 0 || !watcher->result()) {
        m_active = false;
        emit cancelled();
        return;
    }
    const Result result = watcher->result();
    m_comparison = result->comparison;
    m_analyzed = result->analyzed;
    if (hasEdits()) {
        // The documents went on in the meantime.
        startEdits();
        return;
    }
    m_constraints = m_comparison->settings().constraints;
    emit finished();
}

void TextComparisonRunner::stop()
{
    if (m_watcher != nullptr) {
        m_stop->store(true);
        m_watcher->disconnect(this);
        m_watcher->deleteLater();
        m_watcher = nullptr;
    }
    m_running = false;
}

void TextComparisonRunner::reset()
{
    stop();
    m_active = false;
    m_edits = {};
    m_comparison.reset();
    m_analyzed = {};
}

void TextComparisonRunner::cancel()
{
    if (m_running) {
        stop();
        m_active = false;
        m_edits = {};
        emit cancelled();
    }
}

void TextComparisonRunner::forgetMarks()
{
    m_constraints = {};
    m_ignored = {};
}

void TextComparisonRunner::follow(CompareSide side, const TextChange& change)
{
    if (!m_active) {
        return;
    }
    const TextDocument& document = *m_documents[index(side)];
    const LineEdit edit = comparedEdit(document, side, change, m_lineCounts[index(side)]);
    m_lineCounts[index(side)] = document.fileLineCount();
    moveMarks(edit);
    addEdit(edit);
}

void TextComparisonRunner::addEdit(const LineEdit& edit)
{
    std::optional<LineEdit>& pending = m_edits[index(edit.side)];
    pending = pending ? combinedEdit(*pending, edit) : edit;
}

void TextComparisonRunner::moveMarks(const LineEdit& edit)
{
    if (edit.insertedCount == edit.removedCount) {
        return;
    }
    QSet<int> ignored;
    for (const int line : std::as_const(m_ignored[index(edit.side)])) {
        if (const int moved = movedLine(line, edit); moved >= 0) {
            ignored.insert(moved);
        }
    }
    m_ignored[index(edit.side)] = ignored;
    AlignmentConstraints constraints;
    for (ManualAlignment alignment : std::as_const(m_constraints.alignments)) {
        int& line = edit.side == CompareSide::Left ? alignment.left : alignment.right;
        line = movedLine(line, edit);
        if (line >= 0) {
            constraints.alignments.append(alignment);
        }
    }
    for (const IsolatedLines& isolated : std::as_const(m_constraints.isolated)) {
        if (isolated.side != edit.side) {
            constraints.isolated.append(isolated);
            continue;
        }
        for (int line = isolated.firstLine; line < isolated.firstLine + isolated.count; ++line) {
            if (const int moved = movedLine(line, edit); moved >= 0) {
                constraints.isolated.append({isolated.side, moved, 1});
            }
        }
    }
    m_constraints = constraints;
}

void TextComparisonRunner::setIgnored(CompareSide side, int firstLine, int count, bool ignored)
{
    QSet<int>& lines = m_ignored[index(side)];
    for (int line = firstLine; line < firstLine + count; ++line) {
        if (ignored) {
            lines.insert(line);
        } else {
            lines.remove(line);
        }
    }
    if (m_active && count > 0) {
        addEdit({side, firstLine, count, count});
        startEdits();
    }
}

} // namespace chrono_compare
