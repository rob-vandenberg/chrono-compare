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


#include "places/password_dialog.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// password_dialog.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Also for remote services, with a user name and the password store
// v0.2.31: Initial release

namespace chrono_compare {

PasswordDialog::PasswordDialog(const QString& archive, bool lastWasWrong, QWidget* parent)
    : PasswordDialog({.title = tr("Archive Password"),
                      .name = archive,
                      .user = {},
                      .asksUser = false,
                      .maySave = false,
                      .lastWasWrong = lastWasWrong},
                     parent)
{
}

PasswordDialog::PasswordDialog(const Setup& setup, QWidget* parent)
    : QDialog(parent)
    , m_user(new QLineEdit(setup.user))
    , m_password(new QLineEdit)
    , m_save(new QCheckBox(tr("&Save password in the password store")))
{
    setWindowTitle(setup.title);
    auto* sentence = new QLabel(!setup.lastWasWrong ? tr("Enter the password of:")
                                    : setup.asksUser
                                    ? tr("The user name or the password is not right. Enter the password of:")
                                    : tr("The password is not right. Enter the password of:"));
    auto* name = new QLabel(setup.name);
    name->setTextFormat(Qt::PlainText);
    name->setWordWrap(true);
    m_password->setObjectName(QStringLiteral("password"));
    m_password->setEchoMode(QLineEdit::Password);
    auto* shows = new QCheckBox(tr("&Show password"));
    connect(shows, &QCheckBox::toggled, this,
            [this](bool shown) { m_password->setEchoMode(shown ? QLineEdit::Normal : QLineEdit::Password); });
    auto* form = new QFormLayout;
    m_user->setObjectName(QStringLiteral("user"));
    m_save->setObjectName(QStringLiteral("save"));
    m_save->setChecked(setup.maySave);
    if (setup.asksUser || !setup.user.isEmpty()) {
        form->addRow(tr("&User name:"), m_user);
        m_user->setReadOnly(!setup.asksUser);
    } else {
        m_user->setParent(this);
        m_user->hide();
    }
    form->addRow(tr("&Password:"), m_password);
    form->addRow(QString(), shows);
    auto* note = new QLabel(tr("It is remembered until the program ends, and never stored."));
    note->setWordWrap(true);
    if (setup.maySave) {
        form->addRow(QString(), m_save);
        const auto showNote = [this, note] {
            note->setText(m_save->isChecked()
                              ? tr("It is kept in the password store of the desktop, and nowhere else.")
                              : tr("It is remembered until the program ends, and never stored."));
        };
        connect(m_save, &QCheckBox::toggled, this, showNote);
        showNote();
    } else {
        m_save->setParent(this);
        m_save->hide();
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    const auto enable = [this, buttons] {
        buttons->button(QDialogButtonBox::Ok)->setEnabled(!m_password->text().isEmpty());
    };
    connect(m_password, &QLineEdit::textChanged, this, enable);
    enable();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(sentence);
    layout->addWidget(name);
    layout->addLayout(form);
    layout->addWidget(note);
    layout->addWidget(buttons);
    setScaledMinimumWidth(this, 420);
    (setup.asksUser && setup.user.isEmpty() ? m_user : m_password)->setFocus();
}

QString PasswordDialog::user() const
{
    return m_user->text().trimmed();
}

bool PasswordDialog::saves() const
{
    return m_save->isChecked();
}

QString PasswordDialog::password() const
{
    return m_password->text();
}

} // namespace chrono_compare
