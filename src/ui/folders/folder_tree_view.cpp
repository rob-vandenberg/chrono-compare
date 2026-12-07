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

#include "folders/folder_tree_view.h"

#include "settings/program_scale.h"

#include <QApplication>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QToolTip>

// --- Version ------------------------------------------------------------
// folder_tree_view.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: The icon of an archive
// v0.1.23: Every size follows the scale
// v0.0.15: Two or three panes
// v0.0.13: Lines named by hashes
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int iconSize = 16;
constexpr int indent = 18;
constexpr int firstIndent = 4;
constexpr int markerSize = 5;
constexpr int textMargin = 5;
constexpr int typingPause = 1000;

int cellIndent(const FolderRow& row)
{
    return scaledSize(firstIndent + row.depth * indent);
}

} // namespace

FolderTreeView::FolderTreeView(FolderRowModel& model, FolderSelection& selection, QWidget* parent)
    : QAbstractScrollArea(parent)
    , m_model(model)
    , m_selection(selection)
{
    setFocusPolicy(Qt::StrongFocus);
    setFrameShape(QFrame::NoFrame);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    connect(&model, &FolderRowModel::changed, this, &FolderTreeView::onModelChanged);
    connect(&selection, &FolderSelection::changed, viewport(), qOverload<>(&QWidget::update));
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        m_topKey = value > 0 && value < m_model.count() ? m_model.row(value).key : FolderRowKey();
        viewport()->update();
    });
}

void FolderTreeView::setScheme(const FolderColorScheme& scheme)
{
    m_scheme = scheme;
    viewport()->update();
}

void FolderTreeView::setColumns(const FolderColumns& columns)
{
    m_columns = columns;
    viewport()->update();
}

int FolderTreeView::centerWidth() const
{
    return scaledSize(m_centerWidth);
}

void FolderTreeView::setCenter(int width, DrawCenter draw)
{
    m_centerWidth = width;
    m_drawCenter = std::move(draw);
    viewport()->update();
}

void FolderTreeView::setPanes(const QList<Side>& panes, bool actionColumn)
{
    m_panes = panes;
    m_hasActionColumn = actionColumn;
    viewport()->update();
}

int FolderTreeView::paneWidth() const
{
    const int count = static_cast<int>(m_panes.size());
    const int between = (count - 1 + (m_hasActionColumn ? 1 : 0)) * centerWidth();
    return (viewport()->width() - between) / count;
}

int FolderTreeView::paneStart(Side side) const
{
    const qsizetype place = std::max<qsizetype>(0, m_panes.indexOf(side));
    return (m_hasActionColumn ? centerWidth() : 0) + static_cast<int>(place) * (paneWidth() + centerWidth());
}

// Between two panes both are meant; in the action column, and in the center of two panes, all.
SideMark FolderTreeView::sidesAt(int x) const
{
    if (m_hasActionColumn && x < centerWidth()) {
        return SideMark::all();
    }
    SideMark before{};
    for (const Side side : m_panes) {
        const int start = paneStart(side);
        if (x < start) {
            return m_panes.size() == 2 ? SideMark::all() : before.with(SideMark::only(side));
        }
        if (x < start + paneWidth() || side == m_panes.last()) {
            return SideMark::only(side);
        }
        before = SideMark::only(side);
    }
    return SideMark::all();
}

int FolderTreeView::rowHeight() const
{
    return std::max(fontMetrics().height() + scaledSize(2), scaledSize(iconSize) + scaledSize(2));
}

int FolderTreeView::rowAt(int y) const
{
    const int row = verticalScrollBar()->value() + y / rowHeight();
    return y >= 0 && row < m_model.count() ? row : -1;
}

int FolderTreeView::rowsPerPage() const
{
    return std::max(1, viewport()->height() / rowHeight());
}

void FolderTreeView::updateScrollBar()
{
    verticalScrollBar()->setPageStep(rowsPerPage());
    verticalScrollBar()->setRange(0, std::max(0, m_model.count() - rowsPerPage()));
}

