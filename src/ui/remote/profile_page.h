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

#include <QWidget>

// --- Version ------------------------------------------------------------
// profile_page.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

class QCheckBox;
class QFormLayout;
class QLineEdit;

namespace chrono_compare {

// The settings of one profile, as far as its service has them.
class ProfilePage : public QWidget
{
    Q_OBJECT

public:
    using QWidget::QWidget;

    virtual void load(const remote::Profile& profile) = 0;
    virtual void store(remote::Profile& profile) const = 0;

    // What was typed; empty: what is known stays.
    virtual QString password() const { return {}; }
    virtual QString proxyPassword() const { return {}; }
};

// A field for a password or a key, which shows nothing of one that is kept.
QLineEdit* newSecretEdit(const QString& objectName);
// "Save password": in the password store of the desktop.
QCheckBox* newSaveBox();

ProfilePage* createFtpProfilePage(bool isDefault, QWidget* parent);
ProfilePage* createServiceProfilePage(remote::ServiceType type, QWidget* parent);

} // namespace chrono_compare
