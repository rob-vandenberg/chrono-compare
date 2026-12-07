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


#include "files/backup_options.h"

#include <QSettings>

#include <algorithm>
#include <array>

// --- Version ------------------------------------------------------------
// backup_options.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr QLatin1StringView beforeCopyKey("backups/before-copy");
constexpr QLatin1StringView beforeSaveKey("backups/before-save");
constexpr QLatin1StringView namingKey("backups/naming");
constexpr QLatin1StringView folderKey("backups/folder");

struct NamingName
{
    BackupNaming naming;
    QLatin1StringView name;
};

constexpr std::array namingNames{
    NamingName{BackupNaming::TildeExtension, QLatin1StringView("tilde-extension")},
    NamingName{BackupNaming::AppendTilde, QLatin1StringView("append-tilde")},
    NamingName{BackupNaming::AppendBak, QLatin1StringView("append-bak")},
    NamingName{BackupNaming::PrependTilde, QLatin1StringView("prepend-tilde")},
    NamingName{BackupNaming::ReplaceExtension, QLatin1StringView("replace-extension")},
    NamingName{BackupNaming::BakExtension, QLatin1StringView("bak-extension")},
    NamingName{BackupNaming::OwnFolder, QLatin1StringView("own-folder")},
};

} // namespace

BackupSettings loadBackupSettings(const QSettings& settings)
{
    BackupSettings backup;
    backup.beforeCopy = settings.value(beforeCopyKey, backup.beforeCopy).toBool();
    backup.beforeSave = settings.value(beforeSaveKey, backup.beforeSave).toBool();
    backup.folder = settings.value(folderKey).toString();
    const QString name = settings.value(namingKey).toString();
    const auto* found = std::ranges::find(namingNames, name, &NamingName::name);
    if (found != namingNames.end()) {
        backup.naming = found->naming;
    }
    return backup;
}

void saveBackupSettings(QSettings& settings, const BackupSettings& backup)
{
    settings.setValue(beforeCopyKey, backup.beforeCopy);
    settings.setValue(beforeSaveKey, backup.beforeSave);
    settings.setValue(folderKey, backup.folder);
    settings.setValue(namingKey, QString(std::ranges::find(namingNames, backup.naming, &NamingName::naming)->name));
}

} // namespace chrono_compare
