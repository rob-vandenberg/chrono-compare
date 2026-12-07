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

#include <QString>

#include <optional>

// --- Version ------------------------------------------------------------
// first_selection.h 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Network places
// v0.0.19: Initial release
namespace chrono_compare {

// What was selected in the file manager as the first of a comparison.
struct FirstSelection
{
    enum class Kind { File, Folder };

    Kind kind = Kind::Folder;
    QString address{}; // a path, or the address of a network place
};

// Keeps the one selection, in the menu file the file manager reads for every
// menu it shows (D-028). The menu file stands in the folder of this login,
// which the system empties at logout; a link to it stands among the menu files.
class FirstSelectionStore
{
public:
    FirstSelectionStore(const QString& loginFolder, const QString& menuFolder);

    // Of this login and this person; loginFolder is empty when there is no safe place.
    static FirstSelectionStore standard(const QString& loginFolder);

    // Replaces an earlier selection. The answer is the problem, in the system's words; empty when there is none.
    // itemText: the text of the menu item
    QString select(const FirstSelection& selection, const QString& itemText) const;

    // The selection of this kind, forgotten by taking it. None when there is none of this kind.
    std::optional<FirstSelection> take(FirstSelection::Kind kind) const;

    QString menuFile() const { return m_menuFile; }
    QString menuLink() const { return m_menuLink; }

private:
    QString m_menuFile;
    QString m_menuLink;
};

} // namespace chrono_compare
