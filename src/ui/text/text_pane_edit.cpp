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

#include "text/text_pane.h"
#include "textdocument/document_operations.h"
#include "textdocument/line_columns.h"

#include <QApplication>
#include <QClipboard>
#include <QDrag>
#include <QMimeData>

// --- Version ------------------------------------------------------------
// text_pane_edit.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

// Marks a rectangle of text on the clipboard, so that it is pasted as one.
const QString blockFormat = QStringLiteral("application/x-chrono-compare-text-block");
constexpr qreal smallestPointSize = 4;
constexpr qreal largestPointSize = 72;

} // namespace

bool TextPane::edit(EditKind kind, const std::function<void()>& change)
{
    if (m_readOnly || !leaveHiddenLine()) {
        return false;
    }
    ++m_editing;
    m_document.beginGroup(selection(), kind);
    change();
    m_document.endGroup(selection());
    caretChanged(true);
    --m_editing;
    return true;
}

bool TextPane::leaveHiddenLine()
{
    if (m_gapRow >= 0 || hasSelection() || m_block || m_rows->isLineShown(m_caret.line)) {
        return true;
    }
    // A filter or an undo left the caret where nothing is shown: what cannot be
    // seen is not edited.
    const int from = caretRow();
    for (int distance = 0; distance < m_rows->rowCount(); ++distance) {
        for (const int row : {from + distance, from - distance}) {
            if (row >= 0 && row < m_rows->rowCount() && m_rows->row(row).hasLine()) {
                setCaretRow(row, 0);
                return true;
            }
        }
    }
    return false;
}

void TextPane::fillGap()
{
    if (m_gapRow < 0) {
        return;
    }
    const int row = m_gapRow;
    if (m_rows->row(row).kind == TextRow::Kind::Collapsed) {
        m_gapRow = -1;
        return;
    }
    m_rows->prepareInsertionAt(row);
    const TextPosition place = positionInGap(row);
    m_gapRow = -1;
    if (place.column > 0) {
        // Behind a last line without an ending.
        m_caret = m_document.replace({place, place}, QStringLiteral("\n"));
    } else {
        m_document.replace({place, place}, QStringLiteral("\n"));
        m_caret = place;
    }
    m_anchor = m_caret;
}

void TextPane::removeSelected()
{
    const QList<TextRange> ranges = selectedRanges();
    if (ranges.isEmpty()) {
        return;
    }
    if (m_block) {
        removeInBlock(false);
        return;
    }
    const TextPosition start = ranges.first().start;
    for (auto range = ranges.rbegin(); range != ranges.rend(); ++range) {
        m_document.replace(*range, QString());
    }
    m_moreRanges.clear();
    m_gapRow = -1;
    m_caret = m_anchor = m_document.clamped(start);
}

void TextPane::removeInBlock(bool backwards)
{
    BlockSelection block = *m_block;
    if (block.anchorColumn == block.caretColumn) {
        // A column without a width removes the character beside it.
        if (backwards && block.caretColumn > 0) {
            --block.caretColumn;
        } else if (!backwards) {
            ++block.caretColumn;
        }
        m_block = block;
    }
    const QList<TextRange> ranges = blockRanges();
    for (auto range = ranges.rbegin(); range != ranges.rend(); ++range) {
        m_document.replace(*range, QString());
    }
    const int column = std::min(block.anchorColumn, block.caretColumn);
    setBlockSelection({block.anchorRow, column, block.caretRow, column});
}

void TextPane::typeInBlock(const QString& text)
{
    const BlockSelection block = *m_block;
    const int left = std::min(block.anchorColumn, block.caretColumn);
    const QList<TextRange> ranges = blockRanges();
    for (auto range = ranges.rbegin(); range != ranges.rend(); ++range) {
        const QString& line = m_document.line(range->start.line);
        const int there = displayColumn(line, range->start.column, m_settings.tabStop);
        const QString padding(std::max(0, left - there), QLatin1Char(' '));
        m_document.replace(*range, padding + text);
    }
    const int column = left + int(text.size());
    setBlockSelection({block.anchorRow, column, block.caretRow, column});
}

void TextPane::insertText(const QString& text)
{
    edit(EditKind::Other, [&] {
        if (hasSelection()) {
            removeSelected();
        }
        m_block.reset();
        fillGap();
        m_caret = m_anchor = m_document.replace({m_caret, m_caret}, text);
    });
}

