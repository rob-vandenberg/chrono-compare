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

#include "folders/folder_view.h"

#include <functional>

// --- Version ------------------------------------------------------------
// folder_walker.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

// Goes through the lines of a tree in the order they are shown, also in folders that are not open.
class FolderWalker
{
public:
    using Test = std::function<bool(const folders::FolderNode&)>;

    // enters: whether a folder is gone into.
    FolderWalker(const folders::ViewSettings& view, Test enters, Test isFound);

    // The first found after the node, or from the start when the node is the root; null when there is none.
    const folders::FolderNode* next(const folders::FolderNode& node) const;
    const folders::FolderNode* previous(const folders::FolderNode& node, const folders::FolderNode& root) const;

private:
    const folders::FolderNode* firstInside(const folders::FolderNode& folder) const;
    const folders::FolderNode* lastInside(const folders::FolderNode& folder) const;

    const folders::ViewSettings& m_view;
    Test m_enters;
    Test m_isFound;
};

} // namespace chrono_compare
