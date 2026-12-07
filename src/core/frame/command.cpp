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

#include "frame/command.h"

// --- Version ------------------------------------------------------------
// command.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

QString commandText(const char* text)
{
    return QCoreApplication::translate("Commands", text);
}

QString commandPlainCaption(const Command& command)
{
    QString text = commandText(command.caption);
    // "&&" is a real ampersand; a single one marks the letter.
    text.replace(QStringLiteral("&&"), QStringLiteral("\x01"));
    text.remove(QLatin1Char('&'));
    text.replace(QLatin1Char('\x01'), QLatin1Char('&'));
    return text;
}

QString commandToolbarCaption(const Command& command)
{
    return command.toolbarCaption[0] == '\0' ? commandPlainCaption(command) : commandText(command.toolbarCaption);
}

QList<SessionType> allTypesButHome()
{
    QList<SessionType> types = allSessionTypes();
    types.removeAll(SessionType::Home);
    return types;
}

} // namespace chrono_compare
