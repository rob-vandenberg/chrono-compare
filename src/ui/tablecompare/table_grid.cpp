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

#include "tablecompare/table_grid.h"

#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "tablecompare/table_cell_edit.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QScrollBar>

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_grid.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

class StatusBox : public QWidget
{
public:
    explicit StatusBox(QWidget& grid)
        : QWidget(&grid)
        , m_grid(grid)
    {
        setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    }
    QSize sizeHint() const override { return {std::min(scaledSize(260), m_grid.width() / 2), 10}; }

private:
    QWidget& m_grid;
};

} // namespace

TableGrid::TableGrid(TableSide side, TableDisplay& display, TableCursor& cursor, TableEditor& editor,
                     TableColumnWidths& widths, QWidget* parent)
    : QAbstractScrollArea(parent)
    , m_side(side)
    , m_display(display)
    , m_cursor(cursor)
    , m_editor(editor)
    , m_widths(widths)
    , m_edit(new TableCellEdit(viewport()))
    , m_place(new QLabel)
    , m_editing(new QLabel)
{
    setFocusPolicy(Qt::StrongFocus);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    viewport()->setMouseTracking(true);
    setMouseTracking(true);

    auto* status = new StatusBox(*this);
    auto* layout = new QHBoxLayout(status);
    setScaledMargins(layout, {4, 0, 4, 0});
    setScaledSpacing(layout, 6);
    layout->addWidget(m_place, 1);
    layout->addWidget(m_editing, 2);
    for (QLabel* label : {m_place, m_editing}) {
        label->setTextFormat(Qt::PlainText);
    }
    whenScaled(status, [this] {
        QFont small = programFontAtFullSize();
        small.setPointSizeF(std::max(7.0, small.pointSizeF() - 1));
        for (QLabel* label : {m_place, m_editing}) {
            label->setFont(scaledFont(small));
            label->setMinimumWidth(1);
        }
    });
    addScrollBarWidget(status, Qt::AlignLeft);

    connect(&display, &TableDisplay::changed, this, [this] {
        updateScrollBars();
        showStatus();
        if (isEditing() && m_cursor.isValid()) {
            m_edit->moveTo(editPlace());
        }
        viewport()->update();
    });
    connect(&display, &TableDisplay::sheetAboutToChange, this, &TableGrid::commitEdit);
    connect(&widths, &TableColumnWidths::changed, this, [this] {
        updateScrollBars();
        viewport()->update();
    });
    connect(&cursor, &TableCursor::changed, this, [this] {
        followCursor();
        showStatus();
        viewport()->update();
    });
    connect(&display.session(), &TableSession::statusChanged, this, &TableGrid::showStatus);
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        commitEdit();
        viewport()->update();
        emit scrolled();
    });
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        commitEdit();
        viewport()->update();
    });
    connect(m_edit, &TableCellEdit::committed, this, [this](int down, int right) {
        m_editor.setCells(m_side, {{m_editRow, {{m_editColumn, m_edit->text()}}}});
        if (down != 0 || right != 0) {
            setFocus();
            m_cursor.moveTo(m_cursor.row() + down, m_cursor.column() + right);
        }
    });
    connect(m_edit, &TableCellEdit::cancelled, this, [this] { setFocus(); });
    showStatus();
}

void TableGrid::setLook(const TableLook& look)
{
    m_look = look;
    m_edit->setFont(look.font());
    QPalette colors = palette();
    const TextStyle& text = look.colors().style(TextElement::DefaultText);
    colors.setColor(QPalette::Base, text.background);
    colors.setColor(QPalette::Text, text.text);
    m_edit->setPalette(colors);
    updateScrollBars();
    viewport()->update();
}

void TableGrid::setRowNumbers(bool shown)
{
    m_rowNumbers = shown;
    updateScrollBars();
    viewport()->update();
}

