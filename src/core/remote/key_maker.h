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

// --- Version ------------------------------------------------------------
// key_maker.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// Makes a private key for SSH at the path and its public key beside it, with .pub. What is there is never written over.
// Gives what went wrong, empty when nothing did. Takes a while; not on the thread of the windows.
QString makeSshKeys(const QString& path, const QString& passphrase);

// Makes a certificate signed by itself, and its key, in one file, and the certificate alone beside it, with .crt, to be given
// away.
QString makeClientCertificate(const QString& path);

} // namespace chrono_compare::remote
