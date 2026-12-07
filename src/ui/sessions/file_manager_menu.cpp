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

#include "sessions/file_manager_menu.h"

#include <QFileInfo>

// --- Version ------------------------------------------------------------
// file_manager_menu.cpp 0.4.43

// --- Version history ----------------------------------------------------
// v0.4.43: Compare these files, Compare these folders: both given at once
// v0.1.20: Network places
// v0.0.19: Initial release
namespace chrono_compare {

std::optional<FileManagerMenu> FileManagerMenu::fromArguments(const QStringList& arguments)
{
    if (arguments.size() == 3) {
        return bothFromArguments(arguments);
    }
    if (arguments.size() != 2) {
        return std::nullopt;
    }
    const QString& asked = arguments.first();
    FileManagerMenu menu;
    menu.m_selectsFirst = asked.startsWith(QLatin1String("--select-first-"));
    if (!menu.m_selectsFirst && !asked.startsWith(QLatin1String("--compare-to-first-"))) {
        return std::nullopt;
    }
    if (asked.endsWith(QLatin1String("-folder"))) {
        menu.m_kind = FirstSelection::Kind::Folder;
    } else if (asked.endsWith(QLatin1String("-file"))) {
        menu.m_kind = FirstSelection::Kind::File;
    } else {
        return std::nullopt;
    }
    menu.m_given = PlaceAddress::fromArgument(arguments.last());
    return menu;
}

std::optional<FileManagerMenu> FileManagerMenu::bothFromArguments(const QStringList& arguments)
{
    FileManagerMenu menu;
    menu.m_selectsFirst = false;
    menu.m_bothGiven = true;
    if (arguments.first() == QLatin1String("--compare-these-folders")) {
        menu.m_kind = FirstSelection::Kind::Folder;
    } else if (arguments.first() == QLatin1String("--compare-these-files")) {
        menu.m_kind = FirstSelection::Kind::File;
    } else {
        return std::nullopt;
    }
    menu.m_first = PlaceAddress::fromArgument(arguments.at(1));
    menu.m_given = PlaceAddress::fromArgument(arguments.at(2));
    return menu;
}

QString FileManagerMenu::serverProblem(const PlaceAddress& address) const
{
    return tr("\"%1\" is a whole server. Choose a folder or a file on it.").arg(address.name());
}

QString FileManagerMenu::selectFirst(const FirstSelectionStore& store) const
{
    if (m_given.kind() == PlaceAddress::Kind::Server) {
        return serverProblem(m_given);
    }
    const QString name = m_given.name();
    const QString problem = store.select({m_kind, m_given.text()}, tr("Compare to \"%1\"").arg(name));
    return problem.isEmpty() ? QString()
                             : tr("\"%1\" could not be selected for the comparison.\n\n%2").arg(name, problem);
}

QString FileManagerMenu::takeFirst(const FirstSelectionStore& store)
{
    if (m_bothGiven) {
        // Both came with the menu: the one remembered stays as it is.
        for (const PlaceAddress& place : {m_first, m_given}) {
            if (place.kind() == PlaceAddress::Kind::Server) {
                return serverProblem(place);
            }
        }
        return {};
    }
    const std::optional<FirstSelection> first = store.take(m_kind);
    if (!first) {
        return m_kind == FirstSelection::Kind::Folder
                   ? tr("No first folder is selected. Select the first folder to compare again.")
                   : tr("No first file is selected. Select the first file to compare again.");
    }
    m_first = PlaceAddress::fromArgument(first->address);
    return m_given.kind() == PlaceAddress::Kind::Server ? serverProblem(m_given) : QString();
}

QString FileManagerMenu::places() const
{
    return tr("\"%1\" and \"%2\"").arg(m_first.name(), m_given.name());
}

QString FileManagerMenu::completePair(ProgramStart& start, const PlaceReacher& reach) const
{
    QStringList paths;
    for (const PlaceAddress& place : {m_first, m_given}) {
        QString path = place.text();
        if (place.kind() == PlaceAddress::Kind::Network) {
            const PlacePath reached = reach(path);
            if (reached.result == PlacePath::Result::NotInstalled) {
                return tr("\"%1\" cannot be opened: the program kio-fuse, which opens network places, is not installed "
                          "or does not run.\n\n%2")
                    .arg(place.text(), reached.problem);
            }
            if (reached.result == PlacePath::Result::NotReached) {
                return tr("\"%1\" cannot be reached.\n\n%2").arg(place.text(), reached.problem);
            }
            path = reached.path;
        }
        const QFileInfo info(path);
        if (!info.exists() || info.isDir() != (m_kind == FirstSelection::Kind::Folder)) {
            return m_kind == FirstSelection::Kind::Folder
                       ? tr("The folder \"%1\" does not exist any more, or cannot be reached.").arg(place.text())
                       : tr("The file \"%1\" does not exist any more, or cannot be reached.").arg(place.text());
        }
        paths.append(path);
    }
    start.arguments = paths;
    return {};
}

} // namespace chrono_compare