void TableGrid::linkTo(TableGrid& other)
{
    for (TableGrid* from : {this, &other}) {
        TableGrid* to = from == this ? &other : this;
        connect(from->verticalScrollBar(), &QScrollBar::valueChanged, to->verticalScrollBar(), &QScrollBar::setValue);
        connect(from->horizontalScrollBar(), &QScrollBar::valueChanged, to->horizontalScrollBar(),
                &QScrollBar::setValue);
    }
}

// Places --------------------------------------------------------------------

int TableGrid::gutterWidth() const
{
    const int marks = m_look.spotSize() * 2 + scaledSize(10);
    if (!m_rowNumbers) {
        return marks;
    }
    const TableSheet* sheet = m_display.session().sheet(m_side, m_display.sheet());
    const int digits = std::max(2, int(QString::number(sheet == nullptr ? 0 : sheet->rows.size()).size()));
    return marks + m_look.digitsWidth(digits) + scaledSize(6);
}

int TableGrid::xOf(int column) const
{
    return gutterWidth() + m_widths.left(column) - horizontalScrollBar()->value();
}

int TableGrid::yOf(int row) const
{
    return m_look.headerHeight() + (row - topRow()) * m_look.rowHeight();
}

int TableGrid::rowAt(int y) const
{
    const int inRows = y - m_look.headerHeight();
    return inRows < 0 ? topRow() - 1 : topRow() + inRows / m_look.rowHeight();
}

int TableGrid::columnAt(int x) const
{
    return m_widths.columnAt(x - gutterWidth() + horizontalScrollBar()->value());
}

int TableGrid::edgeAt(const QPoint& point) const
{
    if (point.y() >= m_look.headerHeight() || point.x() < gutterWidth() - scaledSize(3)) {
        return -1;
    }
    const int near = scaledSize(4);
    for (int column = 0; column < m_display.columnCount(); ++column) {
        if (std::abs(xOf(column + 1) - point.x()) <= near) {
            return column;
        }
    }
    return -1;
}

int TableGrid::topRow() const
{
    return verticalScrollBar()->value();
}

void TableGrid::setTopRow(int row)
{
    verticalScrollBar()->setValue(row);
}

int TableGrid::rowsShown() const
{
    return std::max(1, (viewport()->height() - m_look.headerHeight()) / m_look.rowHeight());
}

QRect TableGrid::cellPlace(int row, int column) const
{
    return {xOf(column), yOf(row), m_widths.right(column) - m_widths.left(column), m_look.rowHeight()};
}

void TableGrid::updateScrollBars()
{
    verticalScrollBar()->setPageStep(rowsShown());
    verticalScrollBar()->setRange(0, std::max(0, m_display.rowCount() - rowsShown()));
    const int width = viewport()->width() - gutterWidth();
    horizontalScrollBar()->setPageStep(std::max(1, width));
    horizontalScrollBar()->setSingleStep(scaledSize(20));
    horizontalScrollBar()->setRange(0, std::max(0, m_widths.total() - width));
}

void TableGrid::followCursor()
{
    if (m_cursor.side() != m_side || !m_cursor.isValid() || m_drag == Drag::Columns) {
        return;
    }
    const int row = m_cursor.row();
    if (row < topRow()) {
        setTopRow(row);
    } else if (row >= topRow() + rowsShown()) {
        setTopRow(row - rowsShown() + 1);
    }
    if (m_cursor.selection() == TableCursor::Selection::Rows) {
        return;
    }
    const QRect place = cellPlace(row, m_cursor.column());
    if (place.left() < gutterWidth()) {
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - (gutterWidth() - place.left()));
    } else if (place.right() >= viewport()->width()) {
        const int over = std::min(place.right() - viewport()->width() + 1, place.left() - gutterWidth());
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() + over);
    }
}

void TableGrid::showStatus()
{
    const int fileRow = m_display.fileRow(m_side, m_cursor.row());
    const TableSheet* sheet = m_display.session().sheet(m_side, m_display.sheet());
    m_place->setText(fileRow < 0 || sheet == nullptr ? QString() : tr("Row %1").arg(fileRow - sheet->headerRows + 1));
    const bool isLoaded = m_display.session().side(m_side).state == TableSession::FileState::Loaded;
    m_editing->setText(isLoaded && m_display.session().isCompared() && !m_display.session().canEdit(m_side)
                           ? tr("Editing disabled")
                           : QString());
}

