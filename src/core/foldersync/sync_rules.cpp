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

#include "foldersync/sync_rules.h"

#include <array>
#include <utility>

// --- Version ------------------------------------------------------------
// sync_rules.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare::foldersync {

using folders::ItemStatus;

namespace {

constexpr std::array presets{SyncPreset::UpdateLeft, SyncPreset::UpdateRight, SyncPreset::UpdateBoth,
                             SyncPreset::MirrorToLeft, SyncPreset::MirrorToRight};

constexpr std::array<std::pair<SyncAction, const char*>, 9> actionNames{{
    {SyncAction::LeaveAlone, "leaveAlone"},
    {SyncAction::CopyToRight, "copyToRight"},
    {SyncAction::CopyToLeft, "copyToLeft"},
    {SyncAction::MoveToRight, "moveToRight"},
    {SyncAction::MoveToLeft, "moveToLeft"},
    {SyncAction::DeleteLeft, "deleteLeft"},
    {SyncAction::DeleteRight, "deleteRight"},
    {SyncAction::DeleteBoth, "deleteBoth"},
    {SyncAction::Prompt, "prompt"},
}};

constexpr std::array<std::pair<const char*, SyncAction SyncRules::*>, 6> ruleNames{{
    {"leftNewer", &SyncRules::leftNewer},
    {"rightNewer", &SyncRules::rightNewer},
    {"leftOrphan", &SyncRules::leftOrphan},
    {"rightOrphan", &SyncRules::rightOrphan},
    {"different", &SyncRules::different},
    {"same", &SyncRules::same},
}};

constexpr std::array<ItemStatus, 6> ruleStatuses{ItemStatus::LeftNewer,   ItemStatus::RightNewer,
                                                 ItemStatus::LeftOrphan,  ItemStatus::RightOrphan,
                                                 ItemStatus::Different,   ItemStatus::Same};

} // namespace

SyncAction SyncRules::actionFor(ItemStatus status) const
{
    for (std::size_t i = 0; i < ruleStatuses.size(); ++i) {
        if (ruleStatuses[i] == status) {
            return this->*ruleNames[i].second;
        }
    }
    return SyncAction::LeaveAlone;
}

SyncRules rulesOf(SyncPreset preset)
{
    using Action = SyncAction;
    SyncRules rules;
    switch (preset) {
    case SyncPreset::UpdateLeft:
        rules.rightNewer = rules.rightOrphan = Action::CopyToLeft;
        rules.different = Action::Prompt;
        break;
    case SyncPreset::UpdateRight:
        rules.leftNewer = rules.leftOrphan = Action::CopyToRight;
        rules.different = Action::Prompt;
        break;
    case SyncPreset::UpdateBoth:
        rules.leftNewer = rules.leftOrphan = Action::CopyToRight;
        rules.rightNewer = rules.rightOrphan = Action::CopyToLeft;
        rules.different = Action::Prompt;
        break;
    case SyncPreset::MirrorToLeft:
        rules.leftNewer = rules.rightNewer = rules.different = rules.rightOrphan = Action::CopyToLeft;
        rules.leftOrphan = Action::DeleteLeft;
        break;
    case SyncPreset::MirrorToRight:
        rules.leftNewer = rules.rightNewer = rules.different = rules.leftOrphan = Action::CopyToRight;
        rules.rightOrphan = Action::DeleteRight;
        break;
    case SyncPreset::Custom:
        break;
    }
    return rules;
}

SyncPreset presetOf(const SyncRules& rules)
{
    for (const SyncPreset preset : presets) {
        if (rulesOf(preset) == rules) {
            return preset;
        }
    }
    return SyncPreset::Custom;
}

QList<SyncAction> possibleActions(ItemStatus status)
{
    using Action = SyncAction;
    switch (status) {
    case ItemStatus::LeftOrphan:
        return {Action::LeaveAlone, Action::CopyToRight, Action::MoveToRight, Action::DeleteLeft, Action::Prompt};
    case ItemStatus::RightOrphan:
        return {Action::LeaveAlone, Action::CopyToLeft, Action::MoveToLeft, Action::DeleteRight, Action::Prompt};
    default:
        return {Action::LeaveAlone, Action::CopyToRight, Action::CopyToLeft, Action::DeleteLeft,
                Action::DeleteRight, Action::DeleteBoth, Action::Prompt};
    }
}

QJsonObject SyncSettings::toJson() const
{
    QJsonObject json;
    for (const auto& [name, rule] : ruleNames) {
        for (const auto& [action, actionName] : actionNames) {
            if (rules.*rule == action) {
                json.insert(QLatin1String(name), QLatin1String(actionName));
            }
        }
    }
    json.insert(QStringLiteral("syncEmptyFolders"), syncEmptyFolders);
    json.insert(QStringLiteral("useTrash"), useTrash);
    return json;
}

SyncSettings SyncSettings::fromJson(const QJsonObject& json)
{
    SyncSettings settings;
    for (std::size_t i = 0; i < ruleNames.size(); ++i) {
        const QString name = json.value(QLatin1String(ruleNames[i].first)).toString();
        for (const auto& [action, actionName] : actionNames) {
            if (name == QLatin1String(actionName) && possibleActions(ruleStatuses[i]).contains(action)) {
                settings.rules.*ruleNames[i].second = action;
            }
        }
    }
    settings.syncEmptyFolders = json.value(QStringLiteral("syncEmptyFolders")).toBool(settings.syncEmptyFolders);
    settings.useTrash = json.value(QStringLiteral("useTrash")).toBool(settings.useTrash);
    return settings;
}

} // namespace chrono_compare::foldersync
