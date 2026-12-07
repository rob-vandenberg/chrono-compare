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

#include "operations/operation_text.h"

#include <QLocale>

// --- Version ------------------------------------------------------------
// operation_text.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: An archive that was kept
// v0.0.7: Initial release

namespace chrono_compare::operations {

QString OperationText::name(ActionKind action)
{
    switch (action) {
    case ActionKind::Copy:
        return tr("Copy");
    case ActionKind::Move:
        return tr("Move");
    case ActionKind::Delete:
        return tr("Delete");
    case ActionKind::Exchange:
        return tr("Exchange");
    case ActionKind::Rename:
        return tr("Rename");
    case ActionKind::SetPermissions:
        return tr("Change attributes");
    case ActionKind::Touch:
        return tr("Touch");
    case ActionKind::NewFolder:
        return tr("New folder");
    }
    return {};
}

QString OperationText::started(const OperationRequest& request)
{
    return tr("%1 started").arg(request.title);
}

QString OperationText::finished(const OperationRequest& request, const OperationResult& result)
{
    QString text = result.cancelled ? tr("%1 cancelled: %2 done").arg(request.title).arg(result.done)
                                    : tr("%1 finished: %2 done").arg(request.title).arg(result.done);
    if (result.bytes > 0)
        text += tr(", %1").arg(QLocale().formattedDataSize(result.bytes));
    if (result.skipped > 0)
        text += tr(", %1 skipped").arg(result.skipped);
    if (result.failed > 0)
        text += tr(", %1 failed").arg(result.failed);
    return text;
}

QString OperationText::done(ActionKind action, const QString& source, const QString& target, Outcome outcome)
{
    if (outcome == Outcome::Skipped)
        return tr("%1 skipped: %2").arg(name(action), source.isEmpty() ? target : source);
    if (outcome == Outcome::Kept)
        return tr("Folder kept, it is not empty: %1").arg(source);
    if (source.isEmpty() || target.isEmpty())
        return tr("%1: %2").arg(name(action), source.isEmpty() ? target : source);
    return tr("%1: %2 -> %3").arg(name(action), source, target);
}

QString OperationText::failed(ActionKind action, const FileError& error)
{
    return tr("%1 failed: %2: %3").arg(name(action), error.path, error.reason);
}

QString OperationText::archiveKept(const QString& archive)
{
    return tr("The archive was left as it was: %1").arg(archive);
}

QString OperationText::nameKept(const QString& name, const QString& present)
{
    return tr("%1 could not get its name back and is now called %2").arg(name, present);
}

} // namespace chrono_compare::operations
