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

#include "folders/file_operation_requests.h"

// --- Version ------------------------------------------------------------
// file_operation_requests.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

std::unique_ptr<FileOperationRequests>& holder()
{
    static std::unique_ptr<FileOperationRequests> requests;
    return requests;
}

} // namespace

FileOperationRequests* FileOperationRequests::instance()
{
    return holder().get();
}

void FileOperationRequests::setInstance(std::unique_ptr<FileOperationRequests> requests)
{
    holder() = std::move(requests);
}

} // namespace chrono_compare
