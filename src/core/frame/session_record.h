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

#include "frame/session_type.h"

#include <QDateTime>
#include <QStringList>
#include <QVariantMap>

// --- Version ------------------------------------------------------------
// session_record.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: A description, and what a folder session remembers for its file sessions
// v0.0.5: Initial release

namespace chrono_compare {

// What a session is opened from and saved as.
struct SessionRecord
{
    SessionType type = SessionType::FolderCompare;
    QString storeId{};         // its place in the session store; empty: not saved
    QString name{};            // empty: named after its paths
    QStringList paths{};       // left, right, and for merges center and output
    QString description{};     // the person's own words about it
    QVariantMap settings{};    // the rules, filled by the session type; only what JSON holds
    QVariantMap childSettings{}; // of a folder session: what it remembers for its file sessions
    bool locked = false;
    QDateTime lastUsed{};      // when it was closed, of an auto-saved one
};

// The name, or "left <--> right" from the last parts of the paths.
QString sessionTitle(const SessionRecord& record);

} // namespace chrono_compare
