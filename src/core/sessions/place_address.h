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

// --- Version ------------------------------------------------------------
// place_address.h 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Initial release
namespace chrono_compare {

// A file or folder as the file manager names it: a path on this computer, or
// the address of a network place (D-028).
class PlaceAddress
{
public:
    enum class Kind {
        Local,   // a path that can be opened at once
        Network, // an address the desktop makes a path for
        Server,  // a whole server: there is no file or folder behind it
    };

    // A relative path is of the current folder. A password in an address is left out.
    static PlaceAddress fromArgument(const QString& argument);

    Kind kind() const { return m_kind; }
    // The path of a local one, the address of the others.
    const QString& text() const { return m_text; }
    // As a menu shows it, in one line.
    QString name() const;

private:
    Kind m_kind = Kind::Local;
    QString m_text;
};

} // namespace chrono_compare
