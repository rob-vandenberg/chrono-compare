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


#include "places/item_tree.h"

#include <QStringList>

#include <algorithm>
#include <utility>

// --- Version ------------------------------------------------------------
// item_tree.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr qsizetype longestPath = 4096; // no disk has longer ones
constexpr qsizetype longestName = 255;
constexpr quint32 folderPermissions = 0755;

std::pair<QString, QString> folderAndName(const QString& path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    return {path.first(std::max<qsizetype>(slash, 0)), path.mid(slash + 1)};
}

void visitChildren(const TreeNode& folder, const QString& path,
                   const std::function<void(const QString&, const TreeNode&)>& visit)
{
    for (const auto& [name, child] : folder.children) {
        const QString own = joinedInside(path, name);
        visit(own, *child);
        visitChildren(*child, own, visit);
    }
}

} // namespace

QString joinedInside(const QString& folder, const QString& name)
{
    return folder.isEmpty() ? name : folder + QLatin1Char('/') + name;
}

std::unique_ptr<TreeNode> TreeNode::clone() const
{
    auto copy = std::make_unique<TreeNode>();
    copy->item = item;
    copy->number = number;
    copy->hardLink = hardLink;
    copy->isEncrypted = isEncrypted;
    copy->content = content;
    copy->isChanged = isChanged;
    for (const auto& [name, child] : children) {
        copy->children.emplace_hint(copy->children.end(), name, child->clone());
    }
    return copy;
}

ItemTree::ItemTree() : m_root(std::make_unique<TreeNode>())
{
    m_root->item.type = ItemType::Folder;
    m_root->item.permissions = folderPermissions;
}

std::optional<QString> ItemTree::safePath(const QString& path)
{
    if (path.size() > longestPath || path.contains(QChar(0))) {
        return std::nullopt;
    }
    QStringList parts;
    for (const QString& part : path.split(QLatin1Char('/'))) {
        if (part.isEmpty() || part == QLatin1String(".")) {
            continue;
        }
        if (part == QLatin1String("..") || part.toUtf8().size() > longestName) {
            return std::nullopt;
        }
        parts.append(part);
    }
    return parts.join(QLatin1Char('/'));
}

TreeNode* ItemTree::add(const QString& path, const PlaceItem& item)
{
    TreeNode* at = m_root.get();
    if (path.isEmpty()) {
        at->item.modified = item.modified;
        return at;
    }
    const QStringList parts = path.split(QLatin1Char('/'));
    for (const QString& part : parts) {
        if (!at->item.isFolder()) {
            return nullptr;
        }
        std::unique_ptr<TreeNode>& child = at->children[part];
        if (!child) {
            child = std::make_unique<TreeNode>();
            child->item.name = part;
            child->item.type = ItemType::Folder;
            child->item.permissions = folderPermissions;
        }
        at = child.get();
    }
    // A folder that has something in it stays one.
    if (!item.isFolder() && !at->children.empty()) {
        return nullptr;
    }
    at->item = item;
    at->item.name = parts.last();
    return at;
}

const TreeNode* ItemTree::find(const QString& path) const
{
    const TreeNode* at = m_root.get();
    if (path.isEmpty()) {
        return at;
    }
    for (const QString& part : path.split(QLatin1Char('/'))) {
        const auto child = at->children.find(part);
        if (child == at->children.end()) {
            return nullptr;
        }
        at = child->second.get();
    }
    return at;
}

TreeNode* ItemTree::find(const QString& path)
{
    return const_cast<TreeNode*>(std::as_const(*this).find(path));
}

std::unique_ptr<TreeNode> ItemTree::take(const QString& path)
{
    const auto [folder, name] = folderAndName(path);
    TreeNode* parent = find(folder);
    if (!parent) {
        return nullptr;
    }
    const auto child = parent->children.find(name);
    if (child == parent->children.end()) {
        return nullptr;
    }
    std::unique_ptr<TreeNode> taken = std::move(child->second);
    parent->children.erase(child);
    return taken;
}

bool ItemTree::put(const QString& path, std::unique_ptr<TreeNode> node)
{
    const auto [folder, name] = folderAndName(path);
    TreeNode* parent = find(folder);
    if (!parent || !parent->item.isFolder() || name.isEmpty()) {
        return false;
    }
    node->item.name = name;
    parent->children[name] = std::move(node);
    return true;
}

ItemTree ItemTree::clone() const
{
    ItemTree copy;
    copy.m_root = m_root->clone();
    return copy;
}

FileResult<PlaceItem> ItemTree::look(const QString& path) const
{
    const TreeNode* node = find(path);
    if (!node) {
        return makeFileError(FileErrorKind::NotFound, path);
    }
    return node->item;
}

FileResult<std::vector<PlaceItem>> ItemTree::list(const QString& path) const
{
    const TreeNode* node = find(path);
    if (!node || !node->item.isFolder()) {
        return makeFileError(FileErrorKind::NotFound, path);
    }
    std::vector<PlaceItem> items;
    items.reserve(node->children.size());
    for (const auto& [name, child] : node->children) {
        items.push_back(child->item);
    }
    return items;
}

void forEachNode(const TreeNode& root, const std::function<void(const QString&, const TreeNode&)>& visit)
{
    visitChildren(root, {}, visit);
}

} // namespace chrono_compare::places
