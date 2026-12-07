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

#include "remote/key_maker.h"

#include <QCoreApplication>
#include <QFile>
#include <QtEndian>

#include <memory>

#include <openssl/bn.h>
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>

// --- Version ------------------------------------------------------------
// key_maker.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr unsigned int keyBits = 4096;
constexpr long validSeconds = 10L * 365 * 24 * 3600;

class KeyText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::KeyMaker)

public:
    static QString failed() { return tr("The key could not be made."); }
    static QString isThere(const QString& path) { return tr("\"%1\" is there already.").arg(path); }
};

using Key = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using Bio = std::unique_ptr<BIO, decltype(&BIO_free_all)>;
using Number = std::unique_ptr<BIGNUM, decltype(&BN_free)>;
using Certificate = std::unique_ptr<X509, decltype(&X509_free)>;

QByteArray contentOf(const Bio& bio)
{
    char* data = nullptr;
    const long size = BIO_get_mem_data(bio.get(), &data);
    return size > 0 ? QByteArray(data, size) : QByteArray();
}

QByteArray privateText(const Key& key, const QByteArray& passphrase)
{
    const Bio bio(BIO_new(BIO_s_secmem()), &BIO_free_all);
    if (!bio
        || PEM_write_bio_PrivateKey(bio.get(), key.get(), passphrase.isEmpty() ? nullptr : EVP_aes_256_cbc(),
                                    nullptr, 0, nullptr,
                                    passphrase.isEmpty() ? nullptr : const_cast<char*>(passphrase.constData()))
            != 1) {
        return {};
    }
    return contentOf(bio);
}

void append(QByteArray& blob, const QByteArray& part)
{
    char size[4];
    qToBigEndian(quint32(part.size()), size);
    blob.append(size, 4);
    blob.append(part);
}

QByteArray numberOf(const Key& key, const char* name)
{
    BIGNUM* raw = nullptr;
    if (EVP_PKEY_get_bn_param(key.get(), name, &raw) != 1) {
        return {};
    }
    const Number number(raw, &BN_free);
    QByteArray bytes(BN_num_bytes(number.get()), Qt::Uninitialized);
    BN_bn2bin(number.get(), reinterpret_cast<unsigned char*>(bytes.data()));
    // Positive, so the first bit is not set.
    return !bytes.isEmpty() && (uchar(bytes.at(0)) & 0x80) ? QByteArray(1, '\0') + bytes : bytes;
}

// As ssh has it in its files.
QByteArray publicText(const Key& key)
{
    QByteArray blob;
    append(blob, "ssh-rsa");
    append(blob, numberOf(key, OSSL_PKEY_PARAM_RSA_E));
    append(blob, numberOf(key, OSSL_PKEY_PARAM_RSA_N));
    return "ssh-rsa " + blob.toBase64() + " chrono-compare\n";
}

QString writeNew(const QString& path, const QByteArray& text, bool isPrivate)
{
    if (QFile::exists(path)) {
        return KeyText::isThere(path);
    }
    QFile file(path);
    const QFileDevice::Permissions own = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly,
                   isPrivate ? own : own | QFileDevice::ReadGroup | QFileDevice::ReadOther)) {
        return file.errorString();
    }
    if (file.write(text) != text.size() || !file.flush()) {
        const QString problem = file.errorString();
        file.remove();
        return problem;
    }
    return {};
}

} // namespace

QString makeSshKeys(const QString& path, const QString& passphrase)
{
    const QString publicPath = path + QLatin1String(".pub");
    for (const QString& file : {path, publicPath}) {
        if (QFile::exists(file)) {
            return KeyText::isThere(file);
        }
    }
    const Key key(EVP_RSA_gen(keyBits), &EVP_PKEY_free);
    const QByteArray text = key ? privateText(key, passphrase.toUtf8()) : QByteArray();
    if (text.isEmpty()) {
        return KeyText::failed();
    }
    if (const QString problem = writeNew(path, text, true); !problem.isEmpty()) {
        return problem;
    }
    const QString problem = writeNew(publicPath, publicText(key), false);
    if (!problem.isEmpty()) {
        // Half a pair would only be in the way of the next one.
        QFile::remove(path);
    }
    return problem;
}

QString makeClientCertificate(const QString& path)
{
    const QString publicPath = path + QLatin1String(".crt");
    for (const QString& file : {path, publicPath}) {
        if (QFile::exists(file)) {
            return KeyText::isThere(file);
        }
    }
    const Key key(EVP_RSA_gen(keyBits), &EVP_PKEY_free);
    const Certificate certificate(X509_new(), &X509_free);
    if (!key || !certificate) {
        return KeyText::failed();
    }
    const std::unique_ptr<X509_NAME, decltype(&X509_NAME_free)> name(X509_NAME_new(), &X509_NAME_free);
    X509_NAME_add_entry_by_txt(name.get(), "CN", MBSTRING_ASC,
                               reinterpret_cast<const unsigned char*>("Chrono Compare"), -1, -1, 0);
    const Number serial(BN_new(), &BN_free);
    BN_rand(serial.get(), 120, BN_RAND_TOP_ANY, BN_RAND_BOTTOM_ANY);
    BN_to_ASN1_INTEGER(serial.get(), X509_get_serialNumber(certificate.get()));
    X509_set_version(certificate.get(), X509_VERSION_3);
    X509_gmtime_adj(X509_getm_notBefore(certificate.get()), 0);
    X509_gmtime_adj(X509_getm_notAfter(certificate.get()), validSeconds);
    X509_set_subject_name(certificate.get(), name.get());
    X509_set_issuer_name(certificate.get(), name.get());
    X509_set_pubkey(certificate.get(), key.get());
    const Bio bio(BIO_new(BIO_s_mem()), &BIO_free_all);
    if (X509_sign(certificate.get(), key.get(), EVP_sha256()) == 0
        || PEM_write_bio_X509(bio.get(), certificate.get()) != 1) {
        return KeyText::failed();
    }
    const QByteArray secret = privateText(key, {});
    if (secret.isEmpty()) {
        return KeyText::failed();
    }
    const QByteArray shown = contentOf(bio);
    if (const QString problem = writeNew(path, secret + shown, true); !problem.isEmpty()) {
        return problem;
    }
    const QString problem = writeNew(publicPath, shown, false);
    if (!problem.isEmpty()) {
        QFile::remove(path);
    }
    return problem;
}

} // namespace chrono_compare::remote
