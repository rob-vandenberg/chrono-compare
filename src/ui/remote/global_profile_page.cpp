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

#include "remote/global_profile_page.h"

#include "remote/key_maker.h"
#include "settings/path_edit.h"
#include "settings/scaled_sizes.h"

#include <QDir>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtConcurrent>

// --- Version ------------------------------------------------------------
// global_profile_page.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

GlobalProfilePage::GlobalProfilePage(QWidget* parent)
    : QWidget(parent)
    , m_email(new QLineEdit)
    , m_key(new PathEdit(PathEdit::Kind::File))
    , m_certificate(new PathEdit(PathEdit::Kind::File))
    , m_types(new QLineEdit)
{
    const auto group = [this](const QString& title) {
        auto* box = new QGroupBox(title, this);
        return new QFormLayout(box);
    };
    auto* anonymous = group(tr("Anonymous logins"));
    anonymous->addRow(tr("&Email address:"), m_email);
    auto* ssh = group(tr("SSH public key authentication"));
    auto* keyNote = new QLabel(tr("Keys of the SSH agent are used by themselves."));
    keyNote->setWordWrap(true);
    auto* keys = new QPushButton(tr("&Create Keys..."));
    keys->setAutoDefault(false);
    ssh->addRow(keyNote);
    ssh->addRow(tr("SSH private &key file:"), m_key);
    ssh->addRow(QString(), keys);
    auto* tls = group(tr("SSL authentication"));
    auto* certificate = new QPushButton(tr("Create Certi&ficate..."));
    certificate->setAutoDefault(false);
    tls->addRow(tr("SSL client ce&rtificate:"), m_certificate);
    tls->addRow(QString(), certificate);
    auto* ascii = group(tr("ASCII types"));
    auto* typesNote = new QLabel(tr("The endings of files that are transferred as text, where a profile says Auto."));
    typesNote->setWordWrap(true);
    ascii->addRow(typesNote);
    ascii->addRow(tr("E&ndings:"), m_types);
    connect(keys, &QPushButton::clicked, this, &GlobalProfilePage::createKeys);
    connect(certificate, &QPushButton::clicked, this, &GlobalProfilePage::createCertificate);
    auto* layout = new QVBoxLayout(this);
    for (QFormLayout* form : {anonymous, ssh, tls, ascii}) {
        layout->addWidget(form->parentWidget());
    }
    layout->addStretch();
}

void GlobalProfilePage::load(const remote::GlobalSettings& settings)
{
    m_email->setText(settings.anonymousEmail);
    m_key->setPath(settings.sshKeyFile);
    m_certificate->setPath(settings.tlsCertificateFile);
    m_types->setText(settings.asciiTypes.join(QLatin1Char(' ')));
}

void GlobalProfilePage::store(remote::GlobalSettings& settings) const
{
    settings.anonymousEmail = m_email->text().trimmed();
    settings.sshKeyFile = m_key->path();
    settings.tlsCertificateFile = m_certificate->path();
    settings.asciiTypes.clear();
    const QStringList types = m_types->text().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (QString type : types) {
        while (type.startsWith(QLatin1Char('.')) || type.startsWith(QLatin1Char('*'))) {
            type.remove(0, 1);
        }
        if (!type.isEmpty()) {
            settings.asciiTypes.append(type);
        }
    }
}

void GlobalProfilePage::createKeys()
{
    create(tr("Create Keys"), QStringLiteral("chrono-compare-ssh-key"), m_key, true);
}

void GlobalProfilePage::createCertificate()
{
    create(tr("Create Certificate"), QStringLiteral("chrono-compare-certificate.pem"), m_certificate, false);
}

// Twice, because a slip would make a key nobody can use.
void GlobalProfilePage::askPassphrase(const QString& title, const std::function<void(const QString&)>& made)
{
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(title);
    auto* form = new QFormLayout(dialog);
    auto* first = new QLineEdit;
    auto* second = new QLineEdit;
    first->setObjectName(QStringLiteral("passphrase"));
    second->setObjectName(QStringLiteral("passphrase-again"));
    for (QLineEdit* edit : {first, second}) {
        edit->setEchoMode(QLineEdit::Password);
    }
    form->addRow(new QLabel(tr("A passphrase for the new key; empty for none.")));
    form->addRow(tr("&Passphrase:"), first);
    form->addRow(tr("&Again:"), second);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    const auto check = [first, second, buttons] {
        buttons->button(QDialogButtonBox::Ok)->setEnabled(first->text() == second->text());
    };
    connect(first, &QLineEdit::textChanged, dialog, check);
    connect(second, &QLineEdit::textChanged, dialog, check);
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    connect(dialog, &QDialog::accepted, this, [first, made] { made(first->text()); });
    dialog->open();
}

void GlobalProfilePage::create(const QString& title, const QString& proposal, PathEdit* result, bool isKey)
{
    auto* files = new QFileDialog(this, title, QDir::homePath());
    files->setAttribute(Qt::WA_DeleteOnClose);
    files->setAcceptMode(QFileDialog::AcceptSave);
    // A key that is there is never written over.
    files->setOption(QFileDialog::DontConfirmOverwrite);
    files->selectFile(proposal);
    connect(files, &QFileDialog::fileSelected, this, [this, title, result, isKey](const QString& path) {
        const auto make = [this, title, result, path, isKey](const QString& passphrase) {
            auto* watcher = new QFutureWatcher<QString>(this);
            connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, title, result, path, isKey] {
                watcher->deleteLater();
                const QString problem = watcher->result();
                if (problem.isEmpty()) {
                    result->setPath(path);
                }
                const QString done = isKey
                    ? tr("The keys were made. Put the contents of \"%1\" on the server, where it keeps the keys that "
                         "may log in.")
                          .arg(path + QLatin1String(".pub"))
                    : tr("The certificate was made. Give \"%1\" to whoever runs the server. Keep \"%2\" to yourself: it holds the "
                         "key.")
                          .arg(path + QLatin1String(".crt"), path);
                auto* box = new QMessageBox(problem.isEmpty() ? QMessageBox::Information : QMessageBox::Warning, title,
                                            problem.isEmpty() ? done : problem, QMessageBox::Ok, this);
                box->setAttribute(Qt::WA_DeleteOnClose);
                box->setTextFormat(Qt::PlainText);
                box->open();
            });
            watcher->setFuture(QtConcurrent::run([path, passphrase, isKey] {
                return isKey ? remote::makeSshKeys(path, passphrase) : remote::makeClientCertificate(path);
            }));
        };
        if (!isKey) {
            make({});
            return;
        }
        askPassphrase(title, make);
    });
    files->open();
}

} // namespace chrono_compare
