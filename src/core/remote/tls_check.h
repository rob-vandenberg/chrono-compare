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

#include "remote/trust.h"

#include <QByteArray>
#include <QString>

#include <optional>

struct x509_store_ctx_st;

// --- Version ------------------------------------------------------------
// tls_check.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

// The file with the certificates the system trusts; empty when none is found.
QByteArray systemCertificatesFile();

// Checks the certificate of a server while the connection is made: the system has to trust it and it has to be the
// server's, or the person has trusted exactly this one before. Otherwise the connection is not made, and what there
// is to ask is kept.
class TlsCheck
{
public:
    void setServer(const QString& host, int port);
    // For the SSL_CTX of a connection.
    void apply(void* sslContext);

    std::optional<trust::Question> takeQuestion();
    QByteArray lastCertificate() const { return m_certificate; } // as DER

private:
    static int verify(x509_store_ctx_st* store, void* self);
    bool check(x509_store_ctx_st* store);

    QString m_host;
    int m_port = 0;
    QByteArray m_certificate;
    std::optional<trust::Question> m_question;
};

} // namespace chrono_compare::remote
