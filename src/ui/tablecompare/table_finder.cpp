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

#include "tablecompare/table_finder.h"

#include "textdocument/text_document.h"

#include <memory>

// --- Version ------------------------------------------------------------
// table_finder.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Find and Replace All search on another thread
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

// The cells of one side as they are on display: copies, for another thread.
struct SideCells
{
    TableSide side = TableSide::Left;
    std::shared_ptr<const TableSheet> sheet{};
    std::vector<int> fileRows{};    // by row on display; -1: a gap
    std::vector<int> fileColumns{}; // by column on display; -1: none

    bool operator==(const SideCells& other) const = default;
};

SideCells cellsOf(const TableDisplay& display, TableSide side)
{
    SideCells cells{side};
    if (const TableSheetComparison* compared = display.compared()) {
        const int own = side == TableSide::Left ? compared->place.left : compared->place.right;
        const TableDocument& document = display.session().document(side);
        if (own >= 0 && own < document.sheetCount()) {
            cells.sheet = document.snapshot()[size_t(own)];
        }
    }
    cells.fileRows.reserve(size_t(display.rowCount()));
    for (int row = 0; row < display.rowCount(); ++row) {
        cells.fileRows.push_back(display.fileRow(side, row));
    }
    for (int column = 0; column < display.columnCount(); ++column) {
        cells.fileColumns.push_back(display.fileColumn(side, column));
    }
    return cells;
}

QStringList rowCells(const SideCells& cells, int fileRow)
{
    if (cells.sheet == nullptr || fileRow < 0 || fileRow >= int(cells.sheet->rows.size())) {
        return {};
    }
    return cells.sheet->cells(fileRow);
}

// Nothing when there is no match in the cell.
std::optional<QString> replacedCell(const TextSearch& search, const QString& replaceWith, const QString& cell)
{
    if (!search.matches(cell)) {
        return std::nullopt;
    }
    LineSplitter splitter(0, false);
    splitter.feed(cell);
    splitter.finish();
    TextDocument document;
    document.setLines(splitter.takeLines());
    if (search.replaceAll(document, replaceWith) == 0) {
        return std::nullopt;
    }
    QString text;
    for (const TextLine& line : document.fileLines()) {
        text += line.text + lineEndingText(line.ending);
    }
    return text;
}

} // namespace

struct TableFinder::FindJob
{
    TableSession::ContentStamp stamp{};
    int sheet = 0;
    SearchOptions search{};
    std::vector<SideCells> sides{}; // the side of the cursor first
    qint64 start = 0;
    bool forward = true;
};

struct TableFinder::ReplaceJob
{
    TableSession::ContentStamp stamp{};
    SearchOptions search{};
    QString replaceWith{};
    std::vector<SideCells> sides{}; // those that are searched and can be edited
};

TableFinder::TableFinder(TableDisplay& display, TableCursor& cursor, TableEditor& editor, QObject* parent)
    : QObject(parent)
    , m_display(display)
    , m_cursor(cursor)
    , m_editor(editor)
{
}

bool TableFinder::isValid(const TextSearch& search)
{
    if (!search.isValid()) {
        emit message(search.errorText().isEmpty() ? tr("There is nothing to find.") : search.errorText());
        return false;
    }
    return true;
}

void TableFinder::find(bool forward)
{
    const TextSearch search(m_request.search);
    TableSession& session = m_display.session();
    if (session.isWorking() || !isValid(search) || !m_cursor.isValid()) {
        return;
    }
    // The cells of the side of the cursor come first, then those of the other one.
    FindJob job{session.contentStamp(), m_display.sheet(), m_request.search};
    for (const TableSide side : {m_cursor.side(), otherSide(m_cursor.side())}) {
        if (isSearched(side)) {
            job.sides.push_back(cellsOf(m_display, side));
        }
    }
    if (job.sides.empty()) {
        job.sides.push_back(cellsOf(m_display, m_cursor.side()));
    }
    const qint64 columns = m_display.columnCount();
    const qint64 total = columns * m_display.rowCount() * qint64(job.sides.size());
    const bool startsInside = job.sides.front().side == m_cursor.side();
    job.start = startsInside ? m_cursor.row() * columns + m_cursor.column() : forward ? -1 : total;
    job.forward = forward;
    session.setWorking(true);
    emit searching(true);
    auto shared = std::make_shared<const FindJob>(std::move(job));
    m_jobs.start([this, shared](const folders::JobToken& token) -> folders::BackgroundJobs::Delivery {
        const FindJob& work = *shared;
        const TextSearch search(work.search);
        const qint64 columns = qint64(work.sides.front().fileColumns.size());
        const qint64 cells = columns * qint64(work.sides.front().fileRows.size());
        const qint64 total = cells * qint64(work.sides.size());
        std::optional<Place> match;
        qint64 place = work.start;
        qint64 parsedRow = -1; // a row is split into its cells once
        QStringList parsed;
        for (qint64 step = 0; step < total; ++step) {
            place += work.forward ? 1 : -1;
            if (place < 0 || place >= total) {
                if (!work.search.wrap) {
                    break;
                }
                place = (place + total) % total;
            }
            const SideCells& side = work.sides[size_t(place / cells)];
            const int row = int(place % cells / columns);
            const int column = int(place % cells % columns);
            if (place / columns != parsedRow) {
                if (token.isCancelled()) {
                    return {};
                }
                parsedRow = place / columns;
                parsed = rowCells(side, side.fileRows[size_t(row)]);
            }
            const int own = side.fileColumns[size_t(column)];
            if (side.fileRows[size_t(row)] >= 0 && own >= 0 && search.matches(parsed.value(own))) {
                match = Place{side.side, row, column};
                break;
            }
        }
        return [this, shared, match] { takeFound(*shared, match); };
    });
}

