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


#include "frame/file_operation_options.h"

#include <QSettings>

#include <array>

// --- Version ------------------------------------------------------------
// file_operation_options.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

struct Flag
{
    QLatin1StringView key;
    bool FileOperationOptions::*member;
};

constexpr std::array flags{
    Flag{QLatin1StringView("file-operations/confirm-copy"), &FileOperationOptions::confirmCopy},
    Flag{QLatin1StringView("file-operations/confirm-move"), &FileOperationOptions::confirmMove},
    Flag{QLatin1StringView("file-operations/confirm-read-only"), &FileOperationOptions::confirmReadOnly},
    Flag{QLatin1StringView("file-operations/confirm-overwriting-newer"),
         &FileOperationOptions::confirmOverwritingNewer},
    Flag{QLatin1StringView("file-operations/confirm-replacing-in-move"),
         &FileOperationOptions::confirmReplacingInMove},
    Flag{QLatin1StringView("file-operations/confirm-content-compare"), &FileOperationOptions::confirmContentCompare},
    Flag{QLatin1StringView("file-operations/confirm-delete"), &FileOperationOptions::confirmDelete},
    Flag{QLatin1StringView("file-operations/require-side-in-delete"), &FileOperationOptions::requireSideInDelete},
    Flag{QLatin1StringView("file-operations/confirm-merge"), &FileOperationOptions::confirmMerge},
    Flag{QLatin1StringView("file-operations/include-hidden-items"), &FileOperationOptions::includeHiddenItems},
};

constexpr QLatin1StringView synchronizeKey("file-operations/synchronize-confirmation");
constexpr QLatin1StringView yesToAll("yes-to-all");
constexpr QLatin1StringView noToAll("no-to-all");

} // namespace

FileOperationOptions FileOperationOptions::load(const QSettings& settings)
{
    FileOperationOptions options;
    for (const Flag& flag : flags) {
        options.*flag.member = settings.value(flag.key, options.*flag.member).toBool();
    }
    const QString synchronize = settings.value(synchronizeKey).toString();
    options.synchronize = synchronize == yesToAll ? SynchronizeConfirmation::YesToAll
                        : synchronize == noToAll  ? SynchronizeConfirmation::NoToAll
                                                  : SynchronizeConfirmation::Prompt;
    return options;
}

void FileOperationOptions::save(QSettings& settings) const
{
    for (const Flag& flag : flags) {
        settings.setValue(flag.key, this->*flag.member);
    }
    settings.setValue(synchronizeKey, synchronize == SynchronizeConfirmation::YesToAll ? QString(yesToAll)
                                      : synchronize == SynchronizeConfirmation::NoToAll
                                          ? QString(noToAll)
                                          : QStringLiteral("prompt"));
}

} // namespace chrono_compare
