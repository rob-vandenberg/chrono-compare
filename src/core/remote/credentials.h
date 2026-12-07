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

#include "places/place.h"

#include <QString>

#include <functional>
#include <QList>

#include <memory>
#include <optional>
#include <utility>

// --- Version ------------------------------------------------------------
// credentials.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

// The passwords, keys and tokens of remote services. They are kept in memory until the program ends, and beyond that
// only in the password store of the desktop, never in a file of ours, a log or a command line.
namespace chrono_compare::remote::credentials {

// The password store of the desktop. Called on worker threads; nothing: it holds none, or it cannot be reached.
class SecretStore
{
public:
    virtual ~SecretStore() = default;

    virtual std::optional<QString> read(const QString& key, const places::StopRequested& stop) = 0;
    virtual bool write(const QString& key, const QString& label, const QString& secret,
                       const places::StopRequested& stop) = 0;
    virtual void remove(const QString& key, const places::StopRequested& stop) = 0;
};
void setStore(std::shared_ptr<SecretStore> store);
std::shared_ptr<SecretStore> store();

struct Question
{
    QString key; // what it is kept under, such as ftp://user@host
    QString prompt; // what is asked, when it is not just a password
    QString user;
    bool asksUser = false; // the name is asked too
    bool maySave = true;
    bool lastWasWrong = false;
};

struct Answer
{
    QString user;
    QString password;
    bool save = false;
};

// Asks the person; nothing: they do not want to. Called on a worker thread, which waits for the answer.
using Asker = std::function<std::optional<Answer>(const Question&, const places::StopRequested&)>;
void setAsker(Asker asker);

// The password of a place: the one remembered, the one in the store when the profile says so, or the one the person
// gives. tried is the one that was refused before.
std::optional<Answer> password(Question question, bool isStored, const std::optional<QString>& tried,
                               const places::StopRequested& stop);

// For this run only.
void remember(const QString& key, const QString& user, const QString& password);
std::optional<Answer> remembered(const QString& key);
// Out of memory, and out of the store. Not on the thread of the windows.
void forget(const QString& key);
// What is kept under the first of each pair is kept under the second, in memory and in the store: a profile got another
// name. An old one goes only after the new one is kept. Not on the thread of the windows.
void move(const QList<std::pair<QString, QString>>& keys, const places::StopRequested& stop);

// What the person refused to answer is asked again.
void forgetRefusals();

} // namespace chrono_compare::remote::credentials
