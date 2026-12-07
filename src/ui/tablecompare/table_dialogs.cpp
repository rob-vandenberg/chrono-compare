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

#include "tablecompare/table_dialogs.h"

#include "settings/program_scale.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QSpinBox>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// table_dialogs.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

QDialogButtonBox* okAndCancel(QDialog* dialog)
{
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    return buttons;
}

void fillColumns(QComboBox& box, const TableDisplay& display, TableSide side, int current)
{
    for (int column = 0; column < display.columnCount(); ++column) {
        if (display.fileColumn(side, column) >= 0) {
            box.addItem(display.columnName(side, column), column);
        }
    }
    box.setCurrentIndex(std::max(0, box.findData(current)));
}

QLabel* valueLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

} // namespace

TableGoToDialog::TableGoToDialog(const TableDisplay& display, TableCursor& cursor, QWidget* parent)
    : QDialog(parent)
    , m_display(display)
    , m_cursor(cursor)
    , m_row(new QSpinBox)
    , m_column(new QComboBox)
{
    setWindowTitle(tr("Go To"));
    const TableSheet* sheet = display.session().sheet(cursor.side(), display.sheet());
    const int header = sheet == nullptr ? 0 : sheet->headerRows;
    m_row->setRange(1, std::max(1, sheet == nullptr ? 1 : int(sheet->rows.size()) - header));
    m_row->setValue(std::max(1, cursor.fileRow() - header + 1));
    fillColumns(*m_column, display, cursor.side(), cursor.column());
    auto* form = new QFormLayout(this);
    form->addRow(tr("&Row:"), m_row);
    form->addRow(tr("&Column:"), m_column);
    form->addRow(okAndCancel(this));
    m_row->setFocus();
    m_row->selectAll();
}

void TableGoToDialog::accept()
{
    const TableSheet* sheet = m_display.session().sheet(m_cursor.side(), m_display.sheet());
    if (sheet != nullptr) {
        const int row = m_display.displayRowOf(m_cursor.side(), m_row->value() - 1 + sheet->headerRows);
        if (row >= 0) {
            m_cursor.moveTo(row, m_column->currentData().toInt());
        }
    }
    QDialog::accept();
}

TableSortDialog::TableSortDialog(const TableDisplay& display, const TableCursor& cursor, QWidget* parent)
    : QDialog(parent)
    , m_column(new QComboBox)
    , m_direction(new QComboBox)
{
    setWindowTitle(tr("Sort"));
    fillColumns(*m_column, display, cursor.side(), cursor.column());
    m_direction->addItem(tr("Ascending"), false);
    m_direction->addItem(tr("Descending"), true);
    const bool isPart = cursor.firstRow() != cursor.lastRow()
        && cursor.selection() != TableCursor::Selection::Columns;
    auto* form = new QFormLayout(this);
    form->addRow(new QLabel(isPart ? tr("The selected rows are sorted in the file.")
                                   : tr("All rows are sorted in the file.")));
    form->addRow(tr("&Column:"), m_column);
    form->addRow(tr("&Order:"), m_direction);
    form->addRow(okAndCancel(this));
}

TableEditor::SortOrder TableSortDialog::order() const
{
    return {m_column->currentData().toInt(), m_direction->currentData().toBool()};
}

TableInfoDialog::TableInfoDialog(const TableDisplay& display, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Table Compare Info"));
    const TableSession& session = display.session();
    auto* grid = new QGridLayout;
    whenScaled(grid, [grid] { grid->setHorizontalSpacing(scaledSize(24)); });
    int row = 0;
    const auto addRow = [&](const QString& caption, const QString& left, const QString& right) {
        grid->addWidget(new QLabel(caption), row, 0);
        grid->addWidget(valueLabel(left), row, 1);
        grid->addWidget(valueLabel(right), row, 2);
        ++row;
    };
    const auto number = [](qint64 value) { return QLocale().toString(value); };
    const auto time = [&session](TableSide side) {
        const FileStamp& stamp = session.side(side).content.stamp;
        return stamp.exists ? QLocale().toString(QDateTime::fromMSecsSinceEpoch(stamp.modifiedNanoseconds / 1000000),
                                                 QLocale::ShortFormat)
                            : QString();
    };
    const auto ofSheet = [&](TableSide side, auto value) {
        const TableSheet* sheet = session.sheet(side, display.sheet());
        return sheet == nullptr ? QString() : number(value(*sheet));
    };
    const auto rowsOf = [](const TableSheet& sheet) { return qint64(sheet.rows.size()) - sheet.headerRows; };
    addRow(QString(), tr("Left"), tr("Right"));
    addRow(tr("File:"), session.side(TableSide::Left).path, session.side(TableSide::Right).path);
    addRow(tr("Modified:"), time(TableSide::Left), time(TableSide::Right));
    addRow(tr("Sheets:"), number(session.document(TableSide::Left).sheetCount()),
           number(session.document(TableSide::Right).sheetCount()));
    addRow(tr("Rows:"), ofSheet(TableSide::Left, rowsOf), ofSheet(TableSide::Right, rowsOf));
    if (const TableSheetComparison* compared = display.compared(); compared != nullptr && session.hasBothSides()) {
        const TableStatistics& statistics = compared->statistics;
        addRow(tr("Same rows:"), number(statistics.sameRows), number(statistics.sameRows));
        addRow(tr("Unimportant difference rows:"), number(statistics.unimportantRows),
               number(statistics.unimportantRows));
        addRow(tr("Important difference rows:"), number(statistics.importantRows), number(statistics.importantRows));
        addRow(tr("Orphan rows:"), number(statistics.leftOrphans), number(statistics.rightOrphans));
        const auto differs = [](const TableComparedColumn& column) {
            return column.kind != DifferenceKind::Same || column.namesDiffer;
        };
        addRow(tr("Difference columns:"), number(std::ranges::count_if(compared->columns, differs)), {});
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(grid);
    layout->addWidget(buttons);
}

} // namespace chrono_compare
