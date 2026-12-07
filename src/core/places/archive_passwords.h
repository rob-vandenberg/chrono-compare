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

#include "places/place.h"

#include <optional>

// --- Version ------------------------------------------------------------
// archive_passwords.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

// The passwords of archives, in memory only, until the program ends.
namespace chrono_compare::places::passwords {

// Asks the person, from a worker thread; nothing: the person gave none.
using Asker =
    std::function<std::optional<QString>(const QString& archive, bool lastWasWrong, const StopRequested& stop)>;
void setAsker(Asker asker);

// The known password, or the person's answer. A refusal holds until forgetRefusals(), so that a comparison of many
// files asks once. tried: what turned out to be wrong.
std::optional<QString> passwordOf(const QString& archive, const std::optional<QString>& tried,
                                  const StopRequested& stop);
void forgetRefusals();

} // namespace chrono_compare::places::passwords
