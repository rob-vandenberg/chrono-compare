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

#include "folders/folder_selection.h"

#include <algorithm>
#include <utility>

// --- Version ------------------------------------------------------------
// folder_selection.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: A center side
// v0.0.13: Cheap with very many lines
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

FolderSelection::FolderSelection(FolderRowModel& model, QObject* parent)
    : QObject(parent)
    , m_model(model)
{
    connect(&model, &FolderRowModel::changed, this, &FolderSelection::forgetHidden);
}

SideMark FolderSelection::sidesOf(const FolderRow& row) const
{
    const SideMark sides = m_selected.value(row.key);
    return {sides.left && row.node->has(Side::Left), sides.right && row.node->has(Side::Right),
            sides.center && row.node->has(Side::Center)};
}

QList<SelectedRow> FolderSelection::rows() const
{
    QList<SelectedRow> result;
    if (isEmpty()) {
        return result;
    }
    for (const FolderRow& row : m_model.rows()) {
        if (const SideMark sides = sidesOf(row); sides.any()) {
            result.append({row.node, sides});
        }
    }
    return result;
}

int FolderSelection::currentRow() const
{
    const int row = m_model.rowOfKey(m_current, m_currentHint);
    m_currentHint = row < 0 ? m_currentHint : row;
    return row;
}

const FolderNode* FolderSelection::currentNode() const
{
    const int row = currentRow();
    return row < 0 ? nullptr : m_model.row(row).node;
}

void FolderSelection::add(const FolderRow& row, SideMark sides)
{
    const bool left = sides.left && row.node->has(Side::Left);
    const bool right = sides.right && row.node->has(Side::Right);
    const bool center = sides.center && row.node->has(Side::Center);
    if (left || right || center) {
        SideMark& selected = m_selected[row.key];
        selected = selected.with({left, right, center});
    }
}

void FolderSelection::setCurrent(int row, SideMark sides)
{
    if (row < 0 || row >= m_model.count()) {
        return;
    }
    m_current = m_model.row(row).key;
    m_currentHint = row;
    m_currentSides = sides;
    emit changed();
}

void FolderSelection::select(int row, SideMark sides)
{
    m_selected.clear();
    if (row >= 0 && row < m_model.count()) {
        add(m_model.row(row), sides);
    }
    setCurrent(row, sides);
}

void FolderSelection::selectRange(int from, int to, SideMark sides, bool added)
{
    if (!added) {
        m_selected.clear();
    }
    const int last = std::min(std::max(from, to), m_model.count() - 1);
    for (int row = std::max(0, std::min(from, to)); row <= last; ++row) {
        add(m_model.row(row), sides);
    }
    emit changed();
}

void FolderSelection::toggle(int row, SideMark sides)
{
    if (row < 0 || row >= m_model.count()) {
        return;
    }
    const FolderRow& line = m_model.row(row);
    const FolderNode& node = *line.node;
    const SideMark now = sidesOf(line);
    const bool isOn = (!sides.left || now.left || !node.has(Side::Left))
                   && (!sides.right || now.right || !node.has(Side::Right))
                   && (!sides.center || now.center || !node.has(Side::Center));
    if (!isOn) {
        add(line, sides);
    } else {
        m_selected.remove(line.key);
        add(line, {now.left && !sides.left, now.right && !sides.right, now.center && !sides.center});
    }
    setCurrent(row, sides);
}

void FolderSelection::clear()
{
    m_selected.clear();
    emit changed();
}

void FolderSelection::selectWhere(const std::function<SideMark(const FolderNode&)>& wanted)
{
    m_selected.clear();
    for (const FolderRow& row : m_model.rows()) {
        if (const SideMark sides = wanted(*row.node); sides.any()) {
            add(row, sides);
        }
    }
    emit changed();
}

void FolderSelection::invert()
{
    const QHash<FolderRowKey, SideMark> before = std::exchange(m_selected, {});
    for (const FolderRow& row : m_model.rows()) {
        const SideMark sides = before.value(row.key);
        add(row, {!sides.left, !sides.right, !sides.center});
    }
    emit changed();
}

void FolderSelection::limitTo(Side side)
{
    const QHash<FolderRowKey, SideMark> before = std::exchange(m_selected, {});
    for (auto each = before.cbegin(); each != before.cend(); ++each) {
        if (each->has(side)) {
            m_selected.insert(each.key(), SideMark::only(side));
        }
    }
    m_currentSides = SideMark::only(side);
    emit changed();
}

// A command never works on a line that is not seen.
void FolderSelection::forgetHidden()
{
    if (!isEmpty()) {
        const QHash<FolderRowKey, SideMark> before = std::exchange(m_selected, {});
        m_selected.reserve(before.size());
        for (const FolderRow& row : m_model.rows()) {
            add(row, before.value(row.key));
        }
    }
    // The line the keyboard was on is gone: it goes on from the one that took its place.
    if (!m_current.isNull() && m_model.count() > 0 && currentRow() < 0) {
        m_currentHint = std::clamp(m_currentHint, 0, m_model.count() - 1);
        m_current = m_model.row(m_currentHint).key;
    }
    emit changed();
}

} // namespace chrono_compare
