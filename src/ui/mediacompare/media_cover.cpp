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

#include "mediacompare/media_cover.h"

#include "settings/program_scale.h"

#include <QBuffer>
#include <QFontMetrics>
#include <QImageReader>
#include <QPainter>

#include <algorithm>

// --- Version ------------------------------------------------------------
// media_cover.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr double coverHeight = 128;
constexpr double margin = 6;
constexpr double frameWidth = 3;
// Sharp at every scale; a larger one is made smaller while it is read.
constexpr int largestSide = 1024;

struct Decoded
{
    QImage picture;
    QSize size;
};

// The room it takes is limited by Qt (QImageReader::allocationLimit).
Decoded decoded(const QByteArray& bytes)
{
    QBuffer buffer;
    buffer.setData(bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    Decoded result;
    result.size = reader.size();
    if (result.size.isValid() && std::max(result.size.width(), result.size.height()) > largestSide) {
        reader.setScaledSize(result.size.scaled(largestSide, largestSide, Qt::KeepAspectRatio));
    }
    result.picture = reader.read();
    if (!result.size.isValid()) {
        result.size = result.picture.size();
    }
    return result;
}

} // namespace

MediaCover::MediaCover(QWidget* parent)
    : QWidget(parent)
    , m_jobs(4)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, this, [this] {
        updateGeometry();
        update();
    });
}

QSize MediaCover::sizeHint() const
{
    return {scaledSize(coverHeight), scaledSize(coverHeight)};
}

void MediaCover::show(const std::optional<MediaField>& field, const QColor& frame)
{
    m_frame = frame;
    m_caption = field ? field->caption : QString();
    const QByteArray bytes = field ? field->bytes : QByteArray();
    update();
    if (bytes == m_bytes) {
        return;
    }
    m_jobs.cancel(m_job);
    m_bytes = bytes;
    m_picture = {};
    m_size = {};
    m_isDone = false;
    m_job = m_jobs.start([this, bytes](const folders::JobToken&) -> std::function<void()> {
        const Decoded result = decoded(bytes);
        return [this, result] {
            m_picture = result.picture;
            m_size = result.picture.isNull() ? QSize() : result.size;
            m_isDone = true;
            update();
        };
    });
}

void MediaCover::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const int space = scaledSize(margin);
    const int frame = scaledSize(frameWidth);
    const QRect room = rect().adjusted(space, space, -space, -space);
    if (m_bytes.isEmpty()) {
        painter.setPen(palette().color(QPalette::PlaceholderText));
        painter.drawText(room, Qt::AlignLeft | Qt::AlignVCenter, tr("No picture"));
        return;
    }
    int textLeft = room.left();
    if (!m_picture.isNull()) {
        const QSize size = m_picture.size().scaled(room.height(), room.height(), Qt::KeepAspectRatio);
        const QRect place(QPoint(room.left(), room.top() + (room.height() - size.height()) / 2), size);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawImage(place, m_picture);
        if (m_frame.isValid()) {
            painter.setPen(QPen(m_frame, frame, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
            painter.drawRect(place.adjusted(frame / 2, frame / 2, -frame / 2 - 1, -frame / 2 - 1));
        }
        textLeft = place.right() + 2 * space;
    }
    const QString size = m_size.isValid() ? tr("%1 x %2 pixels").arg(m_size.width()).arg(m_size.height())
        : m_isDone                        ? tr("The picture cannot be shown.")
                                          : QString();
    painter.setPen(palette().color(QPalette::WindowText));
    const QRect textRoom(QPoint(textLeft, room.top()), room.bottomRight());
    painter.drawText(textRoom, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap,
                     m_caption + QLatin1Char('\n') + size);
}

} // namespace chrono_compare
