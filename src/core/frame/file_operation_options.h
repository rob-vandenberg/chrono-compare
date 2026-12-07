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
// file_operation_options.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QSettings;

namespace chrono_compare {

// What a synchronize command of a folder session does with its questions.
enum class SynchronizeConfirmation { Prompt, YesToAll, NoToAll };

// Which file operations ask first.
struct FileOperationOptions
{
    bool confirmCopy = true;
    bool confirmMove = true;
    bool confirmReadOnly = true;         // replacing or deleting read-only files
    bool confirmOverwritingNewer = true;
    bool confirmReplacingInMove = true;
    bool confirmContentCompare = true;
    bool confirmDelete = true;
    bool requireSideInDelete = false;    // the delete dialog has no side chosen at first
    bool confirmMerge = true;
    SynchronizeConfirmation synchronize = SynchronizeConfirmation::Prompt;
    bool includeHiddenItems = false;     // items hidden by filters are acted on too

    static FileOperationOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

} // namespace chrono_compare
