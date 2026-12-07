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

#include "foldersync/sync_texts.h"

// --- Version ------------------------------------------------------------
// sync_texts.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

using foldersync::SyncAction;
using foldersync::SyncPreset;

const QList<SyncPreset>& allSyncPresets()
{
    static const QList<SyncPreset> presets{SyncPreset::UpdateLeft,   SyncPreset::UpdateRight,
                                           SyncPreset::UpdateBoth,   SyncPreset::MirrorToLeft,
                                           SyncPreset::MirrorToRight, SyncPreset::Custom};
    return presets;
}

QString SyncTexts::action(SyncAction action)
{
    switch (action) {
    case SyncAction::LeaveAlone:
        return tr("Leave Alone");
    case SyncAction::CopyToRight:
        return tr("Copy Left to Right");
    case SyncAction::CopyToLeft:
        return tr("Copy Right to Left");
    case SyncAction::MoveToRight:
        return tr("Move Left to Right");
    case SyncAction::MoveToLeft:
        return tr("Move Right to Left");
    case SyncAction::DeleteLeft:
        return tr("Delete Left");
    case SyncAction::DeleteRight:
        return tr("Delete Right");
    case SyncAction::DeleteBoth:
        return tr("Delete Both");
    case SyncAction::Prompt:
        return tr("Prompt");
    }
    return {};
}

QString SyncTexts::preset(SyncPreset preset)
{
    switch (preset) {
    case SyncPreset::UpdateLeft:
        return tr("Update Left");
    case SyncPreset::UpdateRight:
        return tr("Update Right");
    case SyncPreset::UpdateBoth:
        return tr("Update Both");
    case SyncPreset::MirrorToLeft:
        return tr("Mirror to Left");
    case SyncPreset::MirrorToRight:
        return tr("Mirror to Right");
    case SyncPreset::Custom:
        break;
    }
    return tr("Custom");
}

QString SyncTexts::presetDescription(SyncPreset preset)
{
    switch (preset) {
    case SyncPreset::UpdateLeft:
        return tr("Copy newer and orphan files/folders from right to left.");
    case SyncPreset::UpdateRight:
        return tr("Copy newer and orphan files/folders from left to right.");
    case SyncPreset::UpdateBoth:
        return tr("Copy newer and orphan files/folders to other side.");
    case SyncPreset::MirrorToLeft:
        return tr("Make left identical to right.");
    case SyncPreset::MirrorToRight:
        return tr("Make right identical to left.");
    case SyncPreset::Custom:
        break;
    }
    return tr("As set on the Sync page of the session settings.");
}

QString SyncTexts::presetIcon(SyncPreset preset)
{
    switch (preset) {
    case SyncPreset::UpdateLeft:
        return QStringLiteral("folder-update-left");
    case SyncPreset::UpdateRight:
        return QStringLiteral("folder-update-right");
    case SyncPreset::UpdateBoth:
        return QStringLiteral("folder-update-both");
    case SyncPreset::MirrorToLeft:
        return QStringLiteral("folder-mirror-left");
    case SyncPreset::MirrorToRight:
        return QStringLiteral("folder-mirror-right");
    case SyncPreset::Custom:
        break;
    }
    return QStringLiteral("sync-custom");
}

QString SyncTexts::titlePrefix(SyncPreset preset)
{
    switch (preset) {
    case SyncPreset::UpdateLeft:
    case SyncPreset::UpdateRight:
    case SyncPreset::UpdateBoth:
        return tr("Update");
    case SyncPreset::MirrorToLeft:
    case SyncPreset::MirrorToRight:
        return tr("Mirror");
    case SyncPreset::Custom:
        break;
    }
    return tr("Sync");
}

} // namespace chrono_compare
