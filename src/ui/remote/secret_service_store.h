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

#include "remote/credentials.h"

#include <QDBusConnection>

// --- Version ------------------------------------------------------------
// secret_service_store.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare {

// The password store of the desktop, through D-Bus: org.freedesktop.secrets, which KWallet, GNOME Keyring and others
// offer, or KWallet's own where only that is there.
class SecretServiceStore : public remote::credentials::SecretStore
{
public:
    explicit SecretServiceStore(const QDBusConnection& bus = QDBusConnection::sessionBus());

    std::optional<QString> read(const QString& key, const places::StopRequested& stop) override;
    bool write(const QString& key, const QString& label, const QString& secret,
               const places::StopRequested& stop) override;
    void remove(const QString& key, const places::StopRequested& stop) override;

private:
    QDBusConnection m_bus;
};

} // namespace chrono_compare
