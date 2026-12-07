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

#include "remote/remote_profile.h"

#include <QDialog>
#include <QMap>

// --- Version ------------------------------------------------------------
// profiles_dialog.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

class QListWidget;
class QListWidgetItem;
class QStackedWidget;
class QToolButton;

namespace chrono_compare {

class GlobalProfilePage;
class ProfilePage;

// The Profiles dialog: all profiles on the left, the settings of one on the right.
class ProfilesDialog : public QDialog
{
    Q_OBJECT

public:
    ProfilesDialog(const remote::ProfileSet& profiles, QWidget* parent);

    // As it is now; after the dialog was accepted.
    const remote::ProfileSet& profiles() const { return m_set; }

    // A password that was typed: for this run, and for the password store when the profile says so.
    struct TypedSecret
    {
        QString key;
        QString user;
        QString secret;
        bool isKept = false;
    };
    QList<TypedSecret> typedSecrets() const;
    // The name a profile had when the dialog opened, by the one it has now.
    const QMap<QString, QString>& renamed() const { return m_renamed; }

    // Adds a profile and shows it.
    void addProfile(remote::ServiceType type);

    void accept() override;

private:
    void fillList();
    void showCurrent(QListWidgetItem* now, QListWidgetItem* before);
    void takeFromPage(int row);
    int rowOfProfile(int index) const { return index + firstProfileRow; }
    void nameEdited(QListWidgetItem* item);
    void copyCurrent();
    void removeCurrent();
    QString freeName(const QString& wanted) const;

    static constexpr int globalRow = 0;
    static constexpr int defaultRow = 1;
    static constexpr int firstProfileRow = 2;

    remote::ProfileSet m_set;
    QMap<QString, QString> m_passwords; // typed, by profile
    QMap<QString, QString> m_renamed;   // the name it had, by the one it has
    QMap<QString, QString> m_proxyPasswords;
    QListWidget* m_list;
    QStackedWidget* m_stack;
    GlobalProfilePage* m_global;
    ProfilePage* m_defaults;
    QList<ProfilePage*> m_pages; // by type
    QToolButton* m_copy;
    QToolButton* m_remove;
};

QIcon serviceIcon(remote::ServiceType type);
QString serviceName(remote::ServiceType type);

} // namespace chrono_compare
