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

#include "app_setup.h"

#include "folders/folder_file_operations.h"
#include "version.h"

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>

// --- Version ------------------------------------------------------------
// app_setup.cpp 0.0.19

// --- Version history ----------------------------------------------------
// v0.0.19: The names apart, for a start without windows
// v0.0.13: The file operations of the folder views
// v0.0.5: No display name, because Qt adds it to every title a second time
// v0.0.1: Initial release

namespace chrono_compare {

void setApplicationNames()
{
    QCoreApplication::setOrganizationName(QStringLiteral("chrono-compare"));
    QCoreApplication::setApplicationName(QStringLiteral("chrono-compare"));
    QCoreApplication::setApplicationVersion(programVersion());
}

void setUpApplication()
{
    setApplicationNames();
    // Wayland finds the icon and the name through the start menu entry.
    QGuiApplication::setDesktopFileName(QStringLiteral("chrono-compare"));
    QApplication::setWindowIcon(programIcon());
    QApplication::setStyle(QStringLiteral("Fusion"));
    for (const char* file : {":/fonts/NotoSans-Regular.ttf", ":/fonts/NotoSans-Bold.ttf",
                             ":/fonts/NotoSansMono-Regular.ttf"}) {
        QFontDatabase::addApplicationFont(QLatin1String(file));
    }
    QFont font = QApplication::font();
    font.setFamily(QStringLiteral("Noto Sans"));
    QApplication::setFont(font);
    FileOperationRequests::setInstance(std::make_unique<FolderFileOperations>());
}

QIcon programIcon()
{
    return QIcon(QStringLiteral(":/art/chrono-compare.svg"));
}

} // namespace chrono_compare
