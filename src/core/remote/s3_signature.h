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

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QPair>

// --- Version ------------------------------------------------------------
// s3_signature.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

struct S3Keys
{
    QByteArray accessKey;
    QByteArray secretKey;
    QByteArray token; // of keys that hold for a while only
};

struct S3Request
{
    QByteArray method = "GET";
    QByteArray host; // with the port, when it is not the usual one
    QByteArray path; // encoded, beginning with /
    QList<QPair<QByteArray, QByteArray>> query; // not encoded
    QList<QPair<QByteArray, QByteArray>> headers; // further ones that begin with x-amz-, names in lower case
    QByteArray bodyHash; // SHA-256 in hexadecimal
};

// The query as it stands in the address: encoded, and in order.
QByteArray s3Query(const S3Request& request);

// The headers that sign a request, by version 4 of the signatures Amazon describes.
QList<QByteArray> signedS3Headers(const S3Request& request, const S3Keys& keys, const QByteArray& region,
                                  const QDateTime& time);

} // namespace chrono_compare::remote