QString TableGrid::statusText() const
{
    return m_editing->text().isEmpty() ? m_place->text()
                                       : QStringLiteral("%1, %2").arg(m_place->text(), m_editing->text());
}

// Painting ------------------------------------------------------------------

void TableGrid::paintEvent(QPaintEvent*)
{
    QPainter painter(viewport());
    painter.fillRect(viewport()->rect(), m_look.colors().style(TextElement::EndOfFile).background);
    if (m_display.compared() == nullptr) {
        return;
    }
    const int last = std::min(m_display.rowCount(), topRow() + rowsShown() + 1);
    for (int row = topRow(); row < last; ++row) {
        paintRow(painter, row);
        paintGutter(painter, row);
    }
    paintHeader(painter);
}

void TableGrid::paintRow(QPainter& painter, int row)
{
    const TableSession& session = m_display.session();
    const TableComparedRow& compared = m_display.row(row);
    const int fileRow = m_display.fileRow(m_side, row);
    const int otherRow = m_display.fileRow(otherSide(m_side), row);
    const TableSheet* sheet = session.sheet(m_side, m_display.sheet());
    const TableSheet* otherSheet = session.sheet(otherSide(m_side), m_display.sheet());
    painter.save();
    painter.setClipRect(QRect(gutterWidth(), yOf(row), viewport()->width(), m_look.rowHeight()));
    if (fileRow < 0 || sheet == nullptr) {
        m_look.drawGap(painter, QRect(xOf(0), yOf(row), m_widths.total(), m_look.rowHeight()));
    } else {
        const QStringList cells = sheet->cells(fileRow);
        const bool hasOther = otherRow >= 0 && otherSheet != nullptr;
        const QStringList otherCells = hasOther ? otherSheet->cells(otherRow) : QStringList();
        const bool isLeft = m_side == TableSide::Left;
        for (int column = 0; column < m_display.columnCount(); ++column) {
            TableCellDrawing cell;
            cell.place = cellPlace(row, column);
            if (cell.place.right() < gutterWidth() || cell.place.left() > viewport()->width()) {
                continue;
            }
            const int own = m_display.fileColumn(m_side, column);
            if (own < 0) {
                m_look.drawGap(painter, cell.place);
                continue;
            }
            cell.text = cells.value(own);
            cell.other = otherCells.value(m_display.fileColumn(otherSide(m_side), column));
            cell.hasOther = hasOther;
            cell.isOrphan = compared.isOrphan();
            cell.isLeft = isLeft;
            cell.isStriped = (row & 1) != 0;
            cell.isNumber = session.side(m_side).reader.number(cell.text).has_value();
            cell.isSelected = m_cursor.side() == m_side && m_cursor.hasSelection() && m_cursor.isSelected(row, column);
            if (compared.kind != DifferenceKind::Same && session.hasBothSides()) {
                cell.kind = cell.isOrphan
                    ? compared.kind
                    : m_display.shown(session.comparer().compare(isLeft ? cell.text : cell.other,
                                                                 isLeft ? cell.other : cell.text,
                                                                 m_display.column(column).handling));
            }
            m_look.drawCell(painter, cell);
        }
    }
    if (row == m_cursor.row() && m_cursor.column() < m_display.columnCount()) {
        m_look.drawFrame(painter, cellPlace(row, m_cursor.column()), m_cursor.side() == m_side && hasFocus());
    }
    painter.restore();
}

