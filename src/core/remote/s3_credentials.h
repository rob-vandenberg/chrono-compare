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

#include "remote/remote_profile.h"
#include "remote/s3_signature.h"

#include <optional>

// --- Version ------------------------------------------------------------
// s3_credentials.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

struct FoundS3Keys
{
    S3Keys keys;
    QString region;
};

// The keys of a credentials or a config file of the Amazon tools.
std::optional<FoundS3Keys> s3KeysOfFile(const QString& file, const QString& profile);

// As the profile says: from the file it names or the usual one, or from the environment.
std::optional<FoundS3Keys> s3KeysOf(const Profile& profile);

} // namespace chrono_compare::remote
