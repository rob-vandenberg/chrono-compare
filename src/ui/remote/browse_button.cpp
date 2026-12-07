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

#include "remote/browse_button.h"

#include "frame/command_icon.h"

#include <QCoreApplication>
#include <QMenu>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// browse_button.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

void addProfileMenu(QToolButton* button, const std::function<void()>& browseUsingProfile)
{
    auto* menu = new QMenu(button);
    QAction* action = menu->addAction(artIcon(QStringLiteral("remote-server")),
                                      QCoreApplication::translate("chrono_compare::BrowseButton",
                                                                  "Browse Using &Profile..."));
    QObject::connect(action, &QAction::triggered, button, browseUsingProfile);
    button->setMenu(menu);
    button->setPopupMode(QToolButton::MenuButtonPopup);
}

} // namespace chrono_compare
