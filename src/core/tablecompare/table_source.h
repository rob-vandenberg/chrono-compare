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

#include "files/text_file_writer.h"
#include "formats/file_format.h"
#include "tablecompare/table_document.h"

#include <functional>
#include <memory>

// --- Version ------------------------------------------------------------
// table_source.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

struct TableReadRequest
{
    QString path{};
    FileFormat format{};
    QString encoding{}; // empty: what the format says
};

// The tables of a file, and what is needed to write them back.
struct TableContent
{
    FileError error{}; // why there are no tables
    bool exists = false; // a file that is not there is an empty table that can be saved
    std::vector<TableSheet> sheets{};
    bool canBeSaved = true;
    FileStamp stamp{};
    TextEncoding encoding{};
    QString encodingWhenRead{};
    QString textAfterEnd{};
    LineEnding newLineEnding = LineEnding::LineFeed;
};

// What gives tables for a kind of file. Not for the GUI thread.
class TableSource
{
public:
    virtual ~TableSource() = default;

    virtual bool reads(const TableReadRequest& request) const = 0;
    virtual TableContent read(const TableReadRequest& request, std::stop_token stop,
                              const std::function<void(qint64, qint64)>& progress) const = 0;
    // `content` is as it was read; its own sheets are not looked at.
    virtual TextSaveResult save(const QString& path, const TableReadRequest& request, const TableContent& content,
                                const TableSheets& sheets, const TextSaveOptions& options,
                                std::stop_token stop) const = 0;
};

// The one that reads this file. A new kind of file is one more source in front of the others, in the list of
// table_source.cpp.
const TableSource& tableSourceFor(const TableReadRequest& request);

} // namespace chrono_compare