void FolderTreeView::onModelChanged()
{
    const FolderRowKey top = m_topKey;
    updateScrollBar();
    if (!top.isNull()) {
        const int row = m_model.rowOfKey(top, verticalScrollBar()->value());
        if (row >= 0) {
            verticalScrollBar()->setValue(row);
        }
    }
    viewport()->update();
}

void FolderTreeView::scrollToRow(int row)
{
    if (row < 0) {
        return;
    }
    updateScrollBar();
    QScrollBar* bar = verticalScrollBar();
    if (row < bar->value()) {
        bar->setValue(row);
    } else if (row >= bar->value() + rowsPerPage()) {
        bar->setValue(row - rowsPerPage() + 1);
    }
}

void FolderTreeView::startPicking()
{
    m_isPicking = true;
    viewport()->setCursor(Qt::CrossCursor);
    setFocus();
}

void FolderTreeView::stopPicking()
{
    m_isPicking = false;
    viewport()->unsetCursor();
}

// --- Drawing --------------------------------------------------------------

void FolderTreeView::paintEvent(QPaintEvent* event)
{
    QPainter painter(viewport());
    painter.fillRect(event->rect(), m_scheme.background);
    const int height = rowHeight();
    const int total = m_model.count();
    const int current = m_selection.currentRow();
    const QRect center(m_hasActionColumn ? 0 : paneWidth(), 0, centerWidth(), height);
    QColor selected = m_scheme.selection;
    if (!hasFocus()) {
        selected = m_scheme.currentLine;
    }
    int y = 0;
    for (int index = verticalScrollBar()->value(); index < total && y < viewport()->height(); ++index, y += height) {
        const FolderRow& row = m_model.row(index);
        const QRect line(0, y, viewport()->width(), height);
        if (m_scheme.useStripes && index % 2 == 1) {
            painter.fillRect(line, m_scheme.stripe);
        }
        const SideMark sides = m_selection.sidesOf(row);
        const QColor tint = rowTint(*row.node);
        if (tint.isValid()) {
            painter.fillRect(line.adjusted(m_hasActionColumn ? centerWidth() : 0, 0, 0, 0), tint);
        }
        const auto paneRect = [&](Side side) {
            const int start = paneStart(side);
            const int end = side == m_panes.last() ? viewport()->width() : start + paneWidth();
            return QRect(start, y, end - start, height);
        };
        for (const Side side : std::as_const(m_panes)) {
            if (sides.has(side)) {
                painter.fillRect(paneRect(side), selected);
            }
        }
        if (sides.both() && !m_hasActionColumn) {
            painter.fillRect(center.translated(0, y), selected);
        }
        for (const Side side : std::as_const(m_panes)) {
            drawSide(painter, row, paneRect(side), side);
        }
        if (m_drawCenter) {
            m_drawCenter(painter, center.translated(0, y), row);
        } else {
            FolderIcons::drawResult(painter, center.translated(0, y), *row.node, m_scheme);
        }
        if (index == current) {
            // The focus marks the line on the sides it is on, also where there is no item.
            const SideMark marked = m_selection.currentSides();
            QRect frame;
            for (const Side side : std::as_const(m_panes)) {
                if (marked.has(side)) {
                    frame = frame.united(paneRect(side));
                }
            }
            if (marked.both()) {
                frame = line;
            }
            painter.setPen(QPen(hasFocus() ? m_scheme.text : m_scheme.border, 1, Qt::DotLine));
            painter.drawRect(frame.adjusted(0, 0, -1, -1));
        }
        painter.setPen(m_scheme.border);
        painter.drawLine(center.left(), y, center.left(), y + height - 1);
        painter.drawLine(center.right(), y, center.right(), y + height - 1);
        for (qsizetype pane = 1; m_hasActionColumn && pane < m_panes.size(); ++pane) {
            const int start = paneStart(m_panes.at(pane));
            painter.drawLine(start - centerWidth(), y, start - centerWidth(), y + height - 1);
            painter.drawLine(start - 1, y, start - 1, y + height - 1);
        }
    }
    if (total == 0) {
        drawMessage(painter);
    }
}

