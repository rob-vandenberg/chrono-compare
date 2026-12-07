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

#include "operations/operation_events.h"

#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// operation_text.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: An archive that was kept
// v0.0.7: Initial release

namespace chrono_compare::operations {

// The sentences of the log.
class OperationText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::operations::OperationText)

public:
    // "Copy"; the name of the action.
    static QString name(ActionKind action);
    static QString started(const OperationRequest& request);
    static QString finished(const OperationRequest& request, const OperationResult& result);
    static QString done(ActionKind action, const QString& source, const QString& target, Outcome outcome);
    static QString failed(ActionKind action, const FileError& error);
    static QString archiveKept(const QString& archive);
    static QString nameKept(const QString& name, const QString& present);
};

} // namespace chrono_compare::operations
