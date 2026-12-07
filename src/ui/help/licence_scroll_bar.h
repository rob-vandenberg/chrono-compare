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

#include <QColor>
#include <QScrollBar>

// --- Version ------------------------------------------------------------
// licence_scroll_bar.h 0.4.47

// --- Version history ----------------------------------------------------
// v0.4.47: Initial release: the About box's scroll bar beside the licence text, outside its border

namespace chrono_compare {

// Always shown, with an arrow at both ends, in the About box's own colours. It moves the text it is joined to, and
// the text moves it.
class LicenceScrollBar : public QScrollBar
{
public:
    explicit LicenceScrollBar(QScrollBar* followed, QWidget* parent = nullptr);

    void setColors(const QColor& track, const QColor& border, const QColor& handle);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QColor m_track;
    QColor m_border;
    QColor m_handle;
};

} // namespace chrono_compare
