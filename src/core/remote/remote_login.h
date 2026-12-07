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

#include "remote/remote_client.h"

#include <functional>

// --- Version ------------------------------------------------------------
// remote_login.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// Logs in with what is known, then with what the person gives, until the server agrees, refuses for another reason, or
// the person gives up. attempt: PermissionDenied is a wrong user name or password. Without a user name it is tried
// without both first, unless one is needed.
FileError logIn(const ClientSetup& setup, const StopRequested& stop, bool needsUser,
                const std::function<FileError(const QString& user, const QString& password)>& attempt);

// What an upload is called until it is whole: a name nobody uses, beside the file it is to be.
QString temporaryNameBeside(const QString& path);
QString temporaryEnding();

} // namespace chrono_compare::remote
