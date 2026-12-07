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
#include "textcompare/message_strip.h"
#include "textcompare/text_compare_command_ids.h"
#include "textcompare/text_pane_commands.h"
#include "textcompare/text_replacement_dialog.h"
#include "textdocument/document_operations.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>

// --- Version ------------------------------------------------------------
// text_compare_view_edit.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Settings hold only when the files may be read again
// v0.0.12: Initial release

// How a Text Compare view copies between its sides and changes the alignment.
namespace chrono_compare {

TextPane& TextCompareView::activePane() const
{
    TextPane& details = m_textDetails->pane(m_activeSide);
    return details.hasFocus() ? details : pane(m_activeSide);
}

void TextCompareView::whenCurrent(const std::function<void()>& then)
{
    if (m_runner->isCurrent()) {
        then();
    } else if (m_runner->isRunning() || m_runner->comparison()) {
        m_whenCurrent.append(then);
    }
}

void TextCompareView::copyRanges(int from, const QList<RowRange>& ranges)
{
    const int to = 1 - from;
    if (ranges.isEmpty() || !isWritable(to) || !m_runner->isCurrent()) {
        return;
    }
    const int source = ranges.first().firstRow;
    // Kept, because the comparison is another one as soon as something changed.
    const std::shared_ptr<const TextComparison> comparison = m_runner->comparison();
    const bool changed = copyRows(*comparison, from == 0 ? CompareSide::Left : CompareSide::Right, ranges,
                                  side(from).document(), side(to).document());
    TextPane& active = pane(m_activeSide);
    active.setCaretRow(std::min(m_rows->rowOfSource(source), int(m_rows->rows().size()) - 1), 0);
    if (changed && m_nextOptions.goToNextAfterCopy) {
        whenCurrent([this] {
            // The next one may stand where the copied one stood.
            if (!currentSection()) {
                goToSection(true);
            }
        });
    }
}

void TextCompareView::copyCurrent(int from)
{
    whenCurrent([this, from] { copyRanges(from, currentRanges()); });
}

void TextCompareView::copyLine(int from, int row)
{
    whenCurrent([this, from, row] { copyRanges(from, rangesOfRows(row, row)); });
}

void TextCompareView::copyFileAndNext(int from)
{
    const int to = 1 - from;
    if (differenceFiles() == nullptr || !isWritable(to)) {
        return;
    }
    whenCurrent([this, from, to] {
        copyRanges(from, {{0, int(m_runner->comparison()->rows().size())}});
        QList<int> sides{to};
        saveSides(sides, [this](bool saved) {
            if (saved) {
                goToFiles(true);
            }
        });
    });
}

void TextCompareView::startAlign()
{
    if (m_alignFrom || !m_runner->isCurrent()) {
        cancelAlign();
        return;
    }
    const TextPane& active = pane(m_activeSide);
    const auto [first, last] = active.selectedLines();
    if (first >= side(m_activeSide).document().fileLineCount()) {
        return;
    }
    m_alignFrom = AlignFrom{m_activeSide, first, last - first + 1};
    pane(1 - m_activeSide).viewport()->setCursor(Qt::CrossCursor);
    m_message->showLasting(m_activeSide == 0
                               ? tr("Click the line on the right side to align with. Press Escape to cancel.")
                               : tr("Click the line on the left side to align with. Press Escape to cancel."));
    announce();
}

void TextCompareView::cancelAlign()
{
    if (!m_alignFrom) {
        return;
    }
    pane(1 - m_alignFrom->side).viewport()->setCursor(Qt::IBeamCursor);
    m_alignFrom.reset();
    m_message->hide();
    announce();
}

void TextCompareView::finishAlign(int clickedSide, int line)
{
    const AlignFrom from = *m_alignFrom;
    cancelAlign();
    if (!m_runner->isCurrent() || line >= side(clickedSide).document().fileLineCount()) {
        return;
    }
    AlignmentConstraints constraints = m_runner->constraints();
    const int count = std::min(from.count, side(clickedSide).document().fileLineCount() - line);
    for (int i = 0; i < count; ++i) {
        ManualAlignment alignment{from.firstLine + i, line + i};
        if (from.side == 1) {
            std::swap(alignment.left, alignment.right);
        }
        // What was isolated is not any more.
        constraints.isolated.removeIf([&alignment](const IsolatedLines& isolated) {
            const int own = isolated.side == CompareSide::Left ? alignment.left : alignment.right;
            return own >= isolated.firstLine && own < isolated.firstLine + isolated.count;
        });
        constraints.alignments.removeIf([&alignment](const ManualAlignment& other) {
            return other.left == alignment.left || other.right == alignment.right;
        });
        constraints.alignments.append(alignment);
    }
    m_runner->setConstraints(constraints);
    compare();
}

void TextCompareView::isolate()
{
    whenCurrent([this] {
        const auto [first, last] = pane(m_activeSide).selectedLines();
        const int end = std::min(last, side(m_activeSide).document().fileLineCount() - 1);
        if (end < first) {
            return;
        }
        AlignmentConstraints constraints = m_runner->constraints();
        const CompareSide compareSide = m_activeSide == 0 ? CompareSide::Left : CompareSide::Right;
        constraints.alignments.removeIf([&](const ManualAlignment& alignment) {
            const int own = compareSide == CompareSide::Left ? alignment.left : alignment.right;
            return own >= first && own <= end;
        });
        constraints.isolated.append({compareSide, first, end - first + 1});
        m_runner->setConstraints(constraints);
        compare();
    });
}

void TextCompareView::addReplacement()
{
    TextReplacement replacement;
    const int source = currentSource();
    if (const auto& comparison = m_runner->comparison(); m_runner->isCurrent() && source >= 0) {
        const ComparisonRow& row = comparison->rows()[size_t(source)];
        const int column = pane(m_activeSide).caret().column;
        const QList<LineDifference> differences = row.isOrphan() ? QList<LineDifference>()
                                                                 : comparison->differences(source);
        for (const LineDifference& difference : differences) {
            const int start = m_activeSide == 0 ? difference.leftStart : difference.rightStart;
            // The difference the caret is in, else the last one before it, else the first one.
            if (!replacement.find.isEmpty() && start > column) {
                break;
            }
            replacement.find = comparison->left().lines.at(row.left).mid(difference.leftStart, difference.leftLength);
            replacement.replaceWith
                = comparison->right().lines.at(row.right).mid(difference.rightStart, difference.rightLength);
        }
        replacement.matchCase = true;
        if (replacement.find.isEmpty()) {
            replacement.find = std::exchange(replacement.replaceWith, {});
            replacement.side = ReplacementSide::Right;
        }
    }
    auto* dialog = new TextReplacementDialog(replacement, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        TextSessionSettings settings = m_settings;
        settings.replacements.append(dialog->replacement());
        applySettings(settings);
    });
    dialog->open();
}

