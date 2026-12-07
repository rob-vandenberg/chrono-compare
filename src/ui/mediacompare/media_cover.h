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

#pragma once

#include "folders/background_jobs.h"
#include "mediacompare/media_comparison.h"

#include <QImage>
#include <QWidget>

// --- Version ------------------------------------------------------------
// media_cover.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

// A picture of a media file, with a frame in the color of the comparison. It is unpacked on another thread.
class MediaCover : public QWidget
{
    Q_OBJECT

public:
    explicit MediaCover(QWidget* parent = nullptr);

    // Nothing: the side has no such picture. An invalid color: no frame.
    void show(const std::optional<MediaField>& field, const QColor& frame);
    QSize pictureSize() const { return m_size; }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QByteArray m_bytes;
    QString m_caption;
    QColor m_frame;
    QImage m_picture;
    QSize m_size; // of the picture in the file
    bool m_isDone = false;
    quint64 m_job = 0;
    folders::BackgroundJobs m_jobs;
};

} // namespace chrono_compare
