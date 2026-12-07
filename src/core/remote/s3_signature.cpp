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

#include "remote/s3_signature.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QStringList>

#include <algorithm>

// --- Version ------------------------------------------------------------
// s3_signature.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

QByteArray hmac(const QByteArray& key, const QByteArray& message)
{
    return QMessageAuthenticationCode::hash(message, key, QCryptographicHash::Sha256);
}

QByteArray sha256(const QByteArray& text)
{
    return QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex();
}

} // namespace

QByteArray s3Query(const S3Request& request)
{
    QByteArrayList parts;
    for (const auto& [key, value] : request.query) {
        parts.append(key.toPercentEncoding() + '=' + value.toPercentEncoding());
    }
    std::ranges::sort(parts);
    return parts.join('&');
}

QList<QByteArray> signedS3Headers(const S3Request& request, const S3Keys& keys, const QByteArray& region,
                                  const QDateTime& time)
{
    const QByteArray stamp = time.toUTC().toString(QStringLiteral("yyyyMMdd'T'HHmmss'Z'")).toLatin1();
    const QByteArray day = stamp.first(8);
    QList<QPair<QByteArray, QByteArray>> headers = request.headers;
    headers.append({"host", request.host});
    headers.append({"x-amz-content-sha256", request.bodyHash});
    headers.append({"x-amz-date", stamp});
    if (!keys.token.isEmpty()) {
        headers.append({"x-amz-security-token", keys.token});
    }
    std::ranges::sort(headers);
    QByteArray canonicalHeaders;
    QByteArrayList names;
    for (const auto& [name, value] : std::as_const(headers)) {
        canonicalHeaders += name + ':' + value.simplified() + '\n';
        names.append(name);
    }
    const QByteArray signedNames = names.join(';');
    const QByteArray canonical = request.method + '\n' + request.path + '\n' + s3Query(request) + '\n'
        + canonicalHeaders + '\n' + signedNames + '\n' + request.bodyHash;
    const QByteArray scope = day + '/' + region + "/s3/aws4_request";
    const QByteArray toSign = "AWS4-HMAC-SHA256\n" + stamp + '\n' + scope + '\n' + sha256(canonical);
    const QByteArray key
        = hmac(hmac(hmac(hmac("AWS4" + keys.secretKey, day), region), "s3"), "aws4_request");
    QList<QByteArray> result;
    for (const auto& [name, value] : std::as_const(headers)) {
        if (name != "host") {
            result.append(name + ": " + value);
        }
    }
    result.append("Authorization: AWS4-HMAC-SHA256 Credential=" + keys.accessKey + '/' + scope
                  + ", SignedHeaders=" + signedNames + ", Signature=" + hmac(key, toSign).toHex());
    return result;
}

} // namespace chrono_compare::remote
