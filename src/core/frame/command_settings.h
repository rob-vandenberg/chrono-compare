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

#include "frame/command_registry.h"

#include <QObject>

#include <memory>

// --- Version ------------------------------------------------------------
// command_settings.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Several changes at once
// v0.0.5: Initial release

class QSettings;

namespace chrono_compare {

// What the person changed about the commands, per session type; whatever is
// not changed follows the command's own table. Only changes are stored.
class CommandSettings : public QObject
{
    Q_OBJECT

public:
    CommandSettings(const CommandRegistry& registry, std::unique_ptr<QSettings> settings, QObject* parent = nullptr);
    ~CommandSettings() override;

    bool isInMenu(SessionType type, const Command& command) const;
    void setInMenu(SessionType type, const Command& command, bool shown);
    bool isOnToolbar(SessionType type, const Command& command) const;
    void setOnToolbar(SessionType type, const Command& command, bool shown);

    QStringList shortcuts(SessionType type, const Command& command) const;
    void setShortcuts(SessionType type, const Command& command, const QStringList& shortcuts);
    void resetShortcuts(SessionType type, const Command& command);
    // The command that has the shortcut now, to warn before it is given away.
    const Command* commandWithShortcut(SessionType type, const QString& shortcut) const;
    // Gives the shortcut to the command and takes it from the one that has it.
    void reassignShortcut(SessionType type, const Command& command, const QString& shortcut);

    // The layout of the display filters; picking one drops the person's own changes to them.
    DisplayFilterMode displayFilterMode(SessionType type) const;
    void setDisplayFilterMode(SessionType type, DisplayFilterMode mode);
    // True when the person's own choice of buttons differs from the layout.
    bool hasCustomDisplayFilters(SessionType type) const;

    bool isToolbarVisible(SessionType type) const;
    void setToolbarVisible(SessionType type, bool visible);
    // Between these, changed() waits until the end and comes once.
    void beginChanges();
    void endChanges();

    bool hasLargeToolbarButtons() const;
    void setLargeToolbarButtons(bool large);

signals:
    void changed();

private:
    QString key(SessionType type, const Command& command, const char* what) const;
    bool defaultOnToolbar(SessionType type, const Command& command) const;
    void store(const QString& key, const QVariant& value, const QVariant& standard);

    void noteChanged();

    const CommandRegistry& m_registry;
    std::unique_ptr<QSettings> m_settings;
    bool m_changing = false;
    bool m_changedMeanwhile = false;
};

} // namespace chrono_compare
