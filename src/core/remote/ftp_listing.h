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

#include <QDateTime>

#include <optional>

// --- Version ------------------------------------------------------------
// ftp_listing.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

struct FtpEntry
{
    places::PlaceItem item;
    bool hasWholeTime = true; // false: the listing gave the day only
};

// What turns the bytes of a name into text.
using NameDecoder = std::function<QString(const QByteArray&)>;

// The times of listings are the server's own; those of MLSD and MLST are in UTC.
struct FtpListingClock
{
    bool usesLocalTimeZone = false;
    int offset = 0; // minutes from UTC
    QDateTime now = QDateTime::currentDateTimeUtc();
};

// One line of MLSD or MLST; nothing when it is none, or the folder itself or the one above it.
std::optional<FtpEntry> parseFacts(const QByteArray& line, const NameDecoder& decode);

// One line of LIST, in the manner of Unix or of DOS; nothing when it is no item.
std::optional<FtpEntry> parseListLine(const QByteArray& line, const NameDecoder& decode,
                                      const FtpListingClock& clock);

// YYYYMMDDHHMMSS in UTC, as MDTM and MFMT have it.
qint64 ftpTime(const QByteArray& digits);
QByteArray toFtpTime(qint64 milliseconds);

} // namespace chrono_compare::remote
