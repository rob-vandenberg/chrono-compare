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

#include "tablecompare/table_source.h"

// --- Version ------------------------------------------------------------
// text_table_source.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// Tables in text: delimited cells, cells at fixed places, and the tables of HTML pages.
class TextTableSource : public TableSource
{
public:
    bool reads(const TableReadRequest&) const override { return true; }
    TableContent read(const TableReadRequest& request, std::stop_token stop,
                      const std::function<void(qint64, qint64)>& progress) const override;
    TextSaveResult save(const QString& path, const TableReadRequest& request, const TableContent& content,
                        const TableSheets& sheets, const TextSaveOptions& options,
                        std::stop_token stop) const override;
};

// The tables of a text that is already there (the clipboard).
TableContent tableContentOfText(const QString& text, const FileFormat& format);

} // namespace chrono_compare