// In a merge the whole line shows what became of it.
QColor FolderTreeView::rowTint(const FolderNode& node) const
{
    if (!node.isMerge || node.isFolder) {
        return {};
    }
    const ItemStatus status = node.status[m_model.settings().view.ignoreUnimportant ? 1 : 0];
    if (status == ItemStatus::Unchanged || status == ItemStatus::Unknown) {
        return {};
    }
    QColor color = m_scheme.fileColor(node, Side::Left, m_model.settings().view);
    color.setAlpha(28);
    return color;
}

void FolderTreeView::drawMessage(QPainter& painter)
{
    const FolderNode* root = m_model.comparison().root();
    if (root == nullptr || root->scanState != ScanState::Failed) {
        return;
    }
    painter.setPen(m_scheme.different);
    for (const Side side : std::as_const(m_panes)) {
        const QRect pane(paneStart(side), 0, paneWidth(), viewport()->height());
        painter.drawText(pane.adjusted(scaledSize(10), scaledSize(10), -scaledSize(10), -scaledSize(10)), Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap,
                         root->errors[index(side)]);
    }
}

// Once for each version of a file, so that one that cannot be read is not tried for ever.
void FolderTreeView::askCrc(const FolderNode& node, Side side)
{
    const FolderEntry& entry = *node.entry(side);
    if (node.isFolder || entry.crc) {
        return;
    }
    const FolderRowKey line = folderNodeKey(node);
    const QByteArray key = QByteArray::number(line.first) + ' ' + QByteArray::number(line.second) + ' '
                         + QByteArray::number(static_cast<int>(side)) + ' '
                         + QByteArray::number(entry.size) + ' ' + QByteArray::number(entry.modified);
    if (!m_crcAsked.contains(key)) {
        m_crcAsked.insert(key);
        m_model.comparison().calculateCrc(&node, side);
    }
}

void FolderTreeView::drawTreeLines(QPainter& painter, const FolderRow& row, const QRect& cell, Side side)
{
    if (row.depth > 0 && !row.node->parent->has(side)) {
        return;
    }
    painter.setPen(QPen(m_scheme.border, 1, Qt::DotLine));
    const auto columnOf = [&cell](int depth) { return cell.left() + scaledSize(firstIndent + depth * indent) + scaledSize(iconSize) / 2; };
    for (int depth = 1; depth < row.depth && depth < 64; ++depth) {
        if (row.openLevels & (quint64(1) << depth)) {
            painter.drawLine(columnOf(depth - 1), cell.top(), columnOf(depth - 1), cell.bottom());
        }
    }
    if (row.depth > 0) {
        const int x = columnOf(row.depth - 1);
        painter.drawLine(x, cell.top(), x, row.isLast ? cell.center().y() : cell.bottom());
    }
}

