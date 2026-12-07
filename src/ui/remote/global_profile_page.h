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

#include <functional>

// --- Version ------------------------------------------------------------
// global_profile_page.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

class QLineEdit;

namespace chrono_compare {

class PathEdit;

// What all FTP profiles share: anonymous logins, keys, and the endings of text files.
class GlobalProfilePage : public QWidget
{
    Q_OBJECT

public:
    explicit GlobalProfilePage(QWidget* parent);

    void load(const remote::GlobalSettings& settings);
    void store(remote::GlobalSettings& settings) const;

private:
    void createKeys();
    void createCertificate();
    // Where a new file is to be, with its passphrase; made on a worker thread.
    void create(const QString& title, const QString& proposal, PathEdit* result, bool isKey);
    void askPassphrase(const QString& title, const std::function<void(const QString&)>& made);

    QLineEdit* m_email;
    PathEdit* m_key;
    PathEdit* m_certificate;
    QLineEdit* m_types;
};

} // namespace chrono_compare
