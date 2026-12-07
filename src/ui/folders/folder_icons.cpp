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

#include "folders/folder_icons.h"

#include <QPainter>
#include <QPainterPath>

// --- Version ------------------------------------------------------------
// folder_icons.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: The icon of an archive
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int mostColors = 3;
constexpr qreal canvas = 16;

QPainterPath closedFolder()
{
    QPainterPath path;
    path.addPolygon(QPolygonF({{1, 13.5}, {1, 3}, {1.5, 2.5}, {6, 2.5}, {7.2, 4.2}, {14.5, 4.2}, {15, 4.7},
                               {15, 13.5}}));
    path.closeSubpath();
    return path;
}

QPainterPath openFolderFront()
{
    QPainterPath path;
    path.addPolygon(QPolygonF({{1, 13.5}, {4, 7}, {15.8, 7}, {13, 13.5}}));
    path.closeSubpath();
    return path;
}

// Diagonal bands, the first color at the upper left.
void fillBands(QPainter& painter, const QPainterPath& shape, const QList<QRgb>& colors)
{
    painter.save();
    painter.setClipPath(shape);
    const QRectF box = shape.boundingRect();
    const qreal length = box.width() + box.height();
    for (qsizetype index = 0; index < colors.size(); ++index) {
        const qreal from = length * static_cast<qreal>(index) / static_cast<qreal>(colors.size());
        const QColor color(colors.at(index));
        QLinearGradient gradient(box.topLeft(), box.bottomRight());
        gradient.setColorAt(0, color.lighter(color.lightness() < 40 ? 200 : 130));
        gradient.setColorAt(1, color);
        QPolygonF band({{box.left() + from, box.top()},
                        {box.left() + length, box.top()},
                        {box.left() + length, box.bottom()},
                        {box.left() + from - box.height(), box.bottom()}});
        painter.setPen(Qt::NoPen);
        painter.setBrush(gradient);
        painter.drawPolygon(band);
    }
    painter.restore();
}

} // namespace

// The colors of names are strong; a surface of them is softer, as paper is.
QRgb folderIconColor(const QColor& color)
{
    if (color.lightness() < 40) {
        return qRgb(90, 90, 90);
    }
    if (color.hslSaturation() < 20) {
        return qRgb(176, 176, 176);
    }
    const QColor soft = QColor::fromHsl(color.hslHue(), color.hslSaturation() * 9 / 10,
                                        std::min(255, color.lightness() + (255 - color.lightness()) / 3));
    return soft.rgb();
}

QByteArray FolderIcon::key() const
{
    QByteArray key;
    for (const QRgb color : colors) {
        key += QByteArray::number(color, 16) + ' ';
    }
    key += isOpen ? 'o' : '-';
    key += isHollow ? 'h' : '-';
    key += isLink ? 'l' : '-';
    key += hasError ? 'e' : '-';
    key += isArchive ? 'z' : '-';
    return key;
}

FolderIcon folderIcon(const FolderNode& folder, Side side, bool isOpen, const FolderColorScheme& scheme,
                      const ViewSettings& view)
{
    FolderIcon icon;
    icon.isOpen = isOpen;
    icon.isLink = folder.has(side) && folder.entry(side)->isLink;
    icon.isArchive = folder.has(side) && folder.entry(side)->isArchive;
    // An archive that is not opened.
    if (!folder.isFolder) {
        icon.colors.append(folderIconColor(scheme.fileColor(folder, side, view)));
        return icon;
    }
    const FolderColors colors = folderColors(folder, side, view);
    icon.hasError = colors.error || (folder.has(side) && !folder.entry(side)->error.isEmpty());
    const auto add = [&icon](bool wanted, const QColor& color) {
        const QRgb rgb = folderIconColor(color);
        if (wanted && icon.colors.size() < mostColors && !icon.colors.contains(rgb)) {
            icon.colors.append(rgb);
        }
    };
    if (!scheme.colorFolders) {
        icon.colors.append(scheme.notScanned.rgb());
        return icon;
    }
    if (folder.isExcluded()) {
        add(true, scheme.filteredOut);
        return icon;
    }
    add(colors.conflict, scheme.conflict);
    add(colors.newerOrDifferent, scheme.newer);
    add(colors.leftChange, scheme.leftChange);
    add(colors.rightChange, scheme.rightChange);
    add(colors.mergeable, scheme.mergeable);
    add(colors.orphan, scheme.orphan);
    add(colors.older, scheme.older);
    if (colors.notScanned) {
        if (icon.colors.isEmpty()) {
            icon.colors.append(scheme.notScanned.rgb());
        }
        return icon;
    }
    icon.isHollow = colors.waiting && icon.colors.isEmpty();
    if (icon.isHollow) {
        return icon;
    }
    if (icon.colors.isEmpty()) {
        add(colors.unknown, scheme.unknown);
    }
    if (icon.colors.isEmpty()) {
        add(true, scheme.same);
    }
    return icon;
}

