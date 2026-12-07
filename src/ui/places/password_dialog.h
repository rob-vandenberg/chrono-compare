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

#include <QDialog>

// --- Version ------------------------------------------------------------
// password_dialog.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Also for remote services, with a user name and the password store
// v0.2.31: Initial release

class QCheckBox;
class QLineEdit;

namespace chrono_compare {

// Asks for the password of an archive or a remote service.
class PasswordDialog : public QDialog
{
    Q_OBJECT

public:
    struct Setup
    {
        QString title;
        QString name; // what it is the password of
        QString user;
        bool asksUser = false;
        bool maySave = false; // in the password store of the desktop
        bool lastWasWrong = false;
    };

    PasswordDialog(const QString& archive, bool lastWasWrong, QWidget* parent);
    PasswordDialog(const Setup& setup, QWidget* parent);

    QString user() const;
    QString password() const;
    bool saves() const;

private:
    QLineEdit* m_user;
    QLineEdit* m_password;
    QCheckBox* m_save;
};

} // namespace chrono_compare
