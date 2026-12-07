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
#include "sessions/shared_json_file.h"

#include <QObject>
#include <QPointer>

// --- Version ------------------------------------------------------------
// remote_services.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

class QWidget;

namespace chrono_compare {

class ProfilesDialog;
class WindowManager;

// What remote services need of the whole program: the profiles and where they are kept, the questions of the
// connections, the password store, and the Profiles command.
class RemoteServices : public QObject
{
    Q_OBJECT

public:
    RemoteServices(WindowManager& windows, const QString& settingsFolder, QObject* parent = nullptr);
    ~RemoteServices() override;

    // Whether the profiles have been read.
    bool isLoaded() const { return m_isLoaded; }

    void showProfiles(QWidget* parent);

signals:
    void loaded();
    void problemChanged(const QString& problem);

private:
    void takeContents(const QJsonObject& contents);
    void saveProfiles(const remote::ProfileSet& before, const remote::ProfileSet& set);
    void installQuestions();

    SharedJsonFile m_file;
    bool m_isLoaded = false;
    QPointer<ProfilesDialog> m_dialog;
};

} // namespace chrono_compare
