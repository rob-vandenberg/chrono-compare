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

#include "tablecompare/table_view_options.h"

#include <QSettings>

// --- Version ------------------------------------------------------------
// table_view_options.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

const QString showKey = QStringLiteral("table-compare/show");
const QStringList showNames{QStringLiteral("all"), QStringLiteral("differences"), QStringLiteral("same"),
                            QStringLiteral("none")};
const QString unimportantKey = QStringLiteral("table-compare/ignore-unimportant");
const QString columnsKey = QStringLiteral("table-compare/hide-same-columns");

struct Switch
{
    const char* key;
    bool TableViewOptions::* value;
};

constexpr std::array<Switch, 6> switches{{
    {"table-compare/visible-whitespace", &TableViewOptions::visibleWhitespace},
    {"table-compare/row-numbers", &TableViewOptions::rowNumbers},
    {"table-compare/over-under", &TableViewOptions::overUnder},
    {"table-compare/thumbnail", &TableViewOptions::thumbnail},
    {"table-compare/text-details", &TableViewOptions::details},
    {"table-compare/file-info", &TableViewOptions::fileInfo},
}};

} // namespace

TableViewOptions TableViewOptions::load(const QSettings& settings)
{
    TableViewOptions options;
    for (const Switch& item : switches) {
        options.*item.value = settings.value(QLatin1String(item.key), options.*item.value).toBool();
    }
    const qsizetype show = showNames.indexOf(settings.value(showKey).toString());
    options.filter.show = show < 0 ? options.filter.show : static_cast<TableDisplay::Show>(show);
    options.filter.ignoreUnimportant = settings.value(unimportantKey, false).toBool();
    options.filter.hideSameColumns = settings.value(columnsKey, false).toBool();
    return options;
}

void TableViewOptions::save(QSettings& settings) const
{
    for (const Switch& item : switches) {
        settings.setValue(QLatin1String(item.key), this->*item.value);
    }
    settings.setValue(showKey, showNames.at(int(filter.show)));
    settings.setValue(unimportantKey, filter.ignoreUnimportant);
    settings.setValue(columnsKey, filter.hideSameColumns);
}

} // namespace chrono_compare
