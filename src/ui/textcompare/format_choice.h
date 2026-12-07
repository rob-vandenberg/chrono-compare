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
#include "frame/session_type.h"
#include "textcompare/text_session_settings.h"

#include <QStringList>

#include <functional>

class QMenu;
class QWidget;

// --- Version ------------------------------------------------------------
// format_choice.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Menus shared by the views of text
// v0.0.12: Initial release

namespace chrono_compare {

// The enabled text formats, in their order.
QList<FileFormat> textFormats();

// The text format a side of a session is read with.
FileFormat textFormatFor(const TextSessionSettings& settings, const QStringList& paths, int side);

// "Detected (C Source)"
QString detectedFormatCaption(const QString& path);

// Opens the File Formats dialog, with the changes going to the whole program.
void openFileFormats(QWidget* parent, const QString& formatId = {}, bool showGrammar = false);

// Fills the menu of a view that picks the format of a text: Edit, Detected and
// the formats. `current` is the id that was picked; `edited` is the one Edit opens.
void fillTextFormatMenu(QMenu& menu, const QString& current, const QString& path, QWidget* parent,
                        const QString& edited, const std::function<void(const QString& id)>& picked);
// The same for the encoding; empty is the detected one.
void fillTextEncodingMenu(QMenu& menu, const QString& current,
                          const std::function<void(const QString& encoding)>& picked);

QString clipboardText();

// The kind of session that fits a file or a pair of files: by their format,
// and a file no format knows by whether it is binary. Types that are not built
// open as text. Reads the disk, so never on the GUI thread.
SessionType chooseFileSessionType(const QStringList& paths);

} // namespace chrono_compare
