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

#include <QObject>
#include <QString>

// --- Version ------------------------------------------------------------
// session_commands.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

class SessionView;
class WindowManager;

// Save Session, Save Session As, Session Settings, Locked and Clear Session,
// and the question whether a changed session is saved before it closes.
class SessionCommands : public QObject
{
    Q_OBJECT

public:
    explicit SessionCommands(WindowManager& windows, QObject* parent = nullptr);

    // Under its name; asks for one when it has none. False: not saved.
    bool save(SessionView& view);
    bool saveAs(SessionView& view);
    // What saveAs() does once it knows where.
    void saveIn(SessionView& view, const QString& folderId, const QString& name, const QString& existingId);

private:
    // The view's session is one of the person's own that has a name.
    bool isSaved(const SessionView& view) const;
    bool isLocked(const SessionView& view) const;
    bool mayClose(SessionView& view);
    void showSettings(SessionView& view);
    void updateNames();

    WindowManager& m_windows;
};

} // namespace chrono_compare
