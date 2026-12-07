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

#include <QJsonObject>
#include <QString>
#include <QStringList>

// --- Version ------------------------------------------------------------
// media_settings.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

// The rules of a Media Compare.
struct MediaSettings
{
    QString description{};
    QStringList unimportantFields{}; // keys; that of a kind stands for all of that kind

    bool operator==(const MediaSettings& other) const = default;

    bool isImportant(const QString& key) const;
    void setImportant(const QString& key, bool important);

    QJsonObject toJson() const;
    // What is missing or makes no sense is the default.
    static MediaSettings fromJson(const QJsonObject& object);
};

} // namespace chrono_compare
