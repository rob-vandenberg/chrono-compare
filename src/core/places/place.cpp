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


#include "places/place.h"

#include <QFile>

// --- Version ------------------------------------------------------------
// place.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

class KeptFile : public QFile
{
public:
    explicit KeptFile(const LocalCopy& copy) : QFile(copy.path), m_copy(copy) {}

private:
    LocalCopy m_copy;
};

} // namespace

std::unique_ptr<QIODevice> openLocalCopy(const LocalCopy& copy, FileError* error)
{
    auto file = std::make_unique<KeptFile>(copy);
    if (!file->open(QIODevice::ReadOnly | QIODevice::Unbuffered)) {
        *error = placeError(copy.path, file->errorString());
        return nullptr;
    }
    return file;
}

std::unique_ptr<QIODevice> Place::open(const QString& inside, const StopRequested& stop, FileError* error)
{
    const FileResult<LocalCopy> copy = fetch(inside, stop, {});
    if (!copy.ok()) {
        *error = copy.error;
        return nullptr;
    }
    return openLocalCopy(*copy.value, error);
}

FileError placeError(const QString& path, const QString& reason)
{
    return {FileErrorKind::Other, path, reason};
}

} // namespace chrono_compare::places
