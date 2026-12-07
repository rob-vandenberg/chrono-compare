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

#include "remote/tls_check.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>

#include <openssl/bio.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <memory>
#include <utility>

// --- Version ------------------------------------------------------------
// tls_check.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

class TlsText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::TlsCheck)

public:
    static QString otherServer() { return tr("The certificate belongs to another server."); }
    static QString period(const QString& from, const QString& until) { return tr("%1 to %2").arg(from, until); }
};

using Bio = std::unique_ptr<BIO, decltype(&BIO_free_all)>;

QString textOf(const Bio& bio)
{
    char* data = nullptr;
    const long size = BIO_get_mem_data(bio.get(), &data);
    return size > 0 ? QString::fromUtf8(data, size) : QString();
}

QString nameOf(const X509_NAME* name)
{
    const Bio bio(BIO_new(BIO_s_mem()), &BIO_free_all);
    if (!bio || !name) {
        return {};
    }
    X509_NAME_print_ex(bio.get(), name, 0, XN_FLAG_ONELINE & ~ASN1_STRFLGS_ESC_MSB);
    return textOf(bio);
}

QString timeOf(const ASN1_TIME* time)
{
    const Bio bio(BIO_new(BIO_s_mem()), &BIO_free_all);
    if (!bio || !time) {
        return {};
    }
    ASN1_TIME_print(bio.get(), time);
    return textOf(bio);
}

// The check of the certificate then also asks whether it belongs to the server.
void wantServer(X509_STORE_CTX* store, const QString& host)
{
    QString plain = host;
    if (plain.startsWith(QLatin1Char('[')) && plain.endsWith(QLatin1Char(']'))) {
        plain = plain.mid(1, plain.size() - 2);
    }
    const QByteArray name = plain.toUtf8();
    X509_VERIFY_PARAM* wanted = X509_STORE_CTX_get0_param(store);
    if (X509_VERIFY_PARAM_set1_ip_asc(wanted, name.constData()) != 1) {
        X509_VERIFY_PARAM_set1_host(wanted, name.constData(), std::size_t(name.size()));
    }
}

} // namespace

QByteArray systemCertificatesFile()
{
    static const QByteArray file = [] {
        // Debian and Ubuntu; Fedora and its relatives; openSUSE; Alpine and others.
        for (const char* path :
             {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt",
              "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem", "/etc/ssl/ca-bundle.pem",
              "/var/lib/ca-certificates/ca-bundle.pem", "/etc/ssl/cert.pem"}) {
            if (QFile::exists(QLatin1String(path))) {
                return QByteArray(path);
            }
        }
        return QByteArray();
    }();
    return file;
}

void TlsCheck::setServer(const QString& host, int port)
{
    m_host = host;
    m_port = port;
}

void TlsCheck::apply(void* sslContext)
{
    SSL_CTX_set_cert_verify_callback(static_cast<SSL_CTX*>(sslContext), &TlsCheck::verify, this);
}

std::optional<trust::Question> TlsCheck::takeQuestion()
{
    return std::exchange(m_question, std::nullopt);
}

int TlsCheck::verify(x509_store_ctx_st* store, void* self)
{
    return static_cast<TlsCheck*>(self)->check(store) ? 1 : 0;
}

bool TlsCheck::check(x509_store_ctx_st* store)
{
    X509* certificate = X509_STORE_CTX_get0_cert(store);
    if (!certificate) {
        return false;
    }
    QString host = m_host;
    int port = m_port;
    const auto* connection = static_cast<const SSL*>(
        X509_STORE_CTX_get_ex_data(store, SSL_get_ex_data_X509_STORE_CTX_idx()));
    // A download may lead to another server.
    if (const char* name = connection ? SSL_get_servername(connection, TLSEXT_NAMETYPE_host_name) : nullptr) {
        if (host.compare(QLatin1String(name), Qt::CaseInsensitive) != 0) {
            host = QString::fromLatin1(name);
            port = 443;
        }
    }
    unsigned char* encoded = nullptr;
    const int size = i2d_X509(certificate, &encoded);
    if (size <= 0) {
        return false;
    }
    m_certificate = QByteArray(reinterpret_cast<const char*>(encoded), size);
    OPENSSL_free(encoded);

    wantServer(store, host);
    if (X509_verify_cert(store) == 1) {
        return true;
    }
    const int problem = X509_STORE_CTX_get_error(store);
    trust::Question question;
    question.kind = trust::Kind::Certificate;
    question.server = host + QLatin1Char(':') + QString::number(port);
    question.fingerprint = QString::fromLatin1(
        QCryptographicHash::hash(m_certificate, QCryptographicHash::Sha256).toHex(':').toUpper());
    if (trust::knownOf(question.kind, question.server).fingerprint == question.fingerprint) {
        X509_STORE_CTX_set_error(store, X509_V_OK);
        return true;
    }
    const bool isOther
        = problem == X509_V_ERR_HOSTNAME_MISMATCH || problem == X509_V_ERR_IP_ADDRESS_MISMATCH;
    question.problem = isOther ? TlsText::otherServer()
                               : QString::fromUtf8(X509_verify_cert_error_string(problem));
    question.subject = nameOf(X509_get_subject_name(certificate));
    question.issuer = nameOf(X509_get_issuer_name(certificate));
    question.valid = TlsText::period(timeOf(X509_get0_notBefore(certificate)), timeOf(X509_get0_notAfter(certificate)));
    m_question = question;
    X509_STORE_CTX_set_error(store, problem);
    return false;
}

} // namespace chrono_compare::remote