void FolderTreeView::drawSide(QPainter& painter, const FolderRow& row, const QRect& area, Side side)
{
    const FolderNode& node = *row.node;
    const ViewSettings& view = m_model.settings().view;
    const QList<FolderColumns::Place> places = m_columns.places(area.width(), fontMetrics());
    const bool hasItem = node.has(side);
    const QColor fileColor = m_scheme.fileColor(node, side, view);
    painter.setClipRect(area);
    for (const FolderColumns::Place& place : places) {
        QRect cell(area.left() + place.left, area.top(), place.width, area.height());
        if (place.column == Column::Name) {
            drawTreeLines(painter, row, cell, side);
            if (!hasItem) {
                continue;
            }
            const int start = cell.left() + cellIndent(row);
            if (row.depth > 0) {
                painter.setPen(QPen(m_scheme.border, 1, Qt::DotLine));
                painter.drawLine(start - scaledSize(indent) + scaledSize(iconSize) / 2, cell.center().y(), start, cell.center().y());
            }
            if (node.isFolder || node.entry(side)->isArchive) {
                const FolderIcon icon = folderIcon(node, side, row.isOpen, m_scheme, view);
                painter.drawPixmap(start, cell.center().y() - scaledSize(iconSize) / 2 + 1,
                                   m_icons.pixmap(icon, scaledSize(iconSize), devicePixelRatioF()));
                cell.setLeft(start + scaledSize(iconSize) + scaledSize(textMargin));
                painter.setPen(!node.isFolder      ? fileColor
                               : node.isExcluded() ? m_scheme.filteredOut
                                                   : m_scheme.text);
            } else {
                painter.fillRect(QRect(start + scaledSize(2), cell.center().y() - scaledSize(markerSize) / 2, scaledSize(markerSize), scaledSize(markerSize)),
                                 fileColor);
                cell.setLeft(start + scaledSize(markerSize) + scaledSize(textMargin) + 1);
                painter.setPen(fileColor);
            }
            const QString text = folderCellText(node, side, Column::Name);
            painter.drawText(cell, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                             fontMetrics().elidedText(text, Qt::ElideRight, cell.width()));
            continue;
        }
        if (!hasItem) {
            continue;
        }
        if (place.column == Column::Crc) {
            askCrc(node, side);
        }
        painter.setPen(node.isFolder ? m_scheme.folderInfo : fileColor);
        const bool isNumber = place.column == Column::Size;
        cell.adjust(scaledSize(textMargin), 0, -scaledSize(textMargin), 0);
        const QString text = folderCellText(node, side, place.column);
        painter.drawText(cell, (isNumber ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter | Qt::TextSingleLine,
                         fontMetrics().elidedText(text, Qt::ElideRight, cell.width()));
    }
    painter.setClipping(false);
}

void FolderTreeView::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    updateScrollBar();
}

void FolderTreeView::changeEvent(QEvent* event)
{
    QAbstractScrollArea::changeEvent(event);
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        updateScrollBar();
        viewport()->update();
    }
}

void FolderTreeView::focusInEvent(QFocusEvent*)
{
    viewport()->update();
}

void FolderTreeView::focusOutEvent(QFocusEvent*)
{
    viewport()->update();
}

// The whole text of a name that is cut off, or why an item could not be read.
bool FolderTreeView::viewportEvent(QEvent* event)
{
    if (event->type() != QEvent::ToolTip) {
        return QAbstractScrollArea::viewportEvent(event);
    }
    const auto* help = static_cast<QHelpEvent*>(event);
    const int row = rowAt(help->pos().y());
    const SideMark sides = sidesAt(help->pos().x());
    QString text;
    if (row >= 0 && sides.isSingle()) {
        const Side side = sides.left ? Side::Left : (sides.right ? Side::Right : Side::Center);
        const FolderNode& node = *m_model.row(row).node;
        if (node.has(side)) {
            text = node.errors[index(side)].isEmpty() ? node.entry(side)->error : node.errors[index(side)];
            const QString name = folderCellText(node, side, Column::Name);
            const int room = m_columns.places(paneWidth(), fontMetrics()).first().width
                           - cellIndent(m_model.row(row)) - scaledSize(iconSize) - scaledSize(textMargin);
            if (text.isEmpty() && fontMetrics().horizontalAdvance(name) > room) {
                text = name;
            }
        }
    }
    QToolTip::showText(help->globalPos(), text, viewport());
    return true;
}

// --- Mouse ----------------------------------------------------------------

