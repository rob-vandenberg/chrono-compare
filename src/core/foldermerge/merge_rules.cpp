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

#include "foldermerge/merge_rules.h"

#include <array>

// --- Version ------------------------------------------------------------
// merge_rules.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare::foldermerge {

using folders::FolderNode;
using folders::ItemStatus;
using folders::Side;

namespace {

constexpr std::array<const char*, 3> targetNames{"left", "right", "other"};

// The version a line becomes, when one side has it.
std::optional<Side> versionOf(const FolderNode& node, ItemStatus status)
{
    switch (status) {
    case ItemStatus::Unchanged:
        return node.has(Side::Center) ? Side::Center : Side::Left;
    case ItemStatus::LeftAdd:
    case ItemStatus::LeftDelete:
    case ItemStatus::LeftChange:
    case ItemStatus::SameChange:
        return Side::Left;
    case ItemStatus::RightAdd:
    case ItemStatus::RightDelete:
    case ItemStatus::RightChange:
        return Side::Right;
    default:
        return std::nullopt;
    }
}

// Whether the target already holds it.
bool isAlready(ItemStatus status, MergeTarget target)
{
    if (target == MergeTarget::Other) {
        return false;
    }
    if (status == ItemStatus::Unchanged || status == ItemStatus::SameChange) {
        return true;
    }
    const bool isLefts = status == ItemStatus::LeftAdd || status == ItemStatus::LeftDelete
                      || status == ItemStatus::LeftChange;
    return isLefts == (target == MergeTarget::Left);
}

} // namespace

MergeAction mergeActionOf(const FolderNode& node, MergeTarget target, bool ignoreUnimportant)
{
    const ItemStatus status = node.status[ignoreUnimportant ? 1 : 0];
    if (node.isIgnored || status == ItemStatus::Unknown || status == ItemStatus::Error) {
        return MergeAction::None;
    }
    if (status == ItemStatus::Conflict) {
        return MergeAction::Manual;
    }
    if (status == ItemStatus::MergeableChange) {
        return MergeAction::Automatic;
    }
    const std::optional<Side> version = versionOf(node, status);
    if (!version || isAlready(status, target)) {
        return MergeAction::None;
    }
    if (!node.has(*version)) {
        return MergeAction::Delete;
    }
    return *version == Side::Left     ? MergeAction::TakeLeft
         : *version == Side::Center ? MergeAction::TakeCenter
                                      : MergeAction::TakeRight;
}

QJsonObject MergeSettings::toJson() const
{
    return {{QStringLiteral("target"), QLatin1String(targetNames[static_cast<std::size_t>(target)])},
            {QStringLiteral("showCenter"), showCenter}};
}

MergeSettings MergeSettings::fromJson(const QJsonObject& json)
{
    MergeSettings settings;
    for (std::size_t i = 0; i < targetNames.size(); ++i) {
        if (json.value(QStringLiteral("target")).toString() == QLatin1String(targetNames[i])) {
            settings.target = static_cast<MergeTarget>(i);
        }
    }
    settings.showCenter = json.value(QStringLiteral("showCenter")).toBool(settings.showCenter);
    return settings;
}

} // namespace chrono_compare::foldermerge
