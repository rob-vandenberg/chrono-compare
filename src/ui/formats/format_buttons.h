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

#include "formats/file_format.h"

#include <QIcon>

// --- Version ------------------------------------------------------------
// format_buttons.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

class QToolButton;

namespace chrono_compare {

// A small button with one of the images "formats-<image>.svg".
QToolButton* newFormatButton(const char* image, const QString& tip);
QIcon fileFormatKindIcon(FileFormatKind kind);

} // namespace chrono_compare