QPixmap FolderIcons::pixmap(const FolderIcon& icon, int size, qreal devicePixelRatio)
{
    const QByteArray key = icon.key() + QByteArray::number(size) + '@' + QByteArray::number(devicePixelRatio);
    if (const auto found = m_pixmaps.constFind(key); found != m_pixmaps.constEnd()) {
        return *found;
    }
    QPixmap pixmap(QSize(size, size) * devicePixelRatio);
    pixmap.setDevicePixelRatio(devicePixelRatio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(size / canvas, size / canvas);
    const QColor first = icon.colors.isEmpty() ? QColor(150, 150, 150) : QColor(icon.colors.first());
    const QColor edge = icon.isHollow ? QColor(150, 150, 150) : first.darker(165);
    const QPainterPath body = closedFolder();
    if (icon.isHollow) {
        painter.setPen(QPen(edge, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(body);
    } else {
        fillBands(painter, body, icon.colors);
        // The tab is darker, as on the reference's folders.
        QPainterPath tab;
        tab.addPolygon(QPolygonF({{1, 5.6}, {1, 2.5}, {6, 2.5}, {7.2, 4.2}, {15, 4.2}, {15, 5.6}}));
        tab.closeSubpath();
        painter.fillPath(tab, QColor(0, 0, 0, 70));
        painter.setPen(QPen(edge, 0.8));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(body);
    }
    if (icon.isOpen) {
        const QPainterPath front = openFolderFront();
        if (!icon.isHollow) {
            painter.fillPath(body, QColor(0, 0, 0, 60));
            fillBands(painter, front, icon.colors);
        }
        painter.setPen(QPen(edge, 0.8));
        painter.drawPath(front);
    }
    if (icon.isArchive) {
        // A zipper down the folder.
        const qreal left = icon.isOpen ? 8.6 : 9.4;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(250, 250, 250));
        painter.drawRect(QRectF(left, 4.4, 3.4, 9));
        painter.setBrush(QColor(60, 60, 60));
        for (int tooth = 0; tooth < 4; ++tooth) {
            painter.drawRect(QRectF(left + (tooth % 2 == 0 ? 0.4 : 1.7), 5 + tooth * 1.4, 1.3, 1.1));
        }
        painter.drawRect(QRectF(left + 0.9, 10.8, 1.6, 2.2));
    }
    if (icon.isLink) {
        painter.setPen(QPen(QColor(120, 120, 120), 0.6));
        painter.setBrush(Qt::white);
        painter.drawRect(QRectF(0.5, 8.5, 7, 7));
        painter.setPen(QPen(QColor(20, 70, 160), 1.3));
        painter.drawPolyline(QPolygonF({{2, 14}, {2.4, 11.6}, {5.6, 11.2}}));
        painter.drawPolyline(QPolygonF({{4.2, 9.8}, {5.8, 11.2}, {4.4, 12.8}}));
    }
    if (icon.hasError) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(150, 0, 0));
        painter.drawRect(QRectF(9, 9, 7, 7));
        painter.setPen(QPen(Qt::white, 1.2));
        painter.drawLine(QPointF(10.6, 10.6), QPointF(14.4, 14.4));
        painter.drawLine(QPointF(14.4, 10.6), QPointF(10.6, 14.4));
    }
    painter.end();
    m_pixmaps.insert(key, pixmap);
    return pixmap;
}

void FolderIcons::drawResult(QPainter& painter, const QRectF& area, const FolderNode& node,
                             const FolderColorScheme& scheme)
{
    if (node.isFolder) {
        return;
    }
    const QPointF center = area.center();
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    const auto bars = [&](const QColor& color, bool crossed) {
        painter.setPen(QPen(color, 2, Qt::SolidLine, Qt::FlatCap));
        painter.drawLine(center + QPointF(-5, -2.2), center + QPointF(5, -2.2));
        painter.drawLine(center + QPointF(-5, 2.2), center + QPointF(5, 2.2));
        if (crossed) {
            painter.drawLine(center + QPointF(2.6, -5.5), center + QPointF(-2.6, 5.5));
        }
    };
    const auto waves = [&](const QColor& color) {
        painter.setPen(QPen(color, 1.8));
        painter.setBrush(Qt::NoBrush);
        for (const qreal y : {-2.6, 2.6}) {
            QPainterPath wave(center + QPointF(-5, y + 1));
            wave.cubicTo(center + QPointF(-2, y - 3.4), center + QPointF(2, y + 3.4), center + QPointF(5, y - 1));
            painter.drawPath(wave);
        }
    };
    switch (node.contents[index(Pair::LeftRight)]) {
    case ContentResult::BinarySame:
        bars(scheme.same, false);
        break;
    case ContentResult::RulesSame:
        waves(scheme.same);
        break;
    case ContentResult::Unimportant:
        waves(QColor(0x30, 0x60, 0xd0));
        break;
    case ContentResult::Important:
    case ContentResult::BinaryDifferent:
        bars(scheme.different, true);
        break;
    case ContentResult::Error:
        painter.setPen(QPen(scheme.different, 2.2));
        painter.drawLine(center + QPointF(0, -5), center + QPointF(0, 1.5));
        painter.drawLine(center + QPointF(0, 3.6), center + QPointF(0, 5.2));
        break;
    case ContentResult::NotCompared:
    case ContentResult::Cancelled:
        break;
    }
    painter.restore();
}

} // namespace chrono_compare