bool TextCompareView::isCurrentIgnored() const
{
    const int source = currentSource();
    const auto& comparison = m_runner->comparison();
    return comparison && source >= 0 && comparison->rows()[size_t(source)].ignored;
}

void TextCompareView::toggleIgnored(bool ignored)
{
    whenCurrent([this, ignored] {
        QList<RowRange> ranges = currentRanges();
        const int source = currentSource();
        if (!ignored && ranges.isEmpty() && source >= 0) {
            // Ignored lines are no section any more: what is ignored around the line.
            const auto& rows = m_runner->comparison()->rows();
            int first = source;
            int last = source;
            while (first > 0 && rows[size_t(first) - 1].ignored) {
                --first;
            }
            while (last + 1 < int(rows.size()) && rows[size_t(last) + 1].ignored) {
                ++last;
            }
            ranges = {{first, last - first + 1}};
        }
        const std::shared_ptr<const TextComparison> comparison = m_runner->comparison();
        for (const RowRange& range : std::as_const(ranges)) {
            for (const CompareSide compareSide : {CompareSide::Left, CompareSide::Right}) {
                int first = -1;
                int count = 0;
                for (int row = range.firstRow; row < range.firstRow + range.rowCount; ++row) {
                    const ComparisonRow& shown = comparison->rows()[size_t(row)];
                    const int line = compareSide == CompareSide::Left ? shown.left : shown.right;
                    if (line >= 0) {
                        first = first < 0 ? line : first;
                        ++count;
                    }
                }
                m_runner->setIgnored(compareSide, std::max(0, first), count, ignored);
            }
        }
    });
}

