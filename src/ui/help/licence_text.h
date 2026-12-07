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
// licence_text.h 0.4.47

// --- Version history ----------------------------------------------------
// v0.4.47: Initial release: the licence file the package installs, with its paragraphs flowing

namespace chrono_compare {

// The licence file the package installs (/usr/share/doc/chrono-compare/LICENSE), or without it (a development build)
// the project's own LICENSE.
QString licenceFilePath();
// Tests point it to a file of their own; an empty path gives back the real one.
void setLicenceFileForTests(const QString& path);
// The file's text without its hard wraps inside paragraphs, so it wraps with the window. Nothing when it cannot be
// read. It reads a disk: never on the thread that draws the window.
QString readFlowingLicence(const QString& path);

} // namespace chrono_compare
