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

#include "hex/hex_pane.h"

#include "hex/hex_values.h"
#include "home/dropped_urls.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QApplication>
#include <QDragEnterEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QScrollBar>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_pane.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 mostScrollValues = 1000000000;

} // namespace

HexPane::HexPane(HexSide side, HexSession& session, HexCursor& cursor, HexEditor& editor, QWidget* parent)
    : QAbstractScrollArea(parent)
    , m_side(side)
    , m_session(session)
    , m_cursor(cursor)
    , m_editor(editor)
    , m_corner(new QLabel)
    , m_selectionCorner(new QLabel)
{
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    viewport()->setCursor(Qt::IBeamCursor);
    setAttribute(Qt::WA_InputMethodEnabled);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    m_corner->setObjectName(QStringLiteral("corner"));
    auto* corners = new QWidget;
    corners->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    auto* layout = new QHBoxLayout(corners);
    setScaledMargins(layout, {4, 0, 8, 0});
    setScaledSpacing(layout, 12);
    layout->addWidget(m_corner);
    layout->addWidget(m_selectionCorner);
    whenScaled(this, [this] {
        m_corner->setMinimumWidth(QFontMetrics(scaledFont(programFontAtFullSize())).horizontalAdvance(hexAddress(0)));
        updateScrollBars();
        viewport()->update();
    });
    horizontalScrollBar()->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    addScrollBarWidget(corners, Qt::AlignLeft);
    m_colors = HexColors::forPalette(palette());

    connect(&cursor, &HexCursor::changed, this, [this] {
        m_isCaretOn = true;
        updateCorner();
        followCursor();
        viewport()->update();
    });
    connect(&cursor, &HexCursor::scrolled, this, [this] {
        updateScrollBars();
        viewport()->update();
    });
    connect(&session, &HexSession::alignmentChanged, this, [this] {
        updateScrollBars();
        updateCorner();
        viewport()->update();
    });
    connect(&session, &HexSession::bytesFetched, this, [this] {
        updateCorner();
        viewport()->update();
    });
}

void HexPane::setOptions(const HexViewOptions& options)
{
    m_options = options;
    updateScrollBars();
    updateCorner();
    viewport()->update();
}

// The panes of both sides are equally wide inside.
qint64 HexPane::largestSize() const
{
    return std::max(m_session.content(HexSide::Left).size(), m_session.content(HexSide::Right).size());
}

qint64 HexPane::fittingRowLength() const
{
    return HexMetrics::fittingRowLength(m_options, largestSize(), viewport()->width());
}

void HexPane::updateScrollBars()
{
    m_metrics = HexMetrics(m_options, largestSize(), m_cursor.rowLength());
    const qint64 rows = viewport()->height() / m_metrics.lineHeight();
    const qint64 last = std::max<qint64>(0, m_cursor.rowCount() - rows);
    m_rowsPerStep = last / mostScrollValues + 1;
    m_isScrolling = true;
    verticalScrollBar()->setRange(0, int(last / m_rowsPerStep));
    verticalScrollBar()->setPageStep(int(std::max<qint64>(1, rows / m_rowsPerStep)));
    verticalScrollBar()->setSingleStep(1);
    verticalScrollBar()->setValue(int(m_cursor.topRow() / m_rowsPerStep));
    horizontalScrollBar()->setRange(0, std::max(0, m_metrics.totalWidth() - viewport()->width()));
    horizontalScrollBar()->setPageStep(viewport()->width());
    horizontalScrollBar()->setSingleStep(m_metrics.characterWidth());
    m_isScrolling = false;
}

void HexPane::updateCorner()
{
    const qint64 cell = m_cursor.cell();
    const qint64 offset = m_session.alignment().offsetAt(m_side, cell);
    QString text = hexAddress(offset);
    if (m_options.corner > 0) {
        const HexContent& content = m_session.content(m_side);
        QByteArray bytes(std::clamp<qint64>(content.size() - offset, 0, longestHexValue), Qt::Uninitialized);
        const bool isKnown = content.tryRead(offset, bytes.data(), bytes.size());
        text = isKnown ? hexValueText(HexValue((m_options.corner - 1) % 5), bytes, m_options.corner <= 5) : QString();
    }
    m_corner->setText(text);
    const bool isSelected = m_cursor.side() == m_side && m_cursor.hasSelection();
    qint64 selected = 0;
    if (isSelected) {
        for (const HexVisibleCells::Run& run : m_cursor.selectedRuns()) {
            selected += m_session.alignment().offsetAt(m_side, run.end)
                - m_session.alignment().offsetAt(m_side, run.start);
        }
    }
    m_selectionCorner->setText(isSelected ? tr("%n bytes selected", nullptr, int(std::min<qint64>(selected, INT_MAX)))
                                          : QString());
}

// What the person edits stays in sight when the pane is narrow.
void HexPane::followCursor()
{
    if (m_cursor.side() != m_side) {
        return;
    }
    const qint64 column = m_cursor.position() % m_cursor.rowLength();
    const bool inHex = m_cursor.column() == HexColumn::Hex;
    const int x = inHex ? m_metrics.hexX(column) : m_metrics.textX(column);
    const int value = horizontalScrollBar()->value();
    if (x - value < m_metrics.addressWidth()) {
        horizontalScrollBar()->setValue(x - m_metrics.addressWidth() - m_metrics.characterWidth());
    } else if (x + m_metrics.hexWidth() - value > viewport()->width()) {
        horizontalScrollBar()->setValue(x + m_metrics.hexWidth() - viewport()->width());
    }
}

void HexPane::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    m_metrics = HexMetrics(m_options, largestSize(), m_cursor.rowLength());
    m_cursor.setRowsShown(viewport()->height() / m_metrics.lineHeight());
    updateScrollBars();
    emit resized();
}

void HexPane::scrollContentsBy(int, int)
{
    if (!m_isScrolling) {
        const QScrollBar* bar = verticalScrollBar();
        // The very end is reached, whatever a step of the bar stands for.
        const bool atEnd = bar->value() == bar->maximum() && m_rowsPerStep > 1;
        if (qint64(bar->value()) != m_cursor.topRow() / m_rowsPerStep) {
            m_cursor.setTopRow(atEnd ? m_cursor.rowCount() : bar->value() * m_rowsPerStep);
        }
    }
    viewport()->update();
}

void HexPane::changeEvent(QEvent* event)
{
    QAbstractScrollArea::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        m_colors = HexColors::forPalette(palette());
        viewport()->update();
    }
}

void HexPane::focusInEvent(QFocusEvent* event)
{
    QAbstractScrollArea::focusInEvent(event);
    m_blink.start(std::max(200, QApplication::cursorFlashTime() / 2), this);
    m_isCaretOn = true;
    m_cursor.setSide(m_side);
    emit focused();
    viewport()->update();
}

void HexPane::focusOutEvent(QFocusEvent* event)
{
    QAbstractScrollArea::focusOutEvent(event);
    m_blink.stop();
    viewport()->update();
}

void HexPane::dragEnterEvent(QDragEnterEvent* event)
{
    if (!localPaths(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
    }
}

void HexPane::dragMoveEvent(QDragMoveEvent* event)
{
    event->acceptProposedAction();
}

void HexPane::dropEvent(QDropEvent* event)
{
    event->acceptProposedAction();
    emit pathsDropped(localPaths(event->mimeData()));
}

} // namespace chrono_compare