void FolderTreeView::mousePressEvent(QMouseEvent* event)
{
    const int row = rowAt(event->position().toPoint().y());
    const SideMark sides = sidesAt(event->position().toPoint().x());
    if (m_isPicking) {
        if (event->button() == Qt::LeftButton && row >= 0) {
            stopPicking();
            emit picked(m_model.row(row).node, sides);
        } else {
            stopPicking();
        }
        return;
    }
    if (row < 0) {
        m_selection.clear();
        return;
    }
    if (event->button() == Qt::RightButton) {
        const SideMark selected = m_selection.sidesOf(m_model.row(row));
        const bool isSelected = sides.isSingle() ? selected.with(sides) == selected : selected.any();
        if (!isSelected) {
            m_selection.select(row, sides);
            m_anchor = row;
            m_anchorSides = sides;
        }
        return;
    }
    if (event->button() != Qt::LeftButton) {
        return;
    }
    if (event->modifiers() & Qt::ControlModifier) {
        m_selection.toggle(row, sides);
        m_anchor = row;
        m_anchorSides = sides;
    } else if (event->modifiers() & Qt::ShiftModifier) {
        const int from = m_anchor >= 0 ? m_anchor : std::max(0, m_selection.currentRow());
        m_selection.selectRange(from, row, m_anchorSides.with(sides), false);
        m_selection.setCurrent(row, sides);
    } else {
        const SideMark selected = m_selection.sidesOf(m_model.row(row));
        m_pressed = event->position().toPoint();
        m_pressedRow = row;
        m_pressedSides = sides;
        // What is selected already may be dragged to the other side; other lines are swiped over.
        m_mayDrag = m_panes.size() == 2 && sides.isSingle() && selected.with(sides) == selected;
        if (!m_mayDrag) {
            m_selection.select(row, sides);
            m_anchor = row;
            m_anchorSides = sides;
            m_isSwiping = true;
        }
    }
}

// A swipe over the lines selects them; one that crosses the center selects both sides.
void FolderTreeView::mouseMoveEvent(QMouseEvent* event)
{
    if (m_mayDrag) {
        if ((event->position().toPoint() - m_pressed).manhattanLength() >= QApplication::startDragDistance()) {
            m_mayDrag = false;
            emit dragRequested(m_pressedSides.left ? Side::Left : Side::Right);
        }
        return;
    }
    if (!m_isSwiping || m_anchor < 0 || m_model.count() == 0) {
        return;
    }
    const QPoint position = event->position().toPoint();
    if (position.y() < 0) {
        verticalScrollBar()->setValue(verticalScrollBar()->value() - 1);
    } else if (position.y() > viewport()->height()) {
        verticalScrollBar()->setValue(verticalScrollBar()->value() + 1);
    }
    int row = rowAt(std::clamp(position.y(), 0, viewport()->height() - 1));
    row = row < 0 ? m_model.count() - 1 : row;
    const SideMark here = sidesAt(position.x());
    const SideMark sides = m_anchorSides.with(here);
    if (row == m_selection.currentRow() && sides == m_selection.currentSides()) {
        return;
    }
    m_selection.selectRange(m_anchor, row, sides, false);
    m_selection.setCurrent(row, sides);
}

void FolderTreeView::mouseReleaseEvent(QMouseEvent*)
{
    // It was a click after all.
    if (std::exchange(m_mayDrag, false) && m_pressedRow < m_model.count()) {
        m_selection.select(m_pressedRow, m_pressedSides);
        m_anchor = m_pressedRow;
        m_anchorSides = m_pressedSides;
    }
    m_isSwiping = false;
}

void FolderTreeView::mouseDoubleClickEvent(QMouseEvent* event)
{
    const int row = rowAt(event->position().toPoint().y());
    if (event->button() == Qt::LeftButton && row >= 0) {
        emit activated(m_model.row(row).node, sidesAt(event->position().toPoint().x()));
    }
}

void FolderTreeView::contextMenuEvent(QContextMenuEvent* event)
{
    if (event->reason() == QContextMenuEvent::Mouse) {
        emit menuRequested(event->globalPos());
        return;
    }
    const int row = m_selection.currentRow();
    const int x = m_selection.currentSides().left ? scaledSize(iconSize) : rightPaneStart() + scaledSize(iconSize);
    emit menuRequested(viewport()->mapToGlobal(QPoint(x, (row - verticalScrollBar()->value() + 1) * rowHeight())));
}

// --- Keyboard -------------------------------------------------------------

void FolderTreeView::moveTo(int row, bool extend, bool keepSelection)
{
    if (m_model.count() == 0) {
        return;
    }
    row = std::clamp(row, 0, m_model.count() - 1);
    const SideMark sides = m_selection.currentSides();
    if (extend) {
        if (m_anchor < 0) {
            m_anchor = std::max(0, m_selection.currentRow());
        }
        m_selection.selectRange(m_anchor, row, sides, false);
        m_selection.setCurrent(row, sides);
    } else if (keepSelection) {
        m_selection.setCurrent(row, sides);
        m_anchor = row;
    } else {
        m_selection.select(row, sides);
        m_anchor = row;
        m_anchorSides = sides;
    }
    scrollToRow(row);
}

