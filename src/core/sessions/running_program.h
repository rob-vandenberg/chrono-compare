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

#include "files/file_descriptor.h"

#include <QHash>
#include <QObject>
#include <QStringList>

#include <memory>

// --- Version ------------------------------------------------------------
// running_program.h 0.0.19

// --- Version history ----------------------------------------------------
// v0.0.19: The folder of this login by itself
// v0.0.9: Initial release

class QSocketNotifier;

namespace chrono_compare {

// What a start of the program was given.
struct ProgramStart
{
    QStringList arguments{};      // without the program's own name
    QString folder{};             // where it was started
    QByteArray activationToken{}; // lets the running program bring its window to the front on Wayland
};

// Makes the program run once: a second start hands what it was given to the
// first one and ends. A socket in the person's own runtime folder; one for
// each display and settings folder.
class RunningProgram : public QObject
{
    Q_OBJECT

public:
    enum class Role {
        First,      // this start is the running program; started() tells of later ones
        HandedOver, // another one runs and has taken the start over
        Alone,      // neither could be had: this start runs by itself
    };

    explicit RunningProgram(const QString& socketPath, QObject* parent = nullptr);
    ~RunningProgram() override;

    // Waits a few seconds at most.
    Role begin(const ProgramStart& start);

    // The program's own folder of this login, made; empty when there is no safe place.
    static QString loginFolder();
    // Where the socket stands, its folder made; empty when there is no safe place.
    static QString standardSocketPath(const QString& settingsFolder);

signals:
    void started(const chrono_compare::ProgramStart& start);

private:
    struct Connection;

    bool listen();
    void acceptConnection();
    void readFrom(int descriptor);

    const QString m_socketPath;
    FileDescriptor m_listening;
    QSocketNotifier* m_notifier = nullptr;
    QHash<int, std::shared_ptr<Connection>> m_connections;
};

} // namespace chrono_compare
