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

#include "remote/credentials.h"

#include <QHash>
#include <QSet>

#include <mutex>
#include <utility>

// --- Version ------------------------------------------------------------
// credentials.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote::credentials {

namespace {

struct Kept
{
    std::mutex mutex; // of what is below
    std::mutex asking; // one question at a time
    QHash<QString, Answer> known;
    QSet<QString> refused;
    Asker asker;
    std::shared_ptr<SecretStore> store;
};

Kept& kept()
{
    static Kept all;
    return all;
}

} // namespace

void setStore(std::shared_ptr<SecretStore> store)
{
    const std::lock_guard lock(kept().mutex);
    kept().store = std::move(store);
}

std::shared_ptr<SecretStore> store()
{
    const std::lock_guard lock(kept().mutex);
    return kept().store;
}

void setAsker(Asker asker)
{
    const std::lock_guard lock(kept().mutex);
    kept().asker = std::move(asker);
}

std::optional<Answer> password(Question question, bool isStored, const std::optional<QString>& tried,
                               const places::StopRequested& stop)
{
    Kept& all = kept();
    const std::lock_guard oneAtATime(all.asking);
    Asker asker;
    std::shared_ptr<SecretStore> secrets;
    {
        const std::lock_guard lock(all.mutex);
        const auto known = all.known.constFind(question.key);
        // Another thread may have asked meanwhile.
        if (known != all.known.cend() && known->password != tried) {
            return *known;
        }
        if (all.refused.contains(question.key)) {
            return std::nullopt;
        }
        asker = all.asker;
        secrets = all.store;
    }
    if (isStored && secrets && !tried) {
        if (const std::optional<QString> secret = secrets->read(question.key, stop)) {
            const std::lock_guard lock(all.mutex);
            return *all.known.insert(question.key, Answer{question.user, *secret, true});
        }
    }
    if (!asker) {
        return std::nullopt;
    }
    question.lastWasWrong = tried.has_value();
    question.maySave = question.maySave && secrets;
    const std::optional<Answer> answer = asker(question, stop);
    if (answer && answer->save && question.maySave) {
        secrets->write(question.key, question.key, answer->password, stop);
    }
    const std::lock_guard lock(all.mutex);
    if (answer) {
        all.known.insert(question.key, *answer);
    } else if (!stop || !stop()) {
        all.refused.insert(question.key);
    }
    return answer;
}

void remember(const QString& key, const QString& user, const QString& password)
{
    const std::lock_guard lock(kept().mutex);
    kept().known.insert(key, Answer{user, password, false});
    kept().refused.remove(key);
}

std::optional<Answer> remembered(const QString& key)
{
    const std::lock_guard lock(kept().mutex);
    const auto known = kept().known.constFind(key);
    return known == kept().known.cend() ? std::nullopt : std::optional(*known);
}

void forget(const QString& key)
{
    std::shared_ptr<SecretStore> secrets;
    {
        const std::lock_guard lock(kept().mutex);
        kept().known.remove(key);
        secrets = kept().store;
    }
    if (secrets) {
        secrets->remove(key, {});
    }
}

void move(const QList<std::pair<QString, QString>>& keys, const places::StopRequested& stop)
{
    // All are read first, so that two profiles can also have changed their names with each other.
    const std::shared_ptr<SecretStore> desktop = store();
    QList<std::optional<Answer>> known;
    QList<std::optional<QString>> stored;
    QSet<QString> taken;
    for (const auto& [from, to] : keys) {
        known.append(remembered(from));
        stored.append(desktop ? desktop->read(from, stop) : std::nullopt);
        taken.insert(to);
    }
    for (qsizetype i = 0; i < keys.size(); ++i) {
        const auto& [from, to] = keys.at(i);
        const bool isKept = !stored.at(i) || desktop->write(to, to, *stored.at(i), stop);
        if (known.at(i)) {
            remember(to, known.at(i)->user, known.at(i)->password);
        }
        if (isKept && !taken.contains(from)) {
            forget(from);
        }
    }
}

void forgetRefusals()
{
    const std::lock_guard lock(kept().mutex);
    kept().refused.clear();
}

} // namespace chrono_compare::remote::credentials
