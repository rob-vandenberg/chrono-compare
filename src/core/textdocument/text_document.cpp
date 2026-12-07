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

#include "textdocument/text_document.h"

#include "textdocument/text_fragment.h"

#include <QScopedValueRollback>

// --- Version ------------------------------------------------------------
// text_document.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The place in the undo steps
// v0.0.12: Two documents change places
// v0.0.8: Initial release

namespace chrono_compare {

TextDocument::TextDocument(QObject* parent)
    : QObject(parent)
{
    ensureEndLine();
    m_edited.assign(m_lines.size(), 0);
}

void TextDocument::ensureEndLine()
{
    if (m_lines.empty() || m_lines.back().ending != LineEnding::None) {
        m_lines.push_back({});
    }
}

void TextDocument::setLines(TextLines lines)
{
    m_newLineEnding = dominantLineEnding(lines);
    m_lines = std::move(lines);
    ensureEndLine();
    m_edited.assign(m_lines.size(), 0);
    m_history.reset();
    emit contentReset();
    emit historyChanged();
    reportModified();
}

void TextDocument::swapContents(TextDocument& other)
{
    std::swap(m_lines, other.m_lines);
    std::swap(m_edited, other.m_edited);
    std::swap(m_history, other.m_history);
    std::swap(m_newLineEnding, other.m_newLineEnding);
    for (TextDocument* document : {this, &other}) {
        emit document->contentReset();
        emit document->historyChanged();
        document->reportModified();
    }
}

int TextDocument::fileLineCount() const
{
    return lineCount() - (m_lines.back().text.isEmpty() ? 1 : 0);
}

TextLines TextDocument::fileLines() const
{
    return TextLines(m_lines.begin(), m_lines.begin() + fileLineCount());
}

bool TextDocument::isEndLine(int line) const
{
    return line == lineCount() - 1 && m_lines.back().text.isEmpty();
}

TextPosition TextDocument::clamped(TextPosition position) const
{
    if (position.line < 0) {
        return {};
    }
    if (position.line >= lineCount()) {
        return end();
    }
    return {position.line, std::clamp(position.column, 0, lineLength(position.line))};
}

TextLines TextDocument::fragment(const TextRange& range) const
{
    const TextPosition start = clamped(range.start);
    const TextPosition last = clamped(range.end);
    TextLines lines(m_lines.begin() + start.line, m_lines.begin() + last.line + 1);
    lines.back().text.truncate(last.column);
    lines.back().ending = LineEnding::None;
    lines.front().text.remove(0, start.column);
    return lines;
}

QString TextDocument::text(const TextRange& range) const
{
    return fragmentText(fragment(range));
}

TextPosition TextDocument::replace(const TextRange& range, const QString& text, EditKind kind)
{
    return replace(range, textFragment(text, m_newLineEnding), kind);
}

TextPosition TextDocument::replace(const TextRange& range, const TextLines& newLines, EditKind kind)
{
    const TextPosition start = clamped(std::min(range.start, range.end));
    const TextPosition last = clamped(std::max(range.start, range.end));
    const TextPosition newEnd = fragmentEnd(start, newLines);
    if (start == last && newEnd == start) {
        return start;
    }
    beginGroup({start, last}, kind);
    m_history.add({start, fragment({start, last}), newLines, editedFlags(start.line, last.line), false});
    apply(start, last, newLines, nullptr);
    endGroup({newEnd, newEnd});
    return newEnd;
}

void TextDocument::rewriteLines(int firstLine, TextLines lines)
{
    const int count = int(lines.size());
    if (firstLine < 0 || count == 0 || firstLine + count > lineCount()) {
        return;
    }
    // The last line of a document never has an ending.
    if (firstLine + count == lineCount()) {
        lines.back().ending = LineEnding::None;
    }
    TextLines removed(m_lines.begin() + firstLine, m_lines.begin() + firstLine + count);
    if (removed == lines) {
        return;
    }
    beginGroup();
    m_history.add({{firstLine, 0}, std::move(removed), lines, editedFlags(firstLine, firstLine + count - 1), true});
    applyRewrite(firstLine, lines, nullptr);
    endGroup();
}

void TextDocument::applyRewrite(int firstLine, const TextLines& lines, const std::vector<char>* edited)
{
    for (size_t i = 0; i < lines.size(); ++i) {
        const size_t line = size_t(firstLine) + i;
        if (edited) {
            m_edited[line] = (*edited)[i];
        } else if (m_lines[line] != lines[i]) {
            m_edited[line] = 1;
        }
        m_lines[line] = lines[i];
    }
    const int last = firstLine + int(lines.size()) - 1;
    const TextPosition end{last, lineLength(last)};
    emit changed({{firstLine, 0}, end, end, true});
}

void TextDocument::apply(TextPosition start, TextPosition end, const TextLines& newLines,
                         const std::vector<char>* edited)
{
    const TextChange change{start, end, fragmentEnd(start, newLines), false};
    const size_t first = size_t(start.line);
    const size_t oldCount = size_t(end.line - start.line + 1);
    TextLines lines = newLines;
    lines.front().text.prepend(m_lines[first].text.left(start.column));
    lines.back().text += m_lines[size_t(end.line)].text.mid(end.column);
    lines.back().ending = m_lines[size_t(end.line)].ending;

    // Whole lines put in or taken out leave the line behind them as it was.
    std::vector<char> flags(lines.size(), 1);
    if (edited) {
        flags = *edited;
    } else if (change.isWholeLines()) {
        flags.back() = m_edited[size_t(end.line)];
    }

    const size_t newCount = lines.size();
    const auto common = std::ptrdiff_t(std::min(oldCount, newCount));
    const auto firstOffset = std::ptrdiff_t(first);
    std::move(lines.begin(), lines.begin() + common, m_lines.begin() + firstOffset);
    std::copy(flags.begin(), flags.begin() + common, m_edited.begin() + firstOffset);
    const auto line = m_lines.begin() + firstOffset + common;
    const auto flag = m_edited.begin() + firstOffset + common;
    if (newCount > oldCount) {
        m_lines.insert(line, std::make_move_iterator(lines.begin() + common), std::make_move_iterator(lines.end()));
        m_edited.insert(flag, flags.begin() + common, flags.end());
    } else {
        const auto gone = std::ptrdiff_t(oldCount - newCount);
        m_lines.erase(line, line + gone);
        m_edited.erase(flag, flag + gone);
    }
    emit changed(change);
}

std::vector<char> TextDocument::editedFlags(int first, int last) const
{
    return {m_edited.begin() + first, m_edited.begin() + last + 1};
}

void TextDocument::beginGroup(const TextSelection& before, EditKind kind)
{
    m_history.begin(kind, before);
}

void TextDocument::endGroup(const TextSelection& after)
{
    if (m_history.end(after)) {
        emit editingFinished();
        emit historyChanged();
        reportModified();
    }
}

void TextDocument::applyEdit(const TextEdit& edit, bool undo)
{
    const TextLines& from = undo ? edit.inserted : edit.removed;
    const TextLines& to = undo ? edit.removed : edit.inserted;
    const std::vector<char>* flags = undo ? &edit.editedBefore : nullptr;
    if (edit.rewrite) {
        applyRewrite(edit.start.line, to, flags);
    } else {
        apply(edit.start, fragmentEnd(edit.start, from), to, flags);
    }
}

std::optional<TextSelection> TextDocument::undo()
{
    if (!canUndo() || m_history.isOpen()) {
        return {};
    }
    const QScopedValueRollback replaying(m_replaying, true);
    const UndoGroup& group = m_history.takeUndo();
    const TextSelection selection = group.before;
    for (auto edit = group.edits.rbegin(); edit != group.edits.rend(); ++edit) {
        applyEdit(*edit, true);
    }
    emit editingFinished();
    emit historyChanged();
    reportModified();
    return selection;
}

std::optional<TextSelection> TextDocument::redo()
{
    if (!canRedo() || m_history.isOpen()) {
        return {};
    }
    const QScopedValueRollback replaying(m_replaying, true);
    const UndoGroup& group = m_history.takeRedo();
    const TextSelection selection = group.after;
    for (const TextEdit& edit : group.edits) {
        applyEdit(edit, false);
    }
    emit editingFinished();
    emit historyChanged();
    reportModified();
    return selection;
}

void TextDocument::forgetUndoSteps()
{
    m_history.forget();
    emit historyChanged();
}

void TextDocument::setSaved()
{
    m_history.setSaved();
    reportModified();
}

void TextDocument::reportModified()
{
    if (m_reportedModified != isModified()) {
        m_reportedModified = isModified();
        emit modifiedChanged(m_reportedModified);
    }
}

int TextDocument::nextEditedLine(int line) const
{
    for (int i = std::max(line + 1, 0); i < lineCount(); ++i) {
        if (isLineEdited(i)) {
            return i;
        }
    }
    return -1;
}

int TextDocument::previousEditedLine(int line) const
{
    for (int i = std::min(line, lineCount()) - 1; i >= 0; --i) {
        if (isLineEdited(i)) {
            return i;
        }
    }
    return -1;
}

} // namespace chrono_compare
