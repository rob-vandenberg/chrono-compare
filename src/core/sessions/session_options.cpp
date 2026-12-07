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


#include "sessions/session_options.h"

#include <QSettings>

#include <algorithm>

// --- Version ------------------------------------------------------------
// session_options.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr QLatin1StringView maximumKey("sessions/maximum-auto-saved");
constexpr QLatin1StringView sharedKey("sessions/shared-file");

} // namespace

SessionOptions SessionOptions::load(const QSettings& settings)
{
    SessionOptions options;
    options.maximumAutoSaved = std::max(0, settings.value(maximumKey, options.maximumAutoSaved).toInt());
    options.sharedFile = settings.value(sharedKey).toString();
    return options;
}

void SessionOptions::save(QSettings& settings) const
{
    settings.setValue(maximumKey, maximumAutoSaved);
    settings.setValue(sharedKey, sharedFile);
}

} // namespace chrono_compare