void TextCompareView::compareToClipboard()
{
    SessionRecord record;
    record.type = SessionType::TextCompare;
    record.settings = m_settingsMap;
    const QString selected = activePane().selectedText();
    const QString clipboard = QGuiApplication::clipboard()->text();
    auto* view = qobject_cast<TextCompareView*>(services().openSession(record, SessionOrigin::New, this));
    if (view != nullptr) {
        view->openTexts(selected, tr("Selection"), clipboard, tr("Clipboard"));
        view->markUnchanged();
    }
}

void TextCompareView::showInfo()
{
    const auto& comparison = m_runner->comparison();
    if (!comparison) {
        return;
    }
    const ComparisonStatistics statistics
        = comparisonStatistics(*comparison, {m_state.ignoreUnimportant, side(0).format().text.linesAreIndependent});
    const QList<std::pair<QString, int>> lines{
        {tr("Same lines"), statistics.sameLines},
        {tr("Lines with important differences"), statistics.importantLines},
        {tr("Lines with unimportant differences"), statistics.unimportantLines},
        {tr("Important lines on the left only"), statistics.importantLeftOrphans},
        {tr("Unimportant lines on the left only"), statistics.unimportantLeftOrphans},
        {tr("Important lines on the right only"), statistics.importantRightOrphans},
        {tr("Unimportant lines on the right only"), statistics.unimportantRightOrphans},
        {tr("Ignored lines"), statistics.ignoredLines},
        {tr("Lines with replacements"), statistics.replacementLines},
        {tr("Difference sections"), statistics.differenceSections},
        {tr("Important difference sections"), statistics.importantSections},
    };
    QString table = QStringLiteral("<table>");
    for (const auto& [name, count] : lines) {
        table += QStringLiteral("<tr><td>%1</td><td align=\"right\">&nbsp;&nbsp;%2</td></tr>")
                     .arg(name.toHtmlEscaped(), QLocale().toString(count));
    }
    table += QStringLiteral("</table>");
    auto* box = new QMessageBox(QMessageBox::NoIcon, tr("Text Compare Info"), table, QMessageBox::Ok, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::RichText);
    box->open();
}

void TextCompareView::showContextMenu(const QPoint& position)
{
    namespace ids = text_command_ids;
    // The items and their groups, as the reference software has them.
    static const QList<QStringList> groups{
        {ids::alignWith, ids::isolate, ids::replacement, ids::copyToSide, ids::copyLineToSide, ids::increaseIndent,
         ids::decreaseIndent},
        {ids::cut, ids::copy, ids::paste, ids::deleteSelection},
        {ids::selectSection, ids::compareToClipboard},
        {ids::fullEdit},
        {ids::ignored},
        {ids::openFile, ids::openClipboard, ids::openWith, ids::saveFile, ids::saveFileAs},
    };
    createContextMenu(this, *this, type(), groups, [this] { announce(); })->popup(position);
}

bool TextCompareView::eventFilter(QObject* watched, QEvent* event)
{
    if (m_alignFrom) {
        TextPane& other = pane(1 - m_alignFrom->side);
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            cancelAlign();
            return true;
        }
        if (watched == other.viewport() && event->type() == QEvent::MouseButtonPress
            && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
            const int row = other.rowAt(static_cast<QMouseEvent*>(event)->position().toPoint().y());
            if (row >= 0 && row < other.rows().rowCount() && other.rows().row(row).kind == TextRow::Kind::Line) {
                finishAlign(1 - m_alignFrom->side, other.rows().row(row).line);
            }
            return true;
        }
    }
    return SessionView::eventFilter(watched, event);
}

} // namespace chrono_compare
