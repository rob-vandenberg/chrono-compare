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

#include "textcompare/text_view_state.h"

#include "textcompare/text_compare_command_ids.h"

#include <QHash>
#include <QSettings>

#include <array>

// --- Version ------------------------------------------------------------
// text_view_state.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Shared with the other views of text
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

const QString group = QStringLiteral("text-compare/");
const QString showKey = QStringLiteral("text-compare/show");
const QString historyKey = QStringLiteral("file-views/path-history");
constexpr int longestHistory = 20;
const QStringList showNames{QStringLiteral("all"), QStringLiteral("differences"), QStringLiteral("same"),
                            QStringLiteral("none")};

struct Switch
{
    const char* key;
    bool TextViewState::* value;
};

constexpr std::array<Switch, 14> switches{{
    {"context", &TextViewState::context},
    {"ignore-unimportant", &TextViewState::ignoreUnimportant},
    {"visible-whitespace", &TextViewState::visibleWhitespace},
    {"line-numbers", &TextViewState::lineNumbers},
    {"syntax-highlighting", &TextViewState::syntaxHighlighting},
    {"word-wrap", &TextViewState::wordWrap},
    {"over-under", &TextViewState::overUnder},
    {"thumbnail", &TextViewState::thumbnail},
    {"text-details", &TextViewState::textDetails},
    {"hex-details", &TextViewState::hexDetails},
    {"alignment-details", &TextViewState::alignmentDetails},
    {"ruler", &TextViewState::ruler},
    {"file-info", &TextViewState::fileInfo},
    {"full-edit", &TextViewState::fullEdit},
}};

} // namespace

TextViewState TextViewState::load(const QSettings& settings)
{
    TextViewState state;
    for (const Switch& item : switches) {
        state.*item.value = settings.value(group + QLatin1String(item.key), state.*item.value).toBool();
    }
    const qsizetype show = showNames.indexOf(settings.value(showKey).toString());
    state.show = show < 0 ? state.show : static_cast<ComparisonRowFilter::Show>(show);
    return state;
}

void TextViewState::save(QSettings& settings) const
{
    for (const Switch& item : switches) {
        settings.setValue(group + QLatin1String(item.key), this->*item.value);
    }
    settings.setValue(showKey, showNames.at(int(show)));
}

std::optional<bool TextViewState::*> viewSwitchOf(const QString& commandId)
{
    namespace ids = text_command_ids;
    static const QHash<QString, bool TextViewState::*> byId{
        {ids::visibleWhitespace, &TextViewState::visibleWhitespace},
        {ids::lineNumbers, &TextViewState::lineNumbers},
        {ids::syntaxHighlighting, &TextViewState::syntaxHighlighting},
        {ids::wordWrap, &TextViewState::wordWrap},
        {ids::thumbnail, &TextViewState::thumbnail},
        {ids::textDetails, &TextViewState::textDetails},
        {ids::hexDetails, &TextViewState::hexDetails},
        {ids::alignmentDetails, &TextViewState::alignmentDetails},
        {ids::ruler, &TextViewState::ruler},
        {ids::fileInfo, &TextViewState::fileInfo},
    };
    const auto found = byId.constFind(commandId);
    return found == byId.constEnd() ? std::nullopt : std::optional(*found);
}

QStringList loadFileHistory(const QSettings& settings)
{
    return settings.value(historyKey).toStringList();
}

void addToFileHistory(QSettings& settings, const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    QStringList paths = loadFileHistory(settings);
    paths.removeAll(path);
    paths.prepend(path);
    settings.setValue(historyKey, paths.mid(0, longestHistory));
}

} // namespace chrono_compare
