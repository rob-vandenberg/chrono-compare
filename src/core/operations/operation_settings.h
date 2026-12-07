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

// --- Version ------------------------------------------------------------
// operation_settings.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// Answers the questions of a synchronization beforehand, or not.
enum class SynchronizeConfirmations { Prompt, YesToAll, NoToAll };

// The File Operations page of the options.
struct FileOperationSettings
{
    bool confirmCopy = true;
    bool confirmMove = true; // also exchange
    bool confirmReadOnly = true; // replacing and deleting read-only files
    bool confirmOverwritingNewer = true;
    bool confirmReplacingDuringMove = true;
    bool confirmContentCompare = true;
    bool confirmDelete = true;
    bool requireSideInDelete = false; // no side is chosen beforehand in the Delete dialog
    bool confirmMerge = true;
    SynchronizeConfirmations synchronize = SynchronizeConfirmations::Prompt;
    bool includeHiddenByDefault = false;

    bool operator==(const FileOperationSettings&) const = default;
};

} // namespace chrono_compare::operations
