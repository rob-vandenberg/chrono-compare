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

#include "folders/folder_row_model.h"

#include <QSet>

#include <functional>

// --- Version ------------------------------------------------------------
// folder_selection.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: A center side
// v0.0.13: Cheap with very many lines
// v0.0.10: Initial release

namespace chrono_compare {

// Which sides of a line are meant.
struct SideMark
{
    bool left = false;
    bool right = false;
    bool center = false;

    static SideMark all() { return {true, true, true}; }
    static SideMark only(folders::Side side)
    {
        return {side == folders::Side::Left, side == folders::Side::Right, side == folders::Side::Center};
    }
    bool any() const { return left || right || center; }
    bool both() const { return left && right; }
    bool has(folders::Side side) const
    {
        return side == folders::Side::Left ? left : (side == folders::Side::Right ? right : center);
    }
    // A single side; with more there is none that is meant.
    bool isSingle() const { return (left ? 1 : 0) + (right ? 1 : 0) + (center ? 1 : 0) == 1; }
    SideMark with(SideMark other) const
    {
        return {left || other.left, right || other.right, center || other.center};
    }
    bool operator==(const SideMark&) const = default;
};

struct SelectedRow
{
    const folders::FolderNode* node = nullptr;
    SideMark sides{};

    int count() const { return (sides.left ? 1 : 0) + (sides.right ? 1 : 0) + (sides.center ? 1 : 0); }
};

// What is selected, on either side, and the line the keyboard is on. Lines are kept by name, not by object, so that
// a command never meets another line than the one that was selected.
class FolderSelection : public QObject
{
    Q_OBJECT

public:
    explicit FolderSelection(FolderRowModel& model, QObject* parent = nullptr);

    SideMark sidesOf(const FolderRow& row) const;
    bool isEmpty() const { return m_selected.isEmpty(); }
    QList<SelectedRow> rows() const;

    int currentRow() const;
    SideMark currentSides() const { return m_currentSides; }
    const folders::FolderNode* currentNode() const;

    // The row becomes the current one and the only one selected, on these sides.
    void select(int row, SideMark sides);
    // All from one row to another are selected, and nothing else unless it is added.
    void selectRange(int from, int to, SideMark sides, bool added);
    void toggle(int row, SideMark sides);
    void setCurrent(int row, SideMark sides);
    void clear();

    // Only what the function says is selected.
    void selectWhere(const std::function<SideMark(const folders::FolderNode&)>& wanted);
    void invert();
    void limitTo(folders::Side side);

signals:
    void changed();

private:
    void add(const FolderRow& row, SideMark sides);
    void forgetHidden();

    FolderRowModel& m_model;
    QHash<FolderRowKey, SideMark> m_selected; // sides on which there is an item
    FolderRowKey m_current;
    mutable int m_currentHint = -1;
    SideMark m_currentSides = SideMark::all();
};

} // namespace chrono_compare
