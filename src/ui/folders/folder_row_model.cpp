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

#include "folders/folder_row_model.h"

#include <algorithm>
#include <iterator>
#include <utility>

// --- Version ------------------------------------------------------------
// folder_row_model.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Lines named by hashes; finding one without a search; orders are kept
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int refreshMilliseconds = 60;
constexpr int deepestLine = 63;

// The name counts, not the sides it is on: a file that was copied across is still the same line.
quint64 mixed(quint64 value, const FolderNode& node)
{
    const auto add = [&value](const void* data, qsizetype size) {
        value = static_cast<quint64>(qHashBits(data, static_cast<size_t>(size), static_cast<size_t>(value)))
                  * 0x9e3779b97f4a7c15ULL
              + static_cast<quint64>(size);
    };
    const FolderEntry* first = nullptr;
    value = value * 31 + (node.isFolder ? 2U : 1U);
    for (const Side side : allSides) {
        const FolderEntry* entry = node.entry(side);
        if (entry == nullptr
            || (first != nullptr && entry->name == first->name && entry->rawName == first->rawName
                && entry->flatFolder == first->flatFolder)) {
            continue;
        }
        add(entry->name.constData(), entry->name.size() * qsizetype(sizeof(QChar)));
        if (!entry->rawName.isEmpty()) {
            add(entry->rawName.constData(), entry->rawName.size());
        }
        if (!entry->flatFolder.isEmpty()) {
            add(entry->flatFolder.constData(), entry->flatFolder.size());
        }
        first = first == nullptr ? entry : first;
    }
    return value;
}

// Where the two halves of the keys begin.
constexpr FolderRowKey rootKey{0x6c62272e07bb0142ULL, 0xcbf29ce484222325ULL};

} // namespace

FolderRowKey folderNodeKey(const FolderRowKey& folder, const FolderNode& node)
{
    return {mixed(folder.first, node), mixed(folder.second, node)};
}

FolderRowKey folderNodeKey(const FolderNode& node)
{
    return node.parent == nullptr ? rootKey : folderNodeKey(folderNodeKey(*node.parent), node);
}

FolderRowModel::FolderRowModel(FolderComparison& comparison, QObject* parent)
    : QObject(parent)
    , m_comparison(comparison)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(refreshMilliseconds);
    connect(&m_timer, &QTimer::timeout, this, &FolderRowModel::changed);
    connect(&comparison, &FolderComparison::aboutToReset, this, [this] {
        m_scanAsked.clear();
        m_orders.clear();
        invalidate();
    });
    connect(&comparison, &FolderComparison::wasReset, this, &FolderRowModel::invalidate);
    connect(&comparison, &FolderComparison::childrenAboutToChange, this, [this](const FolderNode* folder) {
        forgetOrders(*folder);
        invalidate();
    });
    connect(&comparison, &FolderComparison::childrenChanged, this, &FolderRowModel::invalidate);
    connect(&comparison, &FolderComparison::nodeChanged, this, &FolderRowModel::invalidate);
}

void FolderRowModel::invalidate()
{
    m_isDirty = true;
    if (!m_timer.isActive()) {
        m_timer.start();
    }
}

void FolderRowModel::changeNow()
{
    m_isDirty = true;
    emit changed();
}

const std::vector<FolderRow>& FolderRowModel::rows()
{
    if (m_isDirty) {
        m_isDirty = false;
        m_rows.clear();
        m_index.clear();
        if (settings().view.sort == SortOrder{}) {
            m_orders.clear();
        }
        if (const FolderNode* root = m_comparison.root()) {
            addRows(*root, rootKey, 0, 0, m_autoOpen);
        }
        if (!m_scanWanted.empty()) {
            QTimer::singleShot(0, this, &FolderRowModel::scanWanted);
        }
    }
    return m_rows;
}

bool FolderRowModel::opensByItself(const FolderNode& folder, AutoOpen mode) const
{
    if (mode == AutoOpen::None || folder.isExcluded()) {
        return false;
    }
    if (mode == AutoOpen::All) {
        return true;
    }
    const FolderColors left = folderColors(folder, Side::Left, settings().view);
    return left.newerOrDifferent || left.older || left.orphan
        || folderColors(folder, Side::Right, settings().view).orphan;
}

// An order that was found is kept; what changed in it since is often nothing.
FolderRowModel::Nodes FolderRowModel::shownInOrder(const FolderNode& folder)
{
    const ViewSettings& view = settings().view;
    if (view.sort == SortOrder{}) {
        return shownChildren(folder, view);
    }
    Nodes& order = m_orders[&folder];
    const auto isBefore = [&view](const FolderNode* first, const FolderNode* second) {
        return columnPutsBefore(*first, *second, view.sort);
    };
    if (order.size() != folder.children.size() || !std::is_sorted(order.begin(), order.end(), isBefore)) {
        order.clear();
        for (const auto& child : folder.children) {
            order.push_back(child.get());
        }
        sortChildren(&order, view.sort);
    }
    Nodes shown;
    shown.reserve(order.size());
    std::copy_if(order.begin(), order.end(), std::back_inserter(shown),
                 [&view](const FolderNode* node) { return isShown(*node, view); });
    return shown;
}

