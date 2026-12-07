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
#include "frame/frame_services.h"
#include "text/line_details_view.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_compare_view.h"

#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>

// --- Version ------------------------------------------------------------
// text_merge_view_edit.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

// How a Text Merge view takes from its sides and changes the alignment.
namespace chrono_compare {

TextPane& TextMergeView::editPane() const
{
    TextPane& details = m_textDetails->pane(MergeOutputSide);
    return details.hasFocus() ? details : pane(m_activeSide);
}

void TextMergeView::take(MergeTake take)
{
    const QList<RowRange> ranges = currentRanges();
    if (ranges.isEmpty() || !isMerged() || !file(MergeOutputSide).canBeEdited()) {
        return;
    }
    const int source = currentSource();
    for (const RowRange& range : ranges) {
        m_output->take(range.firstRow, range.rowCount, take);
    }
    goToSource(source);
    if (m_nextOptions.goToNextAfterCopy) {
        goToSection(true, false);
    }
}

void TextMergeView::takeLine(MergeTake take)
{
    const int source = currentSource();
    if (source >= 0 && isMerged() && file(MergeOutputSide).canBeEdited()) {
        m_output->take(source, 1, take);
        goToSource(source);
    }
}

void TextMergeView::takeFileAndNext(MergeTake take)
{
    if (!isMerged() || differenceFiles() == nullptr || !file(MergeOutputSide).canBeEdited()) {
        return;
    }
    m_output->take(0, int(m_output->merge().rows().size()), take);
    saveOutput([this](bool saved) {
        if (saved) {
            goToFiles(true);
        }
    });
}

bool TextMergeView::isConflictHere() const
{
    const std::optional<MergeSection> section = currentSection();
    return section && section->state == MergeState::Conflict;
}

void TextMergeView::setConflict(bool conflict)
{
    const QList<RowRange> ranges = currentRanges();
    const int source = currentSource();
    for (const RowRange& range : ranges) {
        m_output->setConflict(range.firstRow, range.rowCount, conflict);
    }
    if (source >= 0) {
        goToSource(source);
    }
}

void TextMergeView::startAlign()
{
    if (m_alignFrom || !isMerged() || m_activeSide == MergeOutputSide) {
        cancelAlign();
        return;
    }
    const int line = pane(m_activeSide).caret().line;
    if (line >= file(m_activeSide).document().fileLineCount()) {
        return;
    }
    m_alignFrom = AlignFrom{m_activeSide, line};
    m_message->showLasting(hasCenter() && m_activeSide != MergeCenter
                               ? tr("Click the line in the center to align with. Press Escape to cancel.")
                               : tr("Click the line in another pane to align with. Press Escape to cancel."));
    announce();
}

void TextMergeView::cancelAlign()
{
    if (m_alignFrom) {
        m_alignFrom.reset();
        m_message->hide();
        announce();
    }
}

void TextMergeView::finishAlign(int side, int line)
{
    const AlignFrom from = *m_alignFrom;
    cancelAlign();
    // With a center the left and the right are lined up by it.
    if (hasCenter() && from.side != MergeCenter && side != MergeCenter) {
        m_message->showText(tr("Lines are aligned with those of the center."));
        return;
    }
    whenOutputMayGo([this, from, side, line] {
        AlignmentConstraints& constraints = !hasCenter()                         ? m_leftRight
            : from.side == MergeLeft || side == MergeLeft ? m_centerLeft
                                                                                 : m_centerRight;
        const int first = hasCenter() ? MergeCenter : MergeLeft;
        ManualAlignment alignment{from.line, line};
        if (from.side != first) {
            std::swap(alignment.left, alignment.right);
        }
        constraints.alignments.removeIf([&alignment](const ManualAlignment& other) {
            return other.left == alignment.left || other.right == alignment.right;
        });
        constraints.alignments.append(alignment);
        startMerge();
    });
}

void TextMergeView::isolate()
{
    if (!isMerged() || m_activeSide == MergeOutputSide) {
        return;
    }
    const int side = m_activeSide;
    const auto [first, last] = pane(side).selectedLines();
    const int count = std::min(last, file(side).document().fileLineCount() - 1) - first + 1;
    if (count <= 0) {
        return;
    }
    whenOutputMayGo([this, side, first = first, count] {
        if (!hasCenter()) {
            m_leftRight.isolated.append({side == MergeLeft ? CompareSide::Left : CompareSide::Right, first, count});
        } else if (side == MergeCenter) {
            m_centerLeft.isolated.append({CompareSide::Left, first, count});
            m_centerRight.isolated.append({CompareSide::Left, first, count});
        } else {
            (side == MergeLeft ? m_centerLeft : m_centerRight).isolated.append({CompareSide::Right, first, count});
        }
        startMerge();
    });
}

bool TextMergeView::isIgnoredHere() const
{
    const int source = currentSource();
    if (source < 0) {
        return false;
    }
    const MergeRow& row = m_output->merge().rows()[size_t(source)];
    return (row.left >= 0 && m_ignored[MergeLeft].contains(row.left))
        || (row.right >= 0 && m_ignored[MergeRight].contains(row.right));
}

void TextMergeView::toggleIgnored(bool ignored)
{
    QList<RowRange> ranges = currentRanges();
    const int source = currentSource();
    if (ranges.isEmpty() && source >= 0) {
        // Ignored lines are no section any more: what is ignored around the line.
        const auto isIgnored = [this](int row) {
            const MergeRow& merged = m_output->merge().rows()[size_t(row)];
            return m_ignored[MergeLeft].contains(merged.left) || m_ignored[MergeRight].contains(merged.right);
        };
        int first = source;
        int last = source;
        while (first > 0 && isIgnored(first - 1)) {
            --first;
        }
        while (last + 1 < int(m_output->merge().rows().size()) && isIgnored(last + 1)) {
            ++last;
        }
        ranges = {{first, last - first + 1}};
    }
    if (ranges.isEmpty() || !isMerged()) {
        return;
    }
    whenOutputMayGo([this, ranges, ignored] {
        for (const RowRange& range : ranges) {
            for (int row = range.firstRow; row < range.firstRow + range.rowCount; ++row) {
                const MergeRow& merged = m_output->merge().rows()[size_t(row)];
                for (const auto& [side, line] : {std::pair(int(MergeLeft), merged.left),
                                                 std::pair(int(MergeCenter), merged.center),
                                                 std::pair(int(MergeRight), merged.right)}) {
                    if (line >= 0 && ignored) {
                        m_ignored[size_t(side)].insert(line);
                    } else {
                        m_ignored[size_t(side)].remove(line);
                    }
                }
            }
        }
        startMerge();
    });
}

void TextMergeView::swapSides()
{
    whenOutputMayGo([this] {
        cancelAlign();
        file(MergeLeft).swapWith(file(MergeRight));
        std::swap(m_paths[MergeLeft], m_paths[MergeRight]);
        std::swap(m_settings.text.sides[0].encoding, m_settings.text.sides[1].encoding);
        m_settings.store(m_settingsMap);
        std::swap(m_centerLeft, m_centerRight);
        std::swap(m_ignored[MergeLeft], m_ignored[MergeRight]);
        for (ManualAlignment& alignment : m_leftRight.alignments) {
            std::swap(alignment.left, alignment.right);
        }
        for (IsolatedLines& isolated : m_leftRight.isolated) {
            isolated.side = isolated.side == CompareSide::Left ? CompareSide::Right : CompareSide::Left;
        }
        showTarget();
        startMerge();
        emit titleChanged();
    });
}

void TextMergeView::compareToClipboard()
{
    SessionRecord record;
    record.type = SessionType::TextCompare;
    const QString selected = editPane().selectedText();
    if (auto* view = qobject_cast<TextCompareView*>(services().openSession(record, SessionOrigin::New, this))) {
        view->openTexts(selected, tr("Selection"), clipboardText(), tr("Clipboard"));
        view->markUnchanged();
    }
}

void TextMergeView::showInfo()
{
    if (!m_output->hasMerge()) {
        return;
    }
    const MergeStatistics statistics = m_output->merge().statistics();
    const QList<std::pair<QString, int>> lines{
        {tr("Unchanged lines"), statistics.unchangedLines},
        {tr("Same change lines"), statistics.sameChangeLines},
        {tr("Left change lines"), statistics.leftChangeLines},
        {tr("Right change lines"), statistics.rightChangeLines},
        {tr("Different change lines"), statistics.differentChangeLines},
        {tr("Conflict lines"), statistics.conflictLines},
        {tr("Conflict sections"), statistics.conflictSections},
        {tr("Difference sections"), statistics.differenceSections},
    };
    QString table = QStringLiteral("<table>");
    for (const auto& [name, count] : lines) {
        table += QStringLiteral("<tr><td>%1</td><td align=\"right\">&nbsp;&nbsp;%2</td></tr>")
                     .arg(name.toHtmlEscaped(), QLocale().toString(count));
    }
    table += QStringLiteral("</table>");
    auto* box = new QMessageBox(QMessageBox::NoIcon, tr("Text Merge Info"), table, QMessageBox::Ok, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::RichText);
    box->open();
}

bool TextMergeView::eventFilter(QObject* watched, QEvent* event)
{
    if (m_alignFrom) {
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            cancelAlign();
            return true;
        }
        for (int side = 0; side < MergeOutputSide; ++side) {
            TextPane& other = pane(side);
            if (side == m_alignFrom->side || watched != other.viewport()
                || event->type() != QEvent::MouseButtonPress
                || static_cast<QMouseEvent*>(event)->button() != Qt::LeftButton) {
                continue;
            }
            const int row = other.rowAt(static_cast<QMouseEvent*>(event)->position().toPoint().y());
            if (row >= 0 && row < other.rows().rowCount() && other.rows().row(row).kind == TextRow::Kind::Line) {
                finishAlign(side, other.rows().row(row).line);
            }
            return true;
        }
    }
    return SessionView::eventFilter(watched, event);
}

} // namespace chrono_compare
