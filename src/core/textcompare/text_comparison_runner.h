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

#include "textcompare/text_compare_rules.h"
#include "textdocument/text_document.h"

#include <QFutureWatcher>

#include <atomic>

// --- Version ------------------------------------------------------------
// text_comparison_runner.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// Keeps the comparison of two documents up to date, on another thread: in full
// when asked, and after every edit only around it.
class TextComparisonRunner : public QObject
{
    Q_OBJECT

public:
    // The documents outlive the runner.
    TextComparisonRunner(TextDocument& left, TextDocument& right, QObject* parent = nullptr);
    ~TextComparisonRunner() override;

    // Compares everything again. What was running is stopped.
    void compare(std::shared_ptr<const TextCompareRules> rules);
    // Forgets the result and stops; edits are not followed until compare().
    void reset();
    // The person stopped it.
    void cancel();

    // The newest result, also while a newer one is being made; null before the first.
    const std::shared_ptr<const TextComparison>& comparison() const { return m_comparison; }
    // Whether it is of the documents as they are now.
    bool isCurrent() const { return m_comparison && !m_running && !hasEdits(); }
    bool isRunning() const { return m_running; }
    const AnalyzedText& analyzed(CompareSide side) const { return m_analyzed[index(side)]; }

    // What the person forced and ignored, in the numbering of the documents now.
    // Both take effect with the next compare().
    const AlignmentConstraints& constraints() const { return m_constraints; }
    void setConstraints(const AlignmentConstraints& constraints) { m_constraints = constraints; }
    const QSet<int>& ignoredLines(CompareSide side) const { return m_ignored[index(side)]; }
    // Takes effect at once, as an edit does.
    void setIgnored(CompareSide side, int firstLine, int count, bool ignored);
    void forgetMarks();

signals:
    void started(bool whole);
    void progress(int percent);
    // comparison() is new and of the documents as they are now.
    void finished();
    void cancelled();

private:
    struct Job
    {
        std::shared_ptr<const TextComparison> comparison;
        std::array<AnalyzedText, 2> analyzed;
    };
    using Result = std::optional<Job>;

    static size_t index(CompareSide side) { return side == CompareSide::Left ? 0 : 1; }
    bool hasEdits() const { return m_edits[0] || m_edits[1]; }
    void follow(CompareSide side, const TextChange& change);
    void addEdit(const LineEdit& edit);
    void moveMarks(const LineEdit& edit);
    ComparedText textOf(CompareSide side) const;
    void start(const std::function<Result(const CompareControl&)>& work, bool whole);
    void startEdits();
    void onFinished();
    void stop();

    std::array<TextDocument*, 2> m_documents;
    std::array<int, 2> m_lineCounts{};
    std::shared_ptr<const TextCompareRules> m_rules;
    std::shared_ptr<const TextComparison> m_comparison;
    std::array<AnalyzedText, 2> m_analyzed;
    std::array<std::optional<LineEdit>, 2> m_edits; // since what the last job took
    AlignmentConstraints m_constraints;
    std::array<QSet<int>, 2> m_ignored;
    bool m_active = false;
    bool m_running = false;
    bool m_scheduled = false;
    std::shared_ptr<std::atomic_bool> m_stop;
    QFutureWatcher<Result>* m_watcher = nullptr;
};

} // namespace chrono_compare
