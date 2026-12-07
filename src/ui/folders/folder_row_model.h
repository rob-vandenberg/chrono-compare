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

#include "folders/folder_comparison.h"
#include "folders/folder_view.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <optional>
#include <vector>

// --- Version ------------------------------------------------------------
// folder_row_model.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Lines named by hashes; finding one without a search
// v0.0.10: Initial release

namespace chrono_compare {

// What names a line through every refresh, however its object comes and goes: a hash of its path, so long that no two
// lines ever share one.
struct FolderRowKey
{
    quint64 first = 0;
    quint64 second = 0;

    bool isNull() const { return first == 0 && second == 0; }
    bool operator==(const FolderRowKey&) const = default;
    friend size_t qHash(const FolderRowKey& key, size_t seed = 0) noexcept
    {
        return static_cast<size_t>(key.first) ^ seed;
    }
};

FolderRowKey folderNodeKey(const folders::FolderNode& node);
// Of a line in the folder of that key.
FolderRowKey folderNodeKey(const FolderRowKey& folder, const folders::FolderNode& node);

struct FolderRow
{
    const folders::FolderNode* node = nullptr;
    FolderRowKey key{};
    int depth = 0;
    bool isOpen = false;
    bool isLast = false;    // of the lines of its folder
    quint64 openLevels = 0; // bit n: the folder at depth n has more lines below this one
};

// The lines of a folder view, one list for all its sides. Built again when it is next asked for after a change, so
// it never holds a line that is gone. Building it only walks the lines; nothing is made of their names.
class FolderRowModel : public QObject
{
    Q_OBJECT

public:
    enum class AutoOpen { None, WithDifferences, All };

    explicit FolderRowModel(folders::FolderComparison& comparison, QObject* parent = nullptr);

    const std::vector<FolderRow>& rows();
    int count() { return static_cast<int>(rows().size()); }
    const FolderRow& row(int index) { return rows()[static_cast<std::size_t>(index)]; }
    int rowOf(const folders::FolderNode* node) { return rowOfKey(folderNodeKey(*node)); }
    // The hint is looked at first.
    int rowOfKey(const FolderRowKey& key, int hint = -1);

    folders::FolderComparison& comparison() const { return m_comparison; }
    const folders::FolderSettings& settings() const { return m_comparison.settings(); }

    // Which folders are open before the person opens or closes one.
    void setAutoOpen(AutoOpen mode);
    void setOpen(const folders::FolderNode* folder, bool open);
    void openSubfolders(const folders::FolderNode* folder);
    void closeSubfolders(const folders::FolderNode* folder);
    void expandAll();
    void collapseAll();

    // Opens the folders a line lies in.
    void reveal(const folders::FolderNode* node);

    // After a change of the view settings.
    void invalidate();

signals:
    // The rows or what they show may be different; not more often than the screen needs.
    void changed();

private:
    struct OpenState
    {
        std::optional<bool> open{};
        std::optional<AutoOpen> inside{};
    };

    using Nodes = std::vector<const folders::FolderNode*>;

    void addRows(const folders::FolderNode& folder, const FolderRowKey& folderKey, int depth, quint64 openLevels,
                 AutoOpen mode);
    Nodes shownInOrder(const folders::FolderNode& folder);
    void forgetOrders(const folders::FolderNode& folder);
    bool opensByItself(const folders::FolderNode& folder, AutoOpen mode) const;
    void forgetInside(const folders::FolderNode& folder);
    void scanWanted();
    void changeNow();

    folders::FolderComparison& m_comparison;
    std::vector<FolderRow> m_rows;
    QHash<FolderRowKey, int> m_index; // of the rows; empty until it is needed
    QHash<const folders::FolderNode*, Nodes> m_orders; // children in an order other than that of their names
    QHash<FolderRowKey, OpenState> m_states;
    QSet<FolderRowKey> m_scanAsked;
    std::vector<FolderRowKey> m_scanWanted;
    AutoOpen m_autoOpen = AutoOpen::None;
    bool m_isDirty = true;
    QTimer m_timer;
};

} // namespace chrono_compare
