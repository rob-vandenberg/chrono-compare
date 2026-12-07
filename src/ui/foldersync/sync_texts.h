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

#include "foldersync/sync_rules.h"

#include <QCoreApplication>
#include <QString>

// --- Version ------------------------------------------------------------
// sync_texts.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

// The words and icons of the synchronizations.
class SyncTexts
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::SyncTexts)

public:
    static QString action(foldersync::SyncAction action);
    static QString preset(foldersync::SyncPreset preset);
    static QString presetDescription(foldersync::SyncPreset preset);
    static QString presetIcon(foldersync::SyncPreset preset);
    // In front of the paths in the title.
    static QString titlePrefix(foldersync::SyncPreset preset);
};

// In the order they are offered.
const QList<foldersync::SyncPreset>& allSyncPresets();

} // namespace chrono_compare
