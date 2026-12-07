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

#include "hex/hex_colors.h"
#include "hex/hex_cursor.h"

#include <QImage>
#include <QWidget>

// --- Version ------------------------------------------------------------
// hex_thumbnail.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// The whole of both files at a glance: where they differ, and what the panes show.
class HexThumbnail : public QWidget
{
    Q_OBJECT

public:
    HexThumbnail(HexSession& session, HexCursor& cursor, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    QRect stripes() const;
    void drawImage();
    void scrollTo(int y);

    HexSession& m_session;
    HexCursor& m_cursor;
    HexColors m_colors;
    QImage m_image;
};

} // namespace chrono_compare