void TextPane::typeText(const QString& text)
{
    if (m_readOnly || text.isEmpty()) {
        return;
    }
    if (m_block) {
        edit(EditKind::Other, [&] { typeInBlock(text); });
        return;
    }
    const bool plain = !hasSelection() && m_gapRow < 0;
    edit(plain ? EditKind::Typing : EditKind::Other, [&] {
        removeSelected();
        fillGap();
        TextPosition end = m_caret;
        if (m_overwriting && plain && m_caret.column < m_document.lineLength(m_caret.line)) {
            end.column = nextCharacter(m_document.line(m_caret.line), m_caret.column);
        }
        m_caret = m_anchor = m_document.replace({m_caret, end}, text, EditKind::Typing);
    });
}

void TextPane::newLine()
{
    if (m_settings.singleLine) {
        return;
    }
    edit(EditKind::Other, [this] {
        removeSelected();
        m_block.reset();
        const bool inGap = m_gapRow >= 0;
        fillGap();
        QString indentation;
        if (m_settings.autoIndent && !inGap) {
            const QString& line = m_document.line(m_caret.line);
            indentation = line.left(std::min(indentationEnd(line), m_caret.column));
        }
        m_caret = m_anchor = m_document.replace({m_caret, m_caret}, QLatin1Char('\n') + indentation);
    });
}

void TextPane::tabulator()
{
    const auto [first, last] = selectedLines();
    if (hasSelection() && !m_block && first != last) {
        increaseIndent();
        return;
    }
    const IndentSettings indent{std::max(1, m_settings.tabStop), m_settings.insertSpaces};
    if (m_block) {
        typeText(indent.unit());
        return;
    }
    edit(EditKind::Typing, [&] {
        removeSelected();
        fillGap();
        QString text = QStringLiteral("\t");
        if (indent.insertSpaces) {
            const int column = caretDisplayColumn();
            text = QString(indent.tabStop - column % indent.tabStop, QLatin1Char(' '));
        }
        m_caret = m_anchor = m_document.replace({m_caret, m_caret}, text, EditKind::Typing);
    });
}

void TextPane::backspace()
{
    if (m_block) {
        edit(EditKind::Other, [this] { removeInBlock(true); });
        return;
    }
    if (hasSelection()) {
        deleteSelection();
        return;
    }
    if (m_readOnly || !leaveHiddenLine()) {
        return;
    }
    if (m_gapRow >= 0) {
        moveVertically(-1, false);
        return;
    }
    const QString& line = m_document.line(m_caret.line);
    if (m_caret.column == 0) {
        // Only together with a line that is on the screen.
        if (m_caret.line > 0 && m_rows->isLineShown(m_caret.line - 1) && !m_settings.singleLine) {
            const TextPosition end{m_caret.line - 1, m_document.lineLength(m_caret.line - 1)};
            edit(EditKind::Other, [&] { m_caret = m_anchor = m_document.replace({end, m_caret}, QString()); });
        }
        return;
    }
    const int tabStop = std::max(1, m_settings.tabStop);
    if (m_settings.backspaceUnindents && m_caret.column == indentationEnd(line)) {
        const int wanted = previousIndentation(m_document, m_caret.line, tabStop);
        int keep = 0;
        while (keep < m_caret.column && displayColumn(line, keep + 1, tabStop) <= wanted) {
            ++keep;
        }
        const QString filling(wanted - displayColumn(line, keep, tabStop), QLatin1Char(' '));
        const TextPosition start{m_caret.line, keep};
        edit(EditKind::Other, [&] { m_caret = m_anchor = m_document.replace({start, m_caret}, filling); });
        return;
    }
    const TextPosition start{m_caret.line, previousCharacter(line, m_caret.column)};
    edit(EditKind::Backspace, [&] {
        m_caret = m_anchor = m_document.replace({start, m_caret}, QString(), EditKind::Backspace);
    });
}

void TextPane::deleteForwards()
{
    if (m_block) {
        edit(EditKind::Other, [this] { removeInBlock(false); });
        return;
    }
    if (hasSelection()) {
        deleteSelection();
        return;
    }
    if (m_readOnly || m_gapRow >= 0 || !leaveHiddenLine()) {
        return;
    }
    const QString& line = m_document.line(m_caret.line);
    TextPosition end = m_caret;
    if (m_caret.column < line.size()) {
        end.column = nextCharacter(line, m_caret.column);
    } else if (m_caret.line + 1 < m_document.lineCount() && m_rows->isLineShown(m_caret.line + 1)
               && !m_settings.singleLine) {
        end = {m_caret.line + 1, 0};
    } else {
        return;
    }
    edit(EditKind::Delete, [&] {
        m_caret = m_anchor = m_document.replace({m_caret, end}, QString(), EditKind::Delete);
    });
}

