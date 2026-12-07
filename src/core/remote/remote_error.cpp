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

#include "remote/remote_error.h"

#include <QCoreApplication>

#include <atomic>

// --- Version ------------------------------------------------------------
// remote_error.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

class Words
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::RemoteText)
};

std::atomic<bool> ending = false;
constexpr qsizetype longestWords = 300;
constexpr qsizetype longestName = 1024;

} // namespace

QString RemoteText::cannotFindServer(const QString& server)
{
    return Words::tr("The server \"%1\" cannot be found.").arg(server);
}

QString RemoteText::cannotConnect(const QString& server)
{
    return Words::tr("There is no connection to the server \"%1\".").arg(server);
}

QString RemoteText::noAnswer(const QString& server)
{
    return Words::tr("The server \"%1\" does not answer.").arg(server);
}

QString RemoteText::connectionLost()
{
    return Words::tr("The connection to the server was lost.");
}

QString RemoteText::loginRefused()
{
    return Words::tr("The server refuses the user name or the password.");
}

QString RemoteText::loginNotGiven()
{
    return Words::tr("The server asks for a password, and none was given.");
}

QString RemoteText::notTrusted()
{
    return Words::tr("The server is not trusted.");
}

QString RemoteText::noEncryption()
{
    return Words::tr("The server offers no encrypted connection that can be used.");
}

QString RemoteText::notWhole()
{
    return Words::tr("The file did not arrive whole; what was there before is kept.");
}

QString RemoteText::cannotSetTime()
{
    return Words::tr("The server does not let the time of a file be changed.");
}

QString RemoteText::cannotSetPermissions()
{
    return Words::tr("The server does not let permissions be changed.");
}

QString RemoteText::cannotMakeLinks()
{
    return Words::tr("Links cannot be made on this server.");
}

QString RemoteText::cannotChange()
{
    return Words::tr("This place can only be read.");
}

QString RemoteText::cannotRenameFolder()
{
    return Words::tr("A folder cannot be put in the place of another item.");
}

QString RemoteText::tooManyItems()
{
    return Words::tr("The folder holds more items than can be shown.");
}

QString RemoteText::unreadableAnswer()
{
    return Words::tr("The answer of the server cannot be understood.");
}

QString RemoteText::keptUnder(const QString& name)
{
    return Words::tr("It could not be given its name; it is whole under the name \"%1\".").arg(name);
}

QString RemoteText::serverSaid(const QString& words)
{
    return Words::tr("The server reports: %1").arg(words);
}

FileError remoteError(const QString& reason)
{
    return places::placeError({}, reason);
}

FileError cancelled()
{
    return makeFileError(FileErrorKind::Cancelled, {});
}

void setEnding(bool isEnding)
{
    ending = isEnding;
}

bool shouldStop(const places::StopRequested& stop)
{
    return ending || (stop && stop());
}

QString plainWords(const QByteArray& said)
{
    QString words = QString::fromUtf8(said.left(longestWords * 4)).simplified();
    words.removeIf([](QChar character) { return character.category() == QChar::Other_Control; });
    return words.left(longestWords);
}

bool isSafeName(const QString& name)
{
    return !name.isEmpty() && name.size() <= longestName && name != QLatin1String(".") && name != QLatin1String("..")
        && !name.contains(QLatin1Char('/')) && !name.contains(QChar::Null);
}

} // namespace chrono_compare::remote