void FolderTreeView::openOrClose(bool open)
{
    const FolderNode* node = m_selection.currentNode();
    if (node != nullptr && node->isFolder) {
        m_model.setOpen(node, open);
    }
}

bool FolderTreeView::handleKey(QKeyEvent* event)
{
    const bool shift = event->modifiers() & Qt::ShiftModifier;
    const bool control = event->modifiers() & Qt::ControlModifier;
    const int current = m_selection.currentRow();
    switch (event->key()) {
    case Qt::Key_Up:
        moveTo(current - 1, shift, control);
        return true;
    case Qt::Key_Down:
        moveTo(current + 1, shift, control);
        return true;
    case Qt::Key_PageUp:
        moveTo(current - rowsPerPage() + 1, shift, control);
        return true;
    case Qt::Key_PageDown:
        moveTo(current + rowsPerPage() - 1, shift, control);
        return true;
    case Qt::Key_Home:
        moveTo(0, shift, control);
        return true;
    case Qt::Key_End:
        moveTo(m_model.count() - 1, shift, control);
        return true;
    case Qt::Key_Left:
    case Qt::Key_Right: {
        if (control || (event->modifiers() & Qt::AltModifier)) {
            return false;
        }
        // In three panes a key goes to the next pane.
        const bool toLeft = event->key() == Qt::Key_Left;
        Side side = toLeft ? m_panes.first() : m_panes.last();
        const SideMark now = m_selection.currentSides();
        if (m_panes.size() == 3 && now.isSingle() && now.has(toLeft ? m_panes.last() : m_panes.first())) {
            side = m_panes.at(1);
        }
        if (shift) {
            m_selection.limitTo(side);
        } else if (current >= 0) {
            m_selection.select(current, SideMark::only(side));
        }
        return true;
    }
    case Qt::Key_Space:
        m_selection.toggle(current, m_selection.currentSides());
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (const FolderNode* node = m_selection.currentNode()) {
            emit activated(node, m_selection.currentSides());
        }
        return true;
    case Qt::Key_Plus:
        openOrClose(true);
        return true;
    case Qt::Key_Minus:
        openOrClose(false);
        return true;
    case Qt::Key_Asterisk:
        if (const FolderNode* node = m_selection.currentNode(); node != nullptr && node->isFolder) {
            m_model.openSubfolders(node);
        }
        return true;
    case Qt::Key_Delete:
        emit deleteRequested();
        return true;
    case Qt::Key_Backspace:
        emit upRequested();
        return true;
    case Qt::Key_Escape:
        if (!m_isPicking) {
            return false;
        }
        stopPicking();
        return true;
    default:
        return false;
    }
}

void FolderTreeView::keyPressEvent(QKeyEvent* event)
{
    if (handleKey(event)) {
        return;
    }
    const QString text = event->text();
    if (!(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier)) && !text.isEmpty() && text.at(0).isPrint()) {
        searchName(text);
        return;
    }
    event->ignore();
}

// Typing the start of a name goes to it.
void FolderTreeView::searchName(const QString& text)
{
    if (!m_typedAt.isValid() || m_typedAt.elapsed() > typingPause) {
        m_typed.clear();
    }
    m_typedAt.start();
    m_typed += text;
    const int total = m_model.count();
    const int from = std::max(0, m_selection.currentRow()) + (m_typed.size() == 1 ? 1 : 0);
    const SideMark sides = m_selection.currentSides();
    for (int step = 0; step < total; ++step) {
        const int row = (from + step) % total;
        const FolderNode& node = *m_model.row(row).node;
        for (const Side side : std::as_const(m_panes)) {
            if (sides.has(side) && node.has(side)
                && node.entry(side)->name.startsWith(m_typed, Qt::CaseInsensitive)) {
                moveTo(row, false, false);
                return;
            }
        }
    }
}

} // namespace chrono_compare
