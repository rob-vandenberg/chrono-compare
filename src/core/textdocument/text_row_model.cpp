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

#include "textdocument/text_row_model.h"

#include "textdocument/text_document.h"

// --- Version ------------------------------------------------------------
// text_row_model.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

bool TextRowModel::isLineShown(int line) const
{
    if (!hidesLines()) {
        return true;
    }
    const int where = rowOfLine(line);
    if (where < 0 || where >= rowCount()) {
        return false;
    }
    const TextRow found = row(where);
    return found.hasLine() && found.line == line;
}

LineRowModel::LineRowModel(TextDocument& document, QObject* parent)
    : TextRowModel(parent)
    , m_document(document)
{
    connect(&document, &TextDocument::changed, this, [this](const TextChange& change) {
        if (change.removedLines() != change.insertedLines()) {
            emit rowsChanged();
        }
    });
    connect(&document, &TextDocument::contentReset, this, &TextRowModel::rowsChanged);
}

int LineRowModel::rowCount() const
{
    return m_document.lineCount();
}

TextRow LineRowModel::row(int row) const
{
    return {TextRow::Kind::Line, row, 0};
}

int LineRowModel::rowOfLine(int line) const
{
    return line;
}

SingleLineRowModel::SingleLineRowModel(TextDocument& document, QObject* parent)
    : TextRowModel(parent)
    , m_document(document)
{
    connect(&document, &TextDocument::changed, this, [this](const TextChange& change) {
        if (m_line >= 0) {
            setLine(mapPosition({m_line, 0}, change, !change.isWholeLines()).line);
        }
    });
    connect(&document, &TextDocument::contentReset, this, [this] { setLine(-1); });
}

void SingleLineRowModel::setLine(int line)
{
    line = std::min(line, m_document.lineCount() - 1);
    if (line != m_line) {
        m_line = line;
        emit rowsChanged();
    }
}

TextRow SingleLineRowModel::row(int) const
{
    if (m_line < 0) {
        return {TextRow::Kind::Gap, -1, 0};
    }
    return {m_document.isEndLine(m_line) ? TextRow::Kind::EndLine : TextRow::Kind::Line, m_line, 0};
}

} // namespace chrono_compare
