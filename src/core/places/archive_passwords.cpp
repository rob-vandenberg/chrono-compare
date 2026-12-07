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


#include "places/archive_passwords.h"

#include <QHash>
#include <QSet>

#include <mutex>

// --- Version ------------------------------------------------------------
// archive_passwords.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places::passwords {

namespace {

struct Store
{
    std::mutex mutex; // of what is below
    std::mutex asking; // one question at a time
    QHash<QString, QString> known;
    QSet<QString> refused;
    Asker asker;
};

Store& store()
{
    static Store passwords;
    return passwords;
}

} // namespace

void setAsker(Asker asker)
{
    const std::lock_guard lock(store().mutex);
    store().asker = std::move(asker);
}

std::optional<QString> passwordOf(const QString& archive, const std::optional<QString>& tried,
                                  const StopRequested& stop)
{
    Store& all = store();
    const std::lock_guard oneAtATime(all.asking);
    Asker asker;
    {
        const std::lock_guard lock(all.mutex);
        // Another thread may have asked meanwhile.
        const auto known = all.known.constFind(archive);
        if (known != all.known.cend() && *known != tried) {
            return *known;
        }
        if (all.refused.contains(archive) || !all.asker) {
            return std::nullopt;
        }
        asker = all.asker;
    }
    const std::optional<QString> answer = asker(archive, tried.has_value(), stop);
    const std::lock_guard lock(all.mutex);
    if (answer) {
        all.known.insert(archive, *answer);
    } else if (!stop || !stop()) {
        all.refused.insert(archive);
    }
    return answer;
}

void forgetRefusals()
{
    const std::lock_guard lock(store().mutex);
    store().refused.clear();
}

} // namespace chrono_compare::places::passwords
