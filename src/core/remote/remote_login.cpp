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

#include "remote/remote_login.h"

#include "remote/remote_address.h"

#include <QRandomGenerator>

// --- Version ------------------------------------------------------------
// remote_login.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr int mostAttempts = 5;

bool isRefused(const FileError& error)
{
    return error.kind == FileErrorKind::PermissionDenied;
}

} // namespace

FileError logIn(const ClientSetup& setup, const StopRequested& stop, bool needsUser,
                const std::function<FileError(const QString& user, const QString& password)>& attempt)
{
    const QString& user = setup.profile.user;
    credentials::Question question;
    question.key = setup.container;
    question.user = user;
    question.asksUser = user.isEmpty();
    question.maySave = setup.profile.savePassword && !user.isEmpty();
    if (user.isEmpty() && !needsUser && !credentials::remembered(question.key)) {
        const FileError error = attempt({}, {});
        if (!isRefused(error)) {
            return error;
        }
    }
    std::optional<QString> tried;
    for (int count = 0; count < mostAttempts; ++count) {
        const std::optional<credentials::Answer> answer
            = credentials::password(question, setup.profile.savePassword, tried, stop);
        if (!answer) {
            return shouldStop(stop) ? cancelled()
                                    : remoteError(tried ? RemoteText::loginRefused() : RemoteText::loginNotGiven());
        }
        const FileError error = attempt(user.isEmpty() ? answer->user : user, answer->password);
        if (!isRefused(error)) {
            return error;
        }
        tried = answer->password;
        question.maySave = setup.profile.savePassword && !user.isEmpty();
    }
    return remoteError(RemoteText::loginRefused());
}

std::optional<QString> proxyPassword(const ClientSetup& setup, const StopRequested& stop)
{
    if (setup.profile.proxyUser.isEmpty()) {
        return std::nullopt;
    }
    credentials::Question question;
    question.user = setup.profile.proxyUser;
    question.key = QStringLiteral("proxy://%1@%2:%3")
                       .arg(setup.profile.proxyUser, setup.profile.proxyHost)
                       .arg(setup.profile.proxyPort);
    const std::optional<credentials::Answer> answer = credentials::password(question, true, std::nullopt, stop);
    return answer ? std::optional(answer->password) : std::nullopt;
}

QString temporaryEnding()
{
    return QStringLiteral(".chrono-part");
}

QString temporaryNameBeside(const QString& path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/')) + 1;
    const QString random = QString::number(QRandomGenerator::system()->generate64(), 36);
    return path.first(slash) + QLatin1Char('.') + random + QLatin1Char('.') + path.mid(slash) + temporaryEnding();
}

} // namespace chrono_compare::remote