void TableGrid::paintGutter(QPainter& painter, int row)
{
    const TextStyle& style = m_look.colors().style(TextElement::Gutter);
    const QRect place(0, yOf(row), gutterWidth(), m_look.rowHeight());
    painter.fillRect(place, style.background);
    m_look.drawGridLines(painter, place);
    const int size = m_look.spotSize();
    if (row == m_cursor.row()) {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_look.colors().bookmark);
        const int middle = place.center().y();
        painter.drawPolygon(QPolygon({QPoint(1, middle - size), QPoint(1, middle + size), QPoint(1 + size, middle)}));
        painter.restore();
    }
    const int fileRow = m_display.fileRow(m_side, row);
    if (fileRow < 0) {
        return;
    }
    const bool compares = m_display.session().hasBothSides();
    m_look.drawSpot(painter, {scaledSize(4) + size + size / 2, place.center().y()},
                    m_look.spotColor(compares ? m_display.rowKind(row) : DifferenceKind::Same,
                                     m_display.row(row).isOrphan()));
    if (m_rowNumbers) {
        const TableSheet* sheet = m_display.session().sheet(m_side, m_display.sheet());
        const bool isEdited = sheet->rows[size_t(fileRow)].edited;
        painter.setFont(m_look.font());
        painter.setPen(isEdited ? m_look.colors().bookmark : style.text);
        painter.drawText(place.adjusted(0, 0, -scaledSize(5), 0), int(Qt::AlignRight | Qt::AlignVCenter),
                         QString::number(fileRow - sheet->headerRows + 1));
    }
}

void TableGrid::paintHeader(QPainter& painter)
{
    const TextStyle& style = m_look.colors().style(TextElement::Gutter);
    const int height = m_look.headerHeight();
    painter.fillRect(QRect(0, 0, viewport()->width(), height), style.background);
    painter.save();
    painter.setClipRect(QRect(gutterWidth(), 0, viewport()->width(), height));
    for (int column = 0; column < m_display.columnCount(); ++column) {
        const QRect place(xOf(column), 0, m_widths.right(column) - m_widths.left(column), height);
        if (place.right() < gutterWidth() || place.left() > viewport()->width()) {
            continue;
        }
        const TableComparedColumn& compared = m_display.column(column);
        const bool compares = m_display.session().hasBothSides();
        m_look.drawHeader(painter, place, m_display.columnName(m_side, column),
                          compares ? m_display.shown(compared.kind) : DifferenceKind::Same,
                          compares && compared.namesDiffer);
        if (column == m_cursor.column()) {
            painter.save();
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(m_look.colors().bookmark);
            const int size = m_look.spotSize();
            const int middle = place.center().x();
            painter.drawPolygon(QPolygon({QPoint(middle - size, 0), QPoint(middle + size, 0), QPoint(middle, size)}));
            painter.restore();
        }
    }
    painter.restore();
    m_look.drawGridLines(painter, QRect(0, 0, gutterWidth(), height));
}

void TableGrid::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    updateScrollBars();
    emit scrolled();
}

// Editing -------------------------------------------------------------------

bool TableGrid::isEditing() const
{
    return !m_edit->isHidden();
}

void TableGrid::commitEdit()
{
    if (isEditing()) {
        m_edit->clearFocus();
    }
}

void TableGrid::startEdit(const QString& text, bool selectAll)
{
    if (!m_editor.canModify() || m_cursor.side() != m_side) {
        return;
    }
    m_cursor.moveTo(m_cursor.row(), m_cursor.column());
    followCursor();
    m_editRow = m_cursor.fileRow();
    m_editColumn = m_display.fileColumn(m_side, m_cursor.column());
    m_edit->start(editPlace(), text, selectAll);
}

QRect TableGrid::editPlace() const
{
    QRect place = cellPlace(m_cursor.row(), m_cursor.column()).adjusted(0, 0, -1, -1);
    place.setWidth(std::min(std::max(place.width(), scaledSize(80)), viewport()->width() - place.left()));
    return place;
}

void TableGrid::toggleEdit()
{
    if (isEditing()) {
        commitEdit();
        setFocus();
    } else {
        startEdit(m_cursor.text(), true);
    }
}

// Keys and mouse ------------------------------------------------------------

