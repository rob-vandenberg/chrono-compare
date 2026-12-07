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

#include "textcompare/text_session_settings.h"

// --- Version ------------------------------------------------------------
// text_session_settings.cpp 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

const std::array<QString, 2> sideKeys{QStringLiteral("left"), QStringLiteral("right")};
const QString formatKey = QStringLiteral("format");
const QString encodingKey = QStringLiteral("encoding");
const QString disableEditingKey = QStringLiteral("disable-editing");
const QString unimportantTextsKey = QStringLiteral("unimportant-texts");
const QString unimportantElementsKey = QStringLiteral("unimportant-elements");
const QString replacementsKey = QStringLiteral("replacements");
const QString textKey = QStringLiteral("text");
const QString replaceWithKey = QStringLiteral("replace-with");
const QString regularExpressionKey = QStringLiteral("regular-expression");
const QString matchCaseKey = QStringLiteral("match-case");
const QString wholeWordsKey = QStringLiteral("whole-words");
const QString sideKey = QStringLiteral("side");
const QString alignmentKey = QStringLiteral("alignment");
const QString neverAlignKey = QStringLiteral("never-align-differences");
const QString skewKey = QStringLiteral("skew-tolerance");
const QString closenessKey = QStringLiteral("closeness-matching");
const QStringList alignmentNames{QStringLiteral("unaligned"), QStringLiteral("standard"), QStringLiteral("myers"),
                                 QStringLiteral("patience")};
const QStringList replacementSideNames{QStringLiteral("left"), QStringLiteral("right"), QStringLiteral("either")};

// The switches of the importance, by their key.
struct Switch
{
    QString key;
    bool TextSessionSettings::* value;
};

const std::array<Switch, 8>& switches()
{
    static const std::array<Switch, 8> all{{
        {QStringLiteral("leading-whitespace"), &TextSessionSettings::leadingWhitespace},
        {QStringLiteral("embedded-whitespace"), &TextSessionSettings::embeddedWhitespace},
        {QStringLiteral("trailing-whitespace"), &TextSessionSettings::trailingWhitespace},
        {QStringLiteral("everything-else"), &TextSessionSettings::everythingElse},
        {QStringLiteral("character-case"), &TextSessionSettings::characterCase},
        {QStringLiteral("orphan-lines-always-important"), &TextSessionSettings::orphanLinesAlwaysImportant},
        {QStringLiteral("compare-line-endings"), &TextSessionSettings::compareLineEndings},
        {QStringLiteral("right-format-same-as-left"), &TextSessionSettings::rightFormatSameAsLeft},
    }};
    return all;
}

QVariantList storedTexts(const QList<UnimportantText>& texts)
{
    QVariantList list;
    for (const UnimportantText& text : texts) {
        list.append(QVariantMap{{textKey, text.text},
                                {regularExpressionKey, text.regularExpression},
                                {matchCaseKey, text.matchCase}});
    }
    return list;
}

QVariantList storedReplacements(const QList<TextReplacement>& replacements)
{
    QVariantList list;
    for (const TextReplacement& item : replacements) {
        list.append(QVariantMap{{textKey, item.find},
                                {replaceWithKey, item.replaceWith},
                                {matchCaseKey, item.matchCase},
                                {wholeWordsKey, item.wholeWords},
                                {regularExpressionKey, item.regularExpression},
                                {sideKey, replacementSideNames.at(int(item.side))}});
    }
    return list;
}

TextReplacement readReplacement(const QVariantMap& item)
{
    const qsizetype side = replacementSideNames.indexOf(item.value(sideKey).toString());
    TextReplacement replacement;
    replacement.find = item.value(textKey).toString();
    replacement.replaceWith = item.value(replaceWithKey).toString();
    replacement.matchCase = item.value(matchCaseKey).toBool();
    replacement.wholeWords = item.value(wholeWordsKey).toBool();
    replacement.regularExpression = item.value(regularExpressionKey).toBool();
    replacement.side = side < 0 ? replacement.side : static_cast<ReplacementSide>(side);
    return replacement;
}

} // namespace

TextSessionSettings TextSessionSettings::fromMap(const QVariantMap& map)
{
    TextSessionSettings settings;
    for (size_t side = 0; side < settings.sides.size(); ++side) {
        const QVariantMap stored = map.value(sideKeys[side]).toMap();
        settings.sides[side] = {stored.value(formatKey).toString(), stored.value(encodingKey).toString(),
                                stored.value(disableEditingKey).toBool()};
    }
    for (const Switch& item : switches()) {
        settings.*item.value = map.value(item.key, settings.*item.value).toBool();
    }
    const QVariantList texts = map.value(unimportantTextsKey).toList();
    for (const QVariant& entry : texts) {
        const QVariantMap item = entry.toMap();
        if (const QString text = item.value(textKey).toString(); !text.isEmpty()) {
            settings.unimportantTexts.append(
                {text, item.value(regularExpressionKey).toBool(), item.value(matchCaseKey).toBool()});
        }
    }
    const QStringList elements = map.value(unimportantElementsKey).toStringList();
    settings.unimportantElements = QSet<QString>(elements.begin(), elements.end());
    const qsizetype method = alignmentNames.indexOf(map.value(alignmentKey).toString());
    AlignmentSettings& alignment = settings.alignment;
    alignment.method = method < 0 ? alignment.method : static_cast<AlignmentMethod>(method);
    alignment.neverAlignDifferences = map.value(neverAlignKey, alignment.neverAlignDifferences).toBool();
    alignment.skewTolerance = std::max(1, map.value(skewKey, alignment.skewTolerance).toInt());
    alignment.closenessMatching = map.value(closenessKey, alignment.closenessMatching).toBool();
    const QVariantList replacements = map.value(replacementsKey).toList();
    for (const QVariant& entry : replacements) {
        if (const TextReplacement replacement = readReplacement(entry.toMap()); !replacement.find.isEmpty()) {
            settings.replacements.append(replacement);
        }
    }
    return settings;
}

void TextSessionSettings::store(QVariantMap& map) const
{
    for (size_t side = 0; side < sides.size(); ++side) {
        map.insert(sideKeys[side], QVariantMap{{formatKey, sides[side].formatId},
                                               {encodingKey, sides[side].encoding},
                                               {disableEditingKey, sides[side].disableEditing}});
    }
    for (const Switch& item : switches()) {
        map.insert(item.key, this->*item.value);
    }
    map.insert(unimportantTextsKey, storedTexts(unimportantTexts));
    QStringList elements(unimportantElements.begin(), unimportantElements.end());
    elements.sort();
    map.insert(unimportantElementsKey, elements);
    map.insert(alignmentKey, alignmentNames.at(int(alignment.method)));
    map.insert(neverAlignKey, alignment.neverAlignDifferences);
    map.insert(skewKey, alignment.skewTolerance);
    map.insert(closenessKey, alignment.closenessMatching);
    map.insert(replacementsKey, storedReplacements(replacements));
}

} // namespace chrono_compare
