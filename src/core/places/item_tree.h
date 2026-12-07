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

#include "places/place.h"

#include <map>
#include <memory>
#include <vector>

// --- Version ------------------------------------------------------------
// item_tree.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

// The items of an archive or a snapshot as a tree. A folder nobody named, but something lies in, is there too.
struct TreeNode
{
    PlaceItem item;
    std::map<QString, std::unique_ptr<TreeNode>> children;
    qint64 number = -1; // of the item in its archive; -1: it has none of its own
    QString hardLink; // the path of the item that holds the contents
    bool isEncrypted = false;

    // Of an archive being changed.
    LocalCopy content; // in the place of the old contents
    bool isChanged = false; // its path, time or permissions

    std::unique_ptr<TreeNode> clone() const;
};

class ItemTree
{
public:
    ItemTree();

    // The path as a tree can hold it; nothing for a path that would lead out of it, or that no disk could have.
    static std::optional<QString> safePath(const QString& path);

    // The node of a safe path, made when it is not there, with the folders above it; null when something on the way
    // is not a folder.
    TreeNode* add(const QString& path, const PlaceItem& item);
    TreeNode* find(const QString& path);
    const TreeNode* find(const QString& path) const;
    // Takes it, with all that is in it, out of the tree.
    std::unique_ptr<TreeNode> take(const QString& path);
    // False when its folder is not there.
    bool put(const QString& path, std::unique_ptr<TreeNode> node);

    TreeNode& root() { return *m_root; }
    const TreeNode& root() const { return *m_root; }
    ItemTree clone() const;

    FileResult<PlaceItem> look(const QString& path) const;
    FileResult<std::vector<PlaceItem>> list(const QString& path) const;

private:
    std::unique_ptr<TreeNode> m_root;
};

// Every node but the root, folders before what is in them; the path is that of the node.
void forEachNode(const TreeNode& root, const std::function<void(const QString& path, const TreeNode& node)>& visit);

QString joinedInside(const QString& folder, const QString& name);

} // namespace chrono_compare::places
