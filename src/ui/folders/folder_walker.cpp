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

#include "folders/folder_walker.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// folder_walker.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

FolderWalker::FolderWalker(const ViewSettings& view, Test enters, Test isFound)
    : m_view(view)
    , m_enters(std::move(enters))
    , m_isFound(std::move(isFound))
{
}

const FolderNode* FolderWalker::firstInside(const FolderNode& folder) const
{
    for (const FolderNode* child : shownChildren(folder, m_view)) {
        if (m_isFound(*child)) {
            return child;
        }
        if (child->isFolder && m_enters(*child)) {
            if (const FolderNode* found = firstInside(*child)) {
                return found;
            }
        }
    }
    return nullptr;
}

const FolderNode* FolderWalker::lastInside(const FolderNode& folder) const
{
    const std::vector<const FolderNode*> children = shownChildren(folder, m_view);
    for (auto child = children.rbegin(); child != children.rend(); ++child) {
        if ((*child)->isFolder && m_enters(**child)) {
            if (const FolderNode* found = lastInside(**child)) {
                return found;
            }
        }
        if (m_isFound(**child)) {
            return *child;
        }
    }
    return nullptr;
}

const FolderNode* FolderWalker::next(const FolderNode& node) const
{
    if (node.isFolder && (node.parent == nullptr || m_enters(node))) {
        if (const FolderNode* found = firstInside(node)) {
            return found;
        }
    }
    for (const FolderNode* at = &node; at->parent != nullptr; at = at->parent) {
        const std::vector<const FolderNode*> siblings = shownChildren(*at->parent, m_view);
        auto sibling = std::ranges::find(siblings, at);
        if (sibling == siblings.end()) {
            continue;
        }
        for (++sibling; sibling != siblings.end(); ++sibling) {
            if (m_isFound(**sibling)) {
                return *sibling;
            }
            if ((*sibling)->isFolder && m_enters(**sibling)) {
                if (const FolderNode* found = firstInside(**sibling)) {
                    return found;
                }
            }
        }
    }
    return nullptr;
}

const FolderNode* FolderWalker::previous(const FolderNode& node, const FolderNode& root) const
{
    if (&node == &root) {
        return lastInside(root);
    }
    for (const FolderNode* at = &node; at->parent != nullptr; at = at->parent) {
        const std::vector<const FolderNode*> siblings = shownChildren(*at->parent, m_view);
        auto sibling = std::ranges::find(siblings, at);
        while (sibling != siblings.begin() && sibling != siblings.end()) {
            --sibling;
            if ((*sibling)->isFolder && m_enters(**sibling)) {
                if (const FolderNode* found = lastInside(**sibling)) {
                    return found;
                }
            }
            if (m_isFound(**sibling)) {
                return *sibling;
            }
        }
        if (at->parent->parent != nullptr && m_isFound(*at->parent)) {
            return at->parent;
        }
    }
    return nullptr;
}

} // namespace chrono_compare