void TableFinder::takeFound(const FindJob& job, std::optional<Place> place)
{
    TableSession& session = m_display.session();
    session.setWorking(false);
    emit searching(false);
    bool fits = session.contentStamp() == job.stamp && m_display.sheet() == job.sheet;
    for (const SideCells& side : job.sides) {
        fits = fits && cellsOf(m_display, side.side) == side;
    }
    if (!fits) {
        // The tables changed while they were searched: search them as they are now.
        find(job.forward);
        return;
    }
    if (place && m_cursor.isValid()) {
        m_cursor.select(place->side, place->row, place->column, TableCursor::Selection::Cells);
        emit message(QString());
        emit found();
        return;
    }
    emit message(tr("\"%1\" was not found.").arg(job.search.text));
}

void TableFinder::replace()
{
    const TextSearch search(m_request.search);
    if (m_display.session().isWorking() || !isValid(search)) {
        return;
    }
    if (isSearched(m_cursor.side()) && m_editor.canModify()) {
        if (const std::optional<QString> text = replacedCell(search, m_request.replaceWith, m_cursor.text())) {
            if (!m_editor.setCell(m_cursor.row(), m_cursor.column(), *text)) {
                return;
            }
        }
    }
    find(true);
}

void TableFinder::replaceAll()
{
    const TextSearch search(m_request.search);
    TableSession& session = m_display.session();
    if (session.isWorking() || !isValid(search)) {
        return;
    }
    ReplaceJob job{session.contentStamp(), m_request.search, m_request.replaceWith};
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        if (isSearched(side) && session.canEdit(side) && session.sheet(side, m_display.sheet()) != nullptr) {
            job.sides.push_back(cellsOf(m_display, side));
        }
    }
    session.setWorking(true);
    auto shared = std::make_shared<const ReplaceJob>(std::move(job));
    m_jobs.start([this, shared](const folders::JobToken& token) -> folders::BackgroundJobs::Delivery {
        const TextSearch search(shared->search);
        auto texts = std::make_shared<std::array<TableEditor::CellTexts, 2>>();
        int count = 0;
        for (const SideCells& side : shared->sides) {
            TableEditor::CellTexts& own = (*texts)[size_t(side.side)];
            for (const int fileRow : side.fileRows) {
                if (token.isCancelled()) {
                    return {};
                }
                if (side.sheet == nullptr || fileRow < 0 || fileRow >= int(side.sheet->rows.size())) {
                    continue;
                }
                const QStringList cells = side.sheet->cells(fileRow);
                for (const int column : side.fileColumns) {
                    if (column < 0 || column >= cells.size()) {
                        continue;
                    }
                    if (const std::optional<QString> text
                        = replacedCell(search, shared->replaceWith, cells.at(column))) {
                        own[fileRow].append({column, *text});
                        ++count;
                    }
                }
            }
        }
        return [this, shared, texts, count] { replacedAll(*shared, *texts, count); };
    });
}

void TableFinder::replacedAll(const ReplaceJob& job, const std::array<TableEditor::CellTexts, 2>& texts, int count)
{
    TableSession& session = m_display.session();
    session.setWorking(false);
    // Tables read anew meanwhile: the replacements were worked out for others, and are dropped.
    if (session.contentStamp() != job.stamp) {
        return;
    }
    for (const SideCells& side : job.sides) {
        m_editor.setCells(side.side, texts[size_t(side.side)]);
    }
    emit message(tr("%n cell(s) were changed.", nullptr, count));
}

} // namespace chrono_compare