void TextPane::undo()
{
    if (m_readOnly) {
        return;
    }
    ++m_editing;
    const std::optional<TextSelection> selection = m_document.undo();
    --m_editing;
    if (selection) {
        setSelection(*selection);
    }
}

void TextPane::redo()
{
    if (m_readOnly) {
        return;
    }
    ++m_editing;
    const std::optional<TextSelection> selection = m_document.redo();
    --m_editing;
    if (selection) {
        setSelection(*selection);
    }
}

std::unique_ptr<QMimeData> TextPane::selectedMimeData() const
{
    auto data = std::make_unique<QMimeData>();
    data->setText(selectedText());
    if (m_block) {
        data->setData(blockFormat, QByteArray("1"));
    }
    return data;
}

void TextPane::copy()
{
    if (hasSelection()) {
        QApplication::clipboard()->setMimeData(selectedMimeData().release());
    }
}

void TextPane::cut()
{
    if (!m_readOnly && hasSelection()) {
        copy();
        deleteSelection();
    }
}

void TextPane::paste()
{
    if (const QMimeData* data = QApplication::clipboard()->mimeData()) {
        pasteFrom(*data);
    }
}

void TextPane::pasteFrom(const QMimeData& data)
{
    if (!data.hasText() || data.text().isEmpty()) {
        return;
    }
    QString text = data.text();
    if (m_settings.singleLine) {
        // Up to the end of its first line: the pane has no room for more.
        text = text.section(QLatin1Char('\n'), 0, 0);
    }
    if (data.hasFormat(blockFormat)) {
        pasteBlock(text);
    } else if (m_block && !text.contains(QLatin1Char('\n'))) {
        typeText(text);
    } else {
        insertText(text);
    }
}

void TextPane::pasteBlock(const QString& text)
{
    edit(EditKind::Other, [&] {
        if (hasSelection()) {
            removeSelected();
        }
        fillGap();
        int column = caretDisplayColumn();
        int row = caretRow();
        if (m_block) {
            row = std::min(m_block->anchorRow, m_block->caretRow);
            column = m_block->caretColumn;
            m_block.reset();
        }
        const QStringList lines = text.split(QLatin1Char('\n'));
        int line = positionOf(row, 0).line;
        TextPosition end = m_caret;
        for (const QString& piece : lines) {
            if (line >= m_document.lineCount()) {
                m_document.replace({m_document.end(), m_document.end()}, QStringLiteral("\n"));
            }
            const QString& there = m_document.line(line);
            const int start = columnAtDisplay(there, column, m_settings.tabStop);
            const int display = displayColumn(there, start, m_settings.tabStop);
            const QString padding(std::max(0, column - display), QLatin1Char(' '));
            const TextPosition place{line, start};
            end = m_document.replace({place, place}, padding + piece);
            ++line;
        }
        m_caret = m_anchor = end;
    });
}

void TextPane::deleteSelection()
{
    if (hasSelection()) {
        edit(EditKind::Other, [this] { removeSelected(); });
    }
}

void TextPane::selectAll()
{
    setSelection({{0, 0}, m_document.end()});
}

void TextPane::deleteLine()
{
    if (m_readOnly || m_gapRow >= 0 || !leaveHiddenLine()) {
        return;
    }
    const TextRange line = unitAround(m_caret, SelectUnit::Line);
    edit(EditKind::Other, [&] { m_caret = m_anchor = m_document.replace(line, QString()); });
}

void TextPane::deleteToStartOfLine()
{
    if (m_readOnly || m_gapRow >= 0 || !leaveHiddenLine()) {
        return;
    }
    const TextPosition start{m_caret.line, 0};
    edit(EditKind::Other, [&] { m_caret = m_anchor = m_document.replace({start, m_caret}, QString()); });
}

void TextPane::deleteToEndOfLine()
{
    if (m_readOnly || m_gapRow >= 0 || !leaveHiddenLine()) {
        return;
    }
    const TextPosition end{m_caret.line, m_document.lineLength(m_caret.line)};
    edit(EditKind::Other, [&] { m_caret = m_anchor = m_document.replace({m_caret, end}, QString()); });
}

void TextPane::deleteWord()
{
    if (m_readOnly || m_gapRow >= 0 || !leaveHiddenLine()) {
        return;
    }
    const TextRange word = unitAround(m_caret, SelectUnit::Word);
    edit(EditKind::Other, [&] { m_caret = m_anchor = m_document.replace(word, QString()); });
}

void TextPane::deleteToStartOfWord()
{
    if (m_readOnly || m_gapRow >= 0 || !leaveHiddenLine()) {
        return;
    }
    if (m_caret.column == 0) {
        backspace();
        return;
    }
    const TextPosition start{m_caret.line, previousWordStart(m_document.line(m_caret.line), m_caret.column)};
    edit(EditKind::Other, [&] { m_caret = m_anchor = m_document.replace({start, m_caret}, QString()); });
}

