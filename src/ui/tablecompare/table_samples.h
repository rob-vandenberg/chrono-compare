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

#include "tablecompare/table_session.h"

// --- Version ------------------------------------------------------------
// table_samples.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// What the session settings tell of the tables of open files.
struct TableSamples
{
    struct Column
    {
        QString name{}; // empty: none
        QString sample{};
    };
    struct Sheet
    {
        QString name{};
        bool hasNames = false;
        QList<Column> columns{};
    };
    std::array<QList<Sheet>, 2> sides{};

    static TableSamples of(const TableSession& session);

    // An open session leaves its samples here for the settings of the same files. For the GUI thread.
    static void publish(const QStringList& paths, const TableSamples& samples);
    static TableSamples published(const QStringList& paths);
};

} // namespace chrono_compare
