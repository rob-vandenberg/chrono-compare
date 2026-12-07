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

#include "textdocument/undo_history.h"

#include <QObject>

#include <optional>

// --- Version ------------------------------------------------------------
// text_document.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: The place in the undo steps
// v0.0.12: Two documents change places
// v0.0.8: Initial release

namespace chrono_compare {

// A text being edited, without any window. It always has a last line without
// an ending; after a file that ends with a line ending that line is empty and
// is not a line of the file.
class TextDocument : public QObject
{
    Q_OBJECT

public:
    explicit TextDocument(QObject* parent = nullptr);

    // A newly read file: forgets the undo steps and is not modified.
    void setLines(TextLines lines);
    // The lines as they are written to a file.
    TextLines fileLines() const;
    // Both with their undo steps and what is not saved.
    void swapContents(TextDocument& other);
    int fileLineCount() const;

    int lineCount() const { return int(m_lines.size()); }
    const QString& line(int line) const { return m_lines[size_t(line)].text; }
    int lineLength(int line) const { return int(m_lines[size_t(line)].text.size()); }
    LineEnding ending(int line) const { return m_lines[size_t(line)].ending; }
    // The ending new lines get.
    LineEnding newLineEnding() const { return m_newLineEnding; }
    void setNewLineEnding(LineEnding ending) { m_newLineEnding = ending; }
    // Whether the line is the empty end behind the last line ending.
    bool isEndLine(int line) const;

    TextPosition end() const { return {lineCount() - 1, lineLength(lineCount() - 1)}; }
    TextPosition clamped(TextPosition position) const;
    TextLines fragment(const TextRange& range) const;
    QString text(const TextRange& range) const;

    // Replaces a range; returns where the new text ends.
    TextPosition replace(const TextRange& range, const TextLines& fragment, EditKind kind = EditKind::Other);
    TextPosition replace(const TextRange& range, const QString& text, EditKind kind = EditKind::Other);
    // Gives lines other content, one for one: positions stay on their lines.
    void rewriteLines(int firstLine, TextLines lines);

    // Everything between is undone as one step. Groups may be nested.
    void beginGroup(const TextSelection& before = {}, EditKind kind = EditKind::Other);
    void endGroup(const TextSelection& after = {});
    // The next typed character starts a new step.
    void closeUndoStep() { m_history.close(); }

    bool canUndo() const { return m_history.canUndo(); }
    bool canRedo() const { return m_history.canRedo(); }
    // The selection to show afterwards; nothing when there was no step.
    std::optional<TextSelection> undo();
    std::optional<TextSelection> redo();
    // Keeps the edits and whether they are saved.
    void forgetUndoSteps();

    // How many steps can be undone; the same step has the same number when it is undone and done again.
    int undoPosition() const { return m_history.position(); }
    // Whether the change told about is an undo or a redo.
    bool isReplaying() const { return m_replaying; }
    bool isModified() const { return m_history.isModified(); }
    void setSaved();

    bool isLineEdited(int line) const { return m_edited[size_t(line)] != 0; }
    // The first edited line after, or the last one before; -1 when there is none.
    int nextEditedLine(int line) const;
    int previousEditedLine(int line) const;

signals:
    // Per edit; the document must not be edited from here.
    void changed(const chrono_compare::TextChange& change);
    // Once after a whole group, an undo or a redo.
    void editingFinished();
    void contentReset();
    void modifiedChanged(bool modified);
    void historyChanged();

private:
    void apply(TextPosition start, TextPosition end, const TextLines& newLines, const std::vector<char>* edited);
    void applyRewrite(int firstLine, const TextLines& lines, const std::vector<char>* edited);
    void applyEdit(const TextEdit& edit, bool undo);
    std::vector<char> editedFlags(int first, int last) const;
    void ensureEndLine();
    void reportModified();

    TextLines m_lines;
    std::vector<char> m_edited; // per line
    UndoHistory m_history;
    LineEnding m_newLineEnding = LineEnding::LineFeed;
    bool m_reportedModified = false;
    bool m_replaying = false;
};

} // namespace chrono_compare
