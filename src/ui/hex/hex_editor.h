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

#include "hex/hex_cursor.h"

// --- Version ------------------------------------------------------------
// hex_editor.h 0.0.14

// --- Version history ----------------------------------------------------
// v0.0.14: Text that is no hex is refused in the hex column
// v0.0.11: Initial release

namespace chrono_compare {

// Edits at the cursor: typing, the clipboard and copying to the other side.
class HexEditor : public QObject
{
    Q_OBJECT

public:
    HexEditor(HexSession& session, HexCursor& cursor, QObject* parent = nullptr);

    bool canEdit() const;
    // False: nothing that can be typed here.
    bool type(const QString& text);
    void backspace();
    void removeForward();

    bool canCopy() const { return m_cursor.hasSelection(); }
    void copy();
    void cut();
    void paste();
    bool canPaste() const;

    bool canCopyToOtherSide() const;
    void copyToOtherSide(HexSide from);

signals:
    void message(const QString& text);
    void notice(const QString& text); // for the status bar

private:
    void typeDigit(int digit);
    void replaceSelection(const HexPieces& inserted);
    void insertBytes(const QByteArray& bytes);
    HexSpans selectionSpans(const HexPieces& inserted) const;
    // Reads the bytes on another thread and hands them on.
    void collect(const std::vector<HexVisibleCells::Run>& runs, const std::function<void(const QByteArray&)>& done);
    void toClipboard(const QByteArray& bytes) const;

    HexSession& m_session;
    HexCursor& m_cursor;
    folders::BackgroundJobs m_jobs;
};

} // namespace chrono_compare
