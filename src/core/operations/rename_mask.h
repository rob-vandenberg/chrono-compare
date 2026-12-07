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

#include <QString>
#include <QStringList>

#include <optional>

// --- Version ------------------------------------------------------------
// rename_mask.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// The overlap of the names: abc1.txt and abc2.txt give abc?.txt; one name gives itself.
QString overlapMask(const QStringList& names);

// The names made from the new mask. Its ? and * stand for what those of the
// overlap mask stood for; where the two do not have the same wildcards, for
// the old name's characters from that place on, as DOS did.
QStringList namesFromMask(const QStringList& names, const QString& newMask);

// The first match of the Perl compatible expression becomes the template, in
// which $1 or \1 is a capture; a name that does not match stays. Nothing when
// the expression is wrong.
std::optional<QStringList> namesFromExpression(const QStringList& names, const QString& expression,
                                               const QString& replacement, QString* error = nullptr);

// Whether a file can be called that.
bool isValidFileName(const QString& name);

} // namespace chrono_compare::operations