// What is typed is no shortcut, and Tab is a key of the grid itself.
bool TableGrid::event(QEvent* event)
{
    if (event->type() == QEvent::ShortcutOverride) {
        const auto* key = static_cast<QKeyEvent*>(event);
        const bool plain = key->modifiers() == Qt::NoModifier || key->modifiers() == Qt::ShiftModifier;
        if (plain && !key->text().isEmpty() && key->text().at(0).isPrint()) {
            event->accept();
            return true;
        }
    }
    if (event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) {
            keyPressEvent(key);
            return true;
        }
    }
    return QAbstractScrollArea::event(event);
}

bool TableGrid::moveCursor(QKeyEvent* event)
{
    if (event->modifiers() & (Qt::AltModifier | Qt::MetaModifier)) {
        return false;
    }
    const bool control = event->modifiers() & Qt::ControlModifier;
    bool extend = event->modifiers() & Qt::ShiftModifier;
    int row = m_cursor.row();
    int column = m_cursor.column();
    switch (event->key()) {
    case Qt::Key_Left:
        --column;
        break;
    case Qt::Key_Right:
        ++column;
        break;
    case Qt::Key_Up:
        if (control) {
            setTopRow(topRow() - 1);
            return true;
        }
        --row;
        break;
    case Qt::Key_Down:
        if (control) {
            setTopRow(topRow() + 1);
            return true;
        }
        ++row;
        break;
    case Qt::Key_PageUp:
        row -= rowsShown();
        break;
    case Qt::Key_PageDown:
        row += rowsShown();
        break;
    case Qt::Key_Home:
        column = 0;
        row = control ? 0 : row;
        break;
    case Qt::Key_End:
        column = m_display.columnCount() - 1;
        row = control ? m_display.rowCount() - 1 : row;
        break;
    case Qt::Key_Tab:
        ++column;
        extend = false;
        break;
    case Qt::Key_Backtab:
        --column;
        extend = false;
        break;
    default:
        return false;
    }
    m_cursor.moveTo(row, column, extend);
    return true;
}

void TableGrid::keyPressEvent(QKeyEvent* event)
{
    if (moveCursor(event)) {
        return;
    }
    const bool plain = !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
    if (plain && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
        startEdit(m_cursor.text(), true);
    } else if (event->key() == Qt::Key_Escape) {
        emit escaped();
    } else if (plain && event->key() == Qt::Key_Delete) {
        m_editor.clearCells();
    } else if (plain && !event->text().isEmpty() && event->text().at(0).isPrint()) {
        startEdit(event->text(), false);
    } else {
        QAbstractScrollArea::keyPressEvent(event);
    }
}

void TableGrid::focusInEvent(QFocusEvent* event)
{
    QAbstractScrollArea::focusInEvent(event);
    m_cursor.setSide(m_side);
    viewport()->update();
    emit focused();
}

void TableGrid::focusOutEvent(QFocusEvent* event)
{
    QAbstractScrollArea::focusOutEvent(event);
    viewport()->update();
}

