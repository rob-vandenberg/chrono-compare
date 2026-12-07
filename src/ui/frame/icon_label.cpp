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

#include "frame/icon_label.h"

#include "settings/program_scale.h"

#include <QEvent>

// --- Version ------------------------------------------------------------
// icon_label.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.1.21: Initial release
namespace chrono_compare {

IconLabel::IconLabel(QWidget* parent)
    : QLabel(parent)
{
    connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, this, &IconLabel::showIcon);
}

void IconLabel::setIcon(const QIcon& icon, int size)
{
    m_icon = icon;
    m_size = size;
    showIcon();
}

void IconLabel::changeEvent(QEvent* event)
{
    QLabel::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) {
        showIcon();
    }
}

void IconLabel::showIcon()
{
    if (!m_icon.isNull()) {
        const int size = scaledSize(m_size);
        setPixmap(m_icon.pixmap(QSize(size, size), devicePixelRatioF()));
    }
}

} // namespace chrono_compare
