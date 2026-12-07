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

// --- Version ------------------------------------------------------------
// trust.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

// Which certificates and SSH host keys the person trusts, beyond the certificates the system knows. They are kept in
// the settings folder, by server and port.
namespace chrono_compare::remote::trust {

enum class Kind { Certificate, HostKey };

struct Question
{
    Kind kind = Kind::Certificate;
    QString server; // host:port
    QString fingerprint; // SHA-256
    QString knownFingerprint; // not empty: another one was trusted before
    QString type; // of a host key
    QString problem; // why a certificate is not trusted
    QString subject;
    QString issuer;
    QString valid; // from and until
};

enum class Answer { Refused, Once, Always };
// Asks the person. Called on a worker thread, which waits for the answer.
using Asker = std::function<Answer(const Question&, const places::StopRequested&)>;
void setAsker(Asker asker);

// The file they are kept in; without one, only until the program ends.
void setFile(const QString& path);

struct Known
{
    QString fingerprint; // empty: none is known
    QString type;
};
Known knownOf(Kind kind, const QString& server);

// Whether this one is trusted: known, or the person says so.
bool isTrusted(Question question, const places::StopRequested& stop);

void forgetRefusals();

} // namespace chrono_compare::remote::trust