void TableGrid::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton && event->button() != Qt::RightButton) {
        return;
    }
    const QPoint point = event->position().toPoint();
    const bool isLeft = event->button() == Qt::LeftButton;
    const bool extend = isLeft && (event->modifiers() & Qt::ShiftModifier) && m_cursor.side() == m_side;
    if (const int edge = edgeAt(point); edge >= 0 && isLeft) {
        m_drag = Drag::Edge;
        m_dragColumn = edge;
        m_dragStart = point.x();
        m_dragWidth = m_widths.width(edge);
        return;
    }
    const int row = rowAt(point.y());
    const int column = std::max(0, columnAt(point.x()));
    if (point.y() < m_look.headerHeight()) {
        if (columnAt(point.x()) >= 0 && point.x() >= gutterWidth()) {
            m_drag = isLeft ? Drag::Columns : Drag::None;
            const bool inSelection = m_cursor.side() == m_side
                && m_cursor.selection() == TableCursor::Selection::Columns && m_cursor.isSelected(0, column);
            if (isLeft || !inSelection) {
                m_cursor.select(m_side, m_cursor.row(), column, TableCursor::Selection::Columns, extend);
            }
        } else if (point.x() < gutterWidth() && isLeft) {
            m_cursor.setSide(m_side);
            m_cursor.selectAll();
        }
        return;
    }
    if (row < 0 || row >= m_display.rowCount()) {
        m_cursor.setSide(m_side);
        return;
    }
    if (isLeft) {
        emit rowClicked(row);
    }
    const bool inGutter = point.x() < gutterWidth();
    const bool inSelection =
        m_cursor.side() == m_side && m_cursor.hasSelection() && m_cursor.isSelected(row, column);
    if (!isLeft && inSelection) {
        return;
    }
    m_drag = !isLeft ? Drag::None : inGutter ? Drag::Rows : Drag::Cells;
    m_cursor.select(m_side, row, inGutter ? m_cursor.column() : column,
                    inGutter ? TableCursor::Selection::Rows : TableCursor::Selection::Cells, extend);
}

void TableGrid::dragTo(const QPoint& point)
{
    const int lastRow = m_display.rowCount() - 1;
    const int row = std::clamp(rowAt(point.y()), 0, std::max(0, lastRow));
    int column = columnAt(point.x());
    if (column < 0) {
        column = point.x() < gutterWidth() ? 0 : m_display.columnCount() - 1;
    }
    switch (m_drag) {
    case Drag::Cells:
        m_cursor.select(m_side, row, column, TableCursor::Selection::Cells, true);
        break;
    case Drag::Rows:
        m_cursor.select(m_side, row, m_cursor.column(), TableCursor::Selection::Rows, true);
        break;
    case Drag::Columns:
        m_cursor.select(m_side, m_cursor.row(), column, TableCursor::Selection::Columns, true);
        break;
    case Drag::Edge:
        m_widths.setWidth(m_dragColumn, m_dragWidth + (point.x() - m_dragStart) * 100.0 / programScale());
        break;
    case Drag::None:
        break;
    }
}

void TableGrid::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint point = event->position().toPoint();
    if (m_drag != Drag::None) {
        dragTo(point);
        return;
    }
    if (edgeAt(point) >= 0) {
        viewport()->setCursor(Qt::SplitHCursor);
    } else if (viewport()->cursor().shape() == Qt::SplitHCursor) {
        viewport()->unsetCursor();
    }
}

void TableGrid::mouseReleaseEvent(QMouseEvent*)
{
    m_drag = Drag::None;
}

void TableGrid::mouseDoubleClickEvent(QMouseEvent* event)
{
    const QPoint point = event->position().toPoint();
    if (event->button() != Qt::LeftButton) {
        return;
    }
    if (const int edge = edgeAt(point); edge >= 0) {
        m_widths.fitColumn(m_look, edge);
    } else if (point.y() >= m_look.headerHeight() && point.x() >= gutterWidth() && columnAt(point.x()) >= 0
               && rowAt(point.y()) < m_display.rowCount()) {
        m_drag = Drag::None;
        startEdit(m_cursor.text(), true);
    }
}

void TableGrid::contextMenuEvent(QContextMenuEvent* event)
{
    if (event->reason() == QContextMenuEvent::Keyboard && m_cursor.isValid()) {
        emit menuRequested(viewport()->mapToGlobal(cellPlace(m_cursor.row(), m_cursor.column()).bottomLeft()));
    } else {
        emit menuRequested(event->globalPos());
    }
}

void TableGrid::wheelEvent(QWheelEvent* event)
{
    // Shift turns the wheel sideways, as in every other view.
    if (event->modifiers() & Qt::ShiftModifier) {
        const int steps = event->angleDelta().y() != 0 ? event->angleDelta().y() : event->angleDelta().x();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - steps / 2);
        event->accept();
        return;
    }
    QAbstractScrollArea::wheelEvent(event);
}

} // namespace chrono_compare
