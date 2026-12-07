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

#include "fixed_dialog.h"

#include "settings/program_scale.h"

#include <QGuiApplication>
#include <QLayout>
#include <QScreen>
#include <QTimer>

// --- Version ------------------------------------------------------------
// fixed_dialog.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the dialog box of the update window

namespace chrono_compare {

void centreOnMainWindow(QWidget* shown)
{
    const QWidget* main = shown->parentWidget() != nullptr ? shown->parentWidget()->window() : nullptr;
    QRect over;
    if (main != nullptr && main->isVisible() && !main->isMinimized()) {
        over = main->frameGeometry();
    } else if (const QScreen* screen = QGuiApplication::primaryScreen()) {
        over = screen->availableGeometry();
    }
    if (!over.isValid()) {
        return;
    }
    // Its outer size, title bar included, once it is on screen; before that only its inside size is known, so it is
    // centred again as soon as it shows, at its final size.
    const QSize outer = shown->isVisible() ? shown->frameGeometry().size() : shown->size();
    shown->move(over.center() - QPoint(outer.width() / 2, outer.height() / 2));
    if (!shown->isVisible()) {
        QTimer::singleShot(0, shown, [shown] {
            if (shown->isVisible()) {
                centreOnMainWindow(shown);
            }
        });
    }
}

FixedDialog::FixedDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint);
    // Its size is what its contents ask at the scale in use: larger when scaled up, smaller when scaled down.
    whenScaled(this, [this] {
        if (isVisible()) {
            QMetaObject::invokeMethod(this, &FixedDialog::fitAndCentre, Qt::QueuedConnection);
        }
    });
}

void FixedDialog::showEvent(QShowEvent* event)
{
    fitAndCentre();
    QDialog::showEvent(event);
}

void FixedDialog::fitAndCentre()
{
    if (layout() != nullptr) {
        layout()->activate();
    }
    setFixedSize(sizeHint());
    centreOnMainWindow(this);
}

} // namespace chrono_compare
