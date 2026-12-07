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

#include <QObject>

// --- Version ------------------------------------------------------------
// text_row_model.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Lines shown with numbers of their own
// v0.0.8: Initial release

namespace chrono_compare {

class TextDocument;

// One row of a text pane.
struct TextRow
{
    enum class Kind {
        Line,
        EndLine,   // the empty end behind the last line of the file
        Gap,       // no line on this side
        Collapsed, // stands for hidden rows
    };
    Kind kind = Kind::Line;
    int line = -1;   // Line and EndLine: the line; Collapsed: the first hidden one or -1
    int hidden = 0;  // Collapsed: how many rows are hidden

    bool hasLine() const { return kind == Kind::Line || kind == Kind::EndLine; }
};

// Which rows a pane shows. Lines appear in their order, each at most once. A
// model follows the edits of its document by itself.
class TextRowModel : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    virtual int rowCount() const = 0;
    virtual TextRow row(int row) const = 0;
    // The row that shows the line; for a hidden line the nearest row.
    virtual int rowOfLine(int line) const = 0;
    // Whether some lines may have no row of their own.
    virtual bool hidesLines() const { return false; }
    bool isLineShown(int line) const;
    // The number a line is shown with, and the largest one, for its room.
    virtual int shownNumber(int line) const { return line + 1; }
    virtual int largestNumber(int lineCount) const { return lineCount; }
    // A line is about to be put in the place of this gap row.
    virtual void prepareInsertionAt(int row) { Q_UNUSED(row) }

signals:
    void rowsChanged();
};

// Every line of a document is a row.
class LineRowModel : public TextRowModel
{
    Q_OBJECT

public:
    explicit LineRowModel(TextDocument& document, QObject* parent = nullptr);

    int rowCount() const override;
    TextRow row(int row) const override;
    int rowOfLine(int line) const override;

private:
    TextDocument& m_document;
};

// A single row: one line of a document, or a gap.
class SingleLineRowModel : public TextRowModel
{
    Q_OBJECT

public:
    explicit SingleLineRowModel(TextDocument& document, QObject* parent = nullptr);

    // -1 shows a gap.
    void setLine(int line);
    int shownLine() const { return m_line; }

    int rowCount() const override { return 1; }
    TextRow row(int row) const override;
    int rowOfLine(int) const override { return 0; }
    bool hidesLines() const override { return true; }

private:
    TextDocument& m_document;
    int m_line = -1;
};

} // namespace chrono_compare
