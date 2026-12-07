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

#include "sessions/first_selection.h"
#include "sessions/kio_fuse.h"
#include "sessions/place_address.h"
#include "sessions/running_program.h"

#include <QCoreApplication>

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// file_manager_menu.h 0.4.43

// --- Version history ----------------------------------------------------
// v0.4.43: Compare these files, Compare these folders: both given at once
// v0.1.20: Network places
// v0.0.19: Initial release
namespace chrono_compare {

// What a start from the file manager's right-click menu asks for (D-028).
class FileManagerMenu
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::FileManagerMenu)

public:
    // None when the arguments, without the program's own name, are no start from the menu.
    static std::optional<FileManagerMenu> fromArguments(const QStringList& arguments);

    bool selectsFirst() const { return m_selectsFirst; }

    // Remembers the first one. The answer is what to tell the person; empty when all went well.
    QString selectFirst(const FirstSelectionStore& store) const;

    // Takes the first one, which is forgotten by it; when both came with the menu, the one remembered stays and both
    // are only checked. The answer is what to tell the person.
    QString takeFirst(const FirstSelectionStore& store);

    // Both, as they are told to the person while they are reached.
    QString places() const;

    using PlaceReacher = std::function<PlacePath(const QString& address)>;
    // Puts the paths of the pair in start, the first one left. The answer is what to tell the person. Waits for disks
    // and networks: never called on the thread that draws a window.
    QString completePair(ProgramStart& start, const PlaceReacher& reach) const;

private:
    // "--compare-these-files" or "--compare-these-folders" with the two, the first one left.
    static std::optional<FileManagerMenu> bothFromArguments(const QStringList& arguments);
    QString serverProblem(const PlaceAddress& address) const;

    bool m_selectsFirst = true;
    bool m_bothGiven = false;
    FirstSelection::Kind m_kind = FirstSelection::Kind::Folder;
    PlaceAddress m_given;
    PlaceAddress m_first;
};

} // namespace chrono_compare
