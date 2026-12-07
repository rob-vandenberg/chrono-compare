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

#include "hex/hex_thumbnail.h"

#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QMouseEvent>
#include <QPainter>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_thumbnail.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr int thumbnailWidth = 38;
constexpr int rowPixels = 2; // of a short file

} // namespace

HexThumbnail::HexThumbnail(HexSession& session, HexCursor& cursor, QWidget* parent)
    : QWidget(parent)
    , m_session(session)
    , m_cursor(cursor)
    , m_colors(HexColors::forPalette(palette()))
{
    setScaledFixedWidth(this, thumbnailWidth);
    const auto redraw = [this] {
        m_image = {};
        update();
    };
    connect(&session, &HexSession::alignmentChanged, this, redraw);
    connect(&cursor, &HexCursor::scrolled, this, qOverload<>(&QWidget::update));
}

QRect HexThumbnail::stripes() const
{
    const qint64 wanted = std::max<qint64>(1, m_cursor.rowCount() * scaledSize(rowPixels));
    const QRect room = rect().adjusted(scaledSize(7), scaledSize(8), -scaledSize(5), -scaledSize(4));
    return {room.topLeft(), QSize(room.width(), int(std::clamp<qint64>(wanted, 1, std::max(1, room.height()))))};
}

void HexThumbnail::drawImage()
{
    const QRect area = stripes();
    m_image = QImage(area.size(), QImage::Format_RGB32);
    m_image.fill(m_colors.background);
    const HexAlignment& alignment = m_session.alignment();
    const HexVisibleCells& visible = m_session.visible();
    const qint64 count = std::max<qint64>(1, visible.count());
    if (!m_session.hasBothSides() || visible.count() == 0) {
        return;
    }
    QPainter painter(&m_image);
    const int half = area.width() / 2;
    const auto lineOf = [&](qint64 cell) { return double(visible.fromCell(cell)) * area.height() / double(count); };
    int leftDone = -1; // many ranges fall on one line
    int rightDone = -1;
    for (size_t index = 0; index < alignment.ranges().size(); ++index) {
        const ByteRange& range = alignment.ranges()[index];
        if (range.kind == ByteRangeKind::Same) {
            continue;
        }
        const int top = int(lineOf(alignment.cellStart(index)));
        const int bottom = std::max(top, int(lineOf(alignment.cellStart(index + 1) - 1)));
        const auto draw = [&](int x, int& done) {
            if (bottom > done) {
                const int from = std::max(top, done + 1);
                painter.fillRect(x, from, half - 1, bottom - from + 1, m_colors.thumbnailDifference);
                done = bottom;
            }
        };
        if (range.leftLength > 0) {
            draw(0, leftDone);
        }
        if (range.rightLength > 0) {
            draw(half, rightDone);
        }
    }
}

void HexThumbnail::paintEvent(QPaintEvent*)
{
    const QRect area = stripes();
    if (m_image.size() != area.size()) {
        drawImage();
    }
    QPainter painter(this);
    painter.drawImage(area.topLeft(), m_image);
    const double rows = double(std::max<qint64>(1, m_cursor.rowCount()));
    const int top = area.top() + int(double(m_cursor.topRow()) / rows * area.height());
    const double shown = std::min(1.0, double(m_cursor.rowsShown()) / rows);
    const int height = std::max(scaledSize(4), int(shown * area.height()));
    painter.setPen(m_colors.thumbnailView);
    painter.drawRect(QRect(area.left() - 2, top - 1, area.width() + 2, height + 1));
}

void HexThumbnail::scrollTo(int y)
{
    const QRect area = stripes();
    const double part = double(y - area.top()) / std::max(1, area.height());
    m_cursor.setTopRow(qint64(part * double(m_cursor.rowCount())) - m_cursor.rowsShown() / 2);
}

void HexThumbnail::mousePressEvent(QMouseEvent* event)
{
    scrollTo(int(event->position().y()));
}

void HexThumbnail::mouseMoveEvent(QMouseEvent* event)
{
    scrollTo(int(event->position().y()));
}

void HexThumbnail::wheelEvent(QWheelEvent* event)
{
    m_cursor.setTopRow(m_cursor.topRow() - event->angleDelta().y() / 40);
}

void HexThumbnail::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) {
        m_colors = HexColors::forPalette(palette());
        m_image = {};
        update();
    }
}

} // namespace chrono_compare
