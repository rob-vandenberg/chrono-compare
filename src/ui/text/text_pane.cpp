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

#include "text/text_pane.h"

#include "settings/program_scale.h"
#include "text/text_pane_link.h"

#include <QApplication>
#include <QEvent>
#include <QScrollBar>
#include <QStyleHints>

// --- Version ------------------------------------------------------------
// text_pane.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.12: The size to zoom back to survives other settings
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

constexpr int autoScrollInterval = 50;

} // namespace

TextPane::TextPane(TextDocument& document, TextRowModel* rows, QWidget* parent)
    : QAbstractScrollArea(parent)
    , m_document(document)
    , m_rows(rows ? rows : new LineRowModel(document, this))
    , m_colors(TextColors::forPalette(palette()))
    , m_metrics(std::make_unique<TextMetrics>(m_settings))
    , m_normalPointSize(m_settings.font.pointSizeF())
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled);
    viewport()->setAttribute(Qt::WA_OpaquePaintEvent);
    viewport()->setMouseTracking(true);
    viewport()->setAcceptDrops(true);
    setFrameShape(QFrame::NoFrame);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

    connect(&m_document, &TextDocument::changed, this, &TextPane::documentChanged);
    connect(&m_document, &TextDocument::contentReset, this, &TextPane::contentWasReset);
    connect(m_rows, &TextRowModel::rowsChanged, this, &TextPane::rowsWereChanged);
    connect(&m_blink, &QTimer::timeout, this, [this] {
        m_caretShown = !m_caretShown;
        viewport()->update(caretRectangle());
    });
    m_scrollTimer.setInterval(autoScrollInterval);
    connect(&m_scrollTimer, &QTimer::timeout, this, [this] {
        const QPoint point = viewport()->mapFromGlobal(QCursor::pos());
        const QRect area = textRectangle();
        const int line = m_metrics->lineHeight();
        const int down = point.y() < 0 ? -1 : point.y() >= area.height() ? 1 : 0;
        const int across = point.x() < area.left() ? -1 : point.x() >= area.right() ? 1 : 0;
        verticalScrollBar()->setValue(verticalScrollBar()->value() + down);
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() + across * line);
        if ((down != 0 || across != 0) && m_selecting) {
            selectTo(placeAt(point));
        }
    });
    connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, this,
            [this] { setSettings(TextPaneSettings(m_settings)); });
}

TextPane::~TextPane() = default;

void TextPane::setSettings(const TextPaneSettings& settings)
{
    // Settings that were taken from a zoomed pane keep the size to zoom back to.
    if (settings.font.pointSizeF() != m_settings.font.pointSizeF()) {
        m_normalPointSize = settings.font.pointSizeF();
    }
    m_settings = settings;
    m_layouts.clear(); // they refer to the measures
    m_metrics = std::make_unique<TextMetrics>(m_settings);
    forgetMeasures();
    const auto policy = m_settings.singleLine ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAlwaysOn;
    setVerticalScrollBarPolicy(policy);
    setHorizontalScrollBarPolicy(policy);
    emit settingsChanged();
    updateScrollBars();
    viewport()->update();
}

void TextPane::setColors(const TextColors& colors)
{
    m_colors = colors;
    m_ownColors = true;
    viewport()->update();
}

void TextPane::setDecorator(TextDecorator* decorator)
{
    if (m_decorator) {
        disconnect(m_decorator, nullptr, this, nullptr);
    }
    m_decorator = decorator;
    if (decorator) {
        connect(decorator, &TextDecorator::changed, this, [this] {
            updateScrollBars();
            viewport()->update();
        });
    }
    forgetMeasures();
    viewport()->update();
}

void TextPane::setSyntaxSource(SyntaxSource* source)
{
    if (m_syntax) {
        disconnect(m_syntax, nullptr, this, nullptr);
    }
    m_syntax = source;
    if (source) {
        connect(source, &SyntaxSource::changed, this, [this] { viewport()->update(); });
    }
    viewport()->update();
}

void TextPane::setBookmarks(LineBookmarks* bookmarks)
{
    if (m_bookmarks) {
        disconnect(m_bookmarks, nullptr, this, nullptr);
    }
    m_bookmarks = bookmarks;
    if (bookmarks) {
        connect(bookmarks, &LineBookmarks::changed, this, [this] { viewport()->update(); });
    }
    viewport()->update();
}

void TextPane::setReadOnly(bool readOnly)
{
    if (readOnly != m_readOnly) {
        m_readOnly = readOnly;
        emit readOnlyChanged(readOnly);
    }
}

void TextPane::setOverwriting(bool overwriting)
{
    if (overwriting != m_overwriting) {
        m_overwriting = overwriting;
        restartBlink();
        emit overwritingChanged(overwriting);
    }
}

QSize TextPane::sizeHint() const
{
    return {scaledSize(400), scaledSize(300)};
}

void TextPane::documentChanged(const TextChange& change)
{
    followMeasures(change);
    m_caret = mapPosition(m_caret, change);
    m_anchor = mapPosition(m_anchor, change);
    for (TextRange& range : m_moreRanges) {
        range = {mapPosition(range.start, change), mapPosition(range.end, change)};
    }
    if (change.rewrite) {
        m_caret = m_document.clamped(m_caret);
        m_anchor = m_document.clamped(m_anchor);
    }
    if (m_editing == 0 && m_block) {
        m_block.reset();
    }
    viewport()->update();
}

void TextPane::rowsWereChanged()
{
    m_heightsKnown = false;
    if (m_link) {
        m_link->forgetHeights();
    }
    if (m_gapRow >= m_rows->rowCount()) {
        m_gapRow = -1;
    }
    if (m_gapRow >= 0) {
        const TextRow row = m_rows->row(m_gapRow);
        if (row.kind != TextRow::Kind::Gap) {
            m_gapRow = -1;
        }
    }
    // During an edit the other listeners of the document may not be there yet.
    if (m_editing == 0) {
        updateScrollBars();
    }
    viewport()->update();
}

void TextPane::contentWasReset()
{
    forgetMeasures();
    m_caret = m_document.clamped(m_caret);
    m_anchor = m_caret;
    m_gapRow = -1;
    m_block.reset();
    m_moreRanges.clear();
    updateScrollBars();
    viewport()->update();
}

void TextPane::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    if (m_settings.wordWrap && !qFuzzyCompare(m_lastWrapWidth, wrapWidth())) {
        m_lastWrapWidth = wrapWidth();
        // What is at the top stays there.
        const int row = firstVisibleRow();
        forgetMeasures();
        updateScrollBars();
        verticalScrollBar()->setValue(heights().startOfRow(row));
    }
    updateScrollBars();
}

void TextPane::scrollContentsBy(int, int)
{
    viewport()->update();
}

void TextPane::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::PaletteChange && !m_ownColors) {
        m_colors = TextColors::forPalette(palette());
        viewport()->update();
    }
    QAbstractScrollArea::changeEvent(event);
}

void TextPane::restartBlink()
{
    m_caretShown = true;
    const int flash = QGuiApplication::styleHints()->cursorFlashTime();
    if (hasFocus() && flash > 0) {
        m_blink.start(flash / 2);
    } else {
        m_blink.stop();
    }
    viewport()->update();
}

bool TextPane::isDimmed() const
{
    return m_link && m_link->activePane() != this && m_settings.dimInactivePercent > 0;
}

} // namespace chrono_compare