void TextPane::deleteToEndOfWord()
{
    if (m_readOnly || m_gapRow >= 0 || !leaveHiddenLine()) {
        return;
    }
    const QString& line = m_document.line(m_caret.line);
    if (m_caret.column == line.size()) {
        deleteForwards();
        return;
    }
    const TextPosition end{m_caret.line, nextWordStart(line, m_caret.column)};
    edit(EditKind::Other, [&] { m_caret = m_anchor = m_document.replace({m_caret, end}, QString()); });
}

void TextPane::insertLineBefore()
{
    edit(EditKind::Other, [this] {
        const TextPosition start{m_caret.line, 0};
        m_document.replace({start, start}, QStringLiteral("\n"));
        m_gapRow = -1;
        m_caret = m_anchor = start;
    });
}

void TextPane::insertLineAfter()
{
    edit(EditKind::Other, [this] {
        const TextPosition end{m_caret.line, m_document.lineLength(m_caret.line)};
        m_gapRow = -1;
        m_caret = m_anchor = m_document.replace({end, end}, QStringLiteral("\n"));
    });
}

void TextPane::increaseIndent()
{
    if (!leaveHiddenLine()) {
        return;
    }
    const auto [first, last] = selectedLines();
    edit(EditKind::Other, [this, first = first, last = last] {
        chrono_compare::increaseIndent(m_document, first, last,
                                       {std::max(1, m_settings.tabStop), m_settings.insertSpaces});
    });
}

void TextPane::decreaseIndent()
{
    if (!leaveHiddenLine()) {
        return;
    }
    const auto [first, last] = selectedLines();
    edit(EditKind::Other, [this, first = first, last = last] {
        chrono_compare::decreaseIndent(m_document, first, last,
                                       {std::max(1, m_settings.tabStop), m_settings.insertSpaces});
    });
}

void TextPane::goToNextEdit()
{
    if (const int line = m_document.nextEditedLine(m_caret.line); line >= 0) {
        setCaret({line, 0});
    }
}

void TextPane::goToPreviousEdit()
{
    if (const int line = m_document.previousEditedLine(m_caret.line); line >= 0) {
        setCaret({line, 0});
    }
}

void TextPane::goTo(int line, int column)
{
    const TextPosition position = m_document.clamped({line, column});
    showRow(m_rows->rowOfLine(position.line));
    setCaret(position);
}

void TextPane::goToBookmark(int number)
{
    if (m_bookmarks && m_bookmarks->line(number) >= 0) {
        goTo(m_bookmarks->line(number), 0);
    }
}

void TextPane::toggleBookmark(int number)
{
    if (m_bookmarks) {
        m_bookmarks->toggle(number, m_caret.line);
    }
}

void TextPane::zoomIn()
{
    zoomTo(m_settings.font.pointSizeF() + 1);
}

void TextPane::zoomOut()
{
    zoomTo(m_settings.font.pointSizeF() - 1);
}

void TextPane::resetZoom()
{
    zoomTo(m_normalPointSize);
}

void TextPane::zoomTo(qreal pointSize)
{
    TextPaneSettings settings = m_settings;
    settings.font.setPointSizeF(std::clamp(pointSize, smallestPointSize, largestPointSize));
    const qreal normal = m_normalPointSize;
    setSettings(settings);
    m_normalPointSize = normal;
}

void TextPane::startDrag()
{
    // What is moved to somewhere else is removed here afterwards, from where it
    // is then; a drop on this pane does that itself.
    QList<TextRange> dragged = selectedRanges();
    const auto follow = connect(&m_document, &TextDocument::changed, this, [&dragged](const TextChange& change) {
        for (TextRange& range : dragged) {
            range = {mapPosition(range.start, change), mapPosition(range.end, change, true)};
        }
    });
    auto* drag = new QDrag(this);
    drag->setMimeData(selectedMimeData().release());
    const Qt::DropActions actions = m_readOnly ? Qt::CopyAction : Qt::CopyAction | Qt::MoveAction;
    const bool moved = drag->exec(actions, m_readOnly ? Qt::CopyAction : Qt::MoveAction) == Qt::MoveAction;
    disconnect(follow);
    if (!moved || drag->target() == viewport()) {
        return;
    }
    edit(EditKind::Other, [&] {
        for (auto range = dragged.rbegin(); range != dragged.rend(); ++range) {
            m_document.replace(*range, QString());
        }
    });
}

} // namespace chrono_compare