// Also of what is inside, which may go with it.
void FolderRowModel::forgetOrders(const FolderNode& folder)
{
    if (m_orders.isEmpty()) {
        return;
    }
    Nodes folders{&folder};
    while (!folders.empty()) {
        const FolderNode* next = folders.back();
        folders.pop_back();
        m_orders.remove(next);
        for (const auto& child : next->children) {
            if (child->isFolder) {
                folders.push_back(child.get());
            }
        }
    }
}

void FolderRowModel::addRows(const FolderNode& folder, const FolderRowKey& folderKey, int depth, quint64 openLevels,
                             AutoOpen mode)
{
    const Nodes children = shownInOrder(folder);
    for (std::size_t index = 0; index < children.size(); ++index) {
        const FolderNode* child = children[index];
        FolderRow row{child, folderNodeKey(folderKey, *child), depth, false, index + 1 == children.size(), openLevels};
        if (!child->isFolder) {
            m_rows.push_back(row);
            continue;
        }
        const FolderRowKey key = row.key;
        const OpenState state = m_states.value(key);
        row.isOpen = state.open.value_or(opensByItself(*child, mode));
        m_rows.push_back(row);
        if (!row.isOpen) {
            continue;
        }
        if (child->scanState == ScanState::NotScanned && !child->isLoop && !m_scanAsked.contains(key)) {
            // Once: after Stop it stays as it is until the person opens it again.
            m_scanAsked.insert(key);
            m_scanWanted.push_back(key);
        }
        quint64 levels = openLevels;
        if (!row.isLast && depth <= deepestLine) {
            levels |= quint64(1) << depth;
        }
        addRows(*child, key, depth + 1, levels, state.inside.value_or(mode));
    }
}

void FolderRowModel::scanWanted()
{
    const std::vector<FolderRowKey> wanted = std::exchange(m_scanWanted, {});
    const QSet<FolderRowKey> keys(wanted.begin(), wanted.end());
    std::vector<const FolderNode*> found;
    for (const FolderRow& row : rows()) {
        if (row.isOpen && keys.contains(row.key)) {
            found.push_back(row.node);
        }
    }
    // A scan only answers later, so the lines stay while this runs.
    for (const FolderNode* folder : found) {
        m_comparison.scan(folder);
    }
}

int FolderRowModel::rowOfKey(const FolderRowKey& key, int hint)
{
    const std::vector<FolderRow>& all = rows();
    if (key.isNull() || all.empty()) {
        return -1;
    }
    if (hint >= 0 && hint < static_cast<int>(all.size()) && row(hint).key == key) {
        return hint;
    }
    if (m_index.isEmpty()) {
        m_index.reserve(static_cast<qsizetype>(all.size()));
        for (std::size_t index = 0; index < all.size(); ++index) {
            m_index.insert(all[index].key, static_cast<int>(index));
        }
    }
    return m_index.value(key, -1);
}

void FolderRowModel::forgetInside(const FolderNode& folder)
{
    if (m_states.isEmpty()) {
        return;
    }
    for (const auto& child : folder.children) {
        if (child->isFolder) {
            m_states.remove(folderNodeKey(*child));
            forgetInside(*child);
        }
    }
}

void FolderRowModel::setAutoOpen(AutoOpen mode)
{
    m_autoOpen = mode;
    invalidate();
}

void FolderRowModel::setOpen(const FolderNode* folder, bool open)
{
    const FolderRowKey key = folderNodeKey(*folder);
    m_states[key].open = open;
    if (open) {
        m_comparison.scan(folder);
    }
    changeNow();
}

void FolderRowModel::openSubfolders(const FolderNode* folder)
{
    const FolderRowKey key = folderNodeKey(*folder);
    forgetInside(*folder);
    m_states[key] = {true, AutoOpen::All};
    m_comparison.scanWithSubfolders(folder);
    changeNow();
}

void FolderRowModel::closeSubfolders(const FolderNode* folder)
{
    const FolderRowKey key = folderNodeKey(*folder);
    forgetInside(*folder);
    m_states[key] = {false, AutoOpen::None};
    changeNow();
}

void FolderRowModel::expandAll()
{
    m_states.clear();
    m_scanAsked.clear();
    m_autoOpen = AutoOpen::All;
    if (const FolderNode* root = m_comparison.root()) {
        m_comparison.scanWithSubfolders(root);
    }
    changeNow();
}

void FolderRowModel::collapseAll()
{
    m_states.clear();
    m_autoOpen = AutoOpen::None;
    changeNow();
}

void FolderRowModel::reveal(const FolderNode* node)
{
    for (const FolderNode* folder = node->parent; folder != nullptr && folder->parent != nullptr;
         folder = folder->parent) {
        m_states[folderNodeKey(*folder)].open = true;
    }
    changeNow();
}

} // namespace chrono_compare
