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

#include "formats/file_format_json.h"

#include <QJsonArray>

#include <algorithm>
#include <array>
#include <utility>

// --- Version ------------------------------------------------------------
// file_format_json.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Spreadsheets
// v0.2.27: Tables of HTML pages
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

template <typename Enum, std::size_t Count>
using Names = std::array<std::pair<Enum, const char*>, Count>;

constexpr Names<FileFormatKind, 6> kindNames{{{FileFormatKind::Text, "text"},
                                              {FileFormatKind::Table, "table"},
                                              {FileFormatKind::Hex, "hex"},
                                              {FileFormatKind::Picture, "picture"},
                                              {FileFormatKind::Media, "media"},
                                              {FileFormatKind::External, "external"}}};
constexpr Names<GrammarItemKind, 5> itemNames{{{GrammarItemKind::Basic, "basic"},
                                               {GrammarItemKind::Delimited, "delimited"},
                                               {GrammarItemKind::List, "list"},
                                               {GrammarItemKind::Columns, "columns"},
                                               {GrammarItemKind::Lines, "lines"}}};
constexpr Names<FormatConversion::Method, 2> methodNames{
    {{FormatConversion::Method::None, "none"}, {FormatConversion::Method::ExternalProgram, "external"}}};
constexpr Names<TableFormatSettings::Type, 4> tableTypeNames{{{TableFormatSettings::Type::Delimited, "delimited"},
                                                           {TableFormatSettings::Type::Fixed, "fixed"},
                                                           {TableFormatSettings::Type::Html, "html"},
                                                           {TableFormatSettings::Type::Spreadsheet, "spreadsheet"}}};
constexpr Names<TableFormatSettings::FirstLine, 3> firstLineNames{
    {{TableFormatSettings::FirstLine::Detect, "detect"},
     {TableFormatSettings::FirstLine::Data, "data"},
     {TableFormatSettings::FirstLine::ColumnNames, "columnNames"}}};
constexpr Names<TableFormatSettings::DateOrder, 3> dateOrderNames{
    {{TableFormatSettings::DateOrder::MonthDayYear, "monthDayYear"},
     {TableFormatSettings::DateOrder::DayMonthYear, "dayMonthYear"},
     {TableFormatSettings::DateOrder::YearMonthDay, "yearMonthDay"}}};

template <typename Enum, std::size_t Count>
QString nameOf(const Names<Enum, Count>& names, Enum value)
{
    for (const auto& [candidate, name] : names) {
        if (candidate == value) {
            return QString::fromLatin1(name);
        }
    }
    return {};
}

template <typename Enum, std::size_t Count>
void read(const QJsonObject& object, const char* key, const Names<Enum, Count>& names, Enum& value)
{
    const QString text = object[QLatin1String(key)].toString();
    for (const auto& [candidate, name] : names) {
        if (text == QLatin1String(name)) {
            value = candidate;
        }
    }
}

void read(const QJsonObject& object, const char* key, QString& value)
{
    value = object[QLatin1String(key)].toString(value);
}

void read(const QJsonObject& object, const char* key, bool& value)
{
    value = object[QLatin1String(key)].toBool(value);
}

void read(const QJsonObject& object, const char* key, int& value, int least, int most)
{
    value = std::clamp(object[QLatin1String(key)].toInt(value), least, most);
}

QJsonObject itemToJson(const GrammarItem& item)
{
    QJsonObject object{{QStringLiteral("element"), item.element},
                       {QStringLiteral("kind"), nameOf(itemNames, item.kind)},
                       {QStringLiteral("matchCase"), item.matchCase},
                       {QStringLiteral("regularExpression"), item.regularExpression},
                       {QStringLiteral("caseSensitive"), item.caseSensitive}};
    switch (item.kind) {
    case GrammarItemKind::Delimited:
        object[QStringLiteral("end")] = item.endText;
        object[QStringLiteral("stopAtEndOfLine")] = item.stopAtEndOfLine;
        object[QStringLiteral("escape")] = item.escapeCharacter;
        [[fallthrough]];
    case GrammarItemKind::Basic:
        object[QStringLiteral("text")] = item.text;
        break;
    case GrammarItemKind::List:
        object[QStringLiteral("tokens")] = QJsonArray::fromStringList(item.tokens);
        break;
    case GrammarItemKind::Columns:
        object[QStringLiteral("firstColumn")] = item.firstColumn;
        object[QStringLiteral("lastColumn")] = item.lastColumn;
        object[QStringLiteral("toEndOfLine")] = item.toEndOfLine;
        break;
    case GrammarItemKind::Lines:
        object[QStringLiteral("text")] = item.text;
        object[QStringLiteral("lineCount")] = item.lineCount;
        object[QStringLiteral("orFirstLine")] = item.orFirstLine;
        break;
    }
    return object;
}

GrammarItem itemFromJson(const QJsonObject& object)
{
    constexpr int mostColumns = 1'000'000'000;
    GrammarItem item;
    read(object, "element", item.element);
    read(object, "kind", itemNames, item.kind);
    read(object, "text", item.text);
    read(object, "end", item.endText);
    read(object, "stopAtEndOfLine", item.stopAtEndOfLine);
    read(object, "escape", item.escapeCharacter);
    item.escapeCharacter.truncate(1);
    const QJsonArray tokens = object[QStringLiteral("tokens")].toArray();
    for (const QJsonValue& token : tokens) {
        if (token.isString()) {
            item.tokens.append(token.toString());
        }
    }
    read(object, "firstColumn", item.firstColumn, 1, mostColumns);
    read(object, "lastColumn", item.lastColumn, 1, mostColumns);
    read(object, "toEndOfLine", item.toEndOfLine);
    read(object, "lineCount", item.lineCount, 1, mostColumns);
    read(object, "orFirstLine", item.orFirstLine);
    read(object, "matchCase", item.matchCase);
    read(object, "regularExpression", item.regularExpression);
    read(object, "caseSensitive", item.caseSensitive);
    return item;
}

QJsonObject textToJson(const TextFormatSettings& text)
{
    QJsonArray grammar;
    for (const GrammarItem& item : text.grammar) {
        grammar.append(itemToJson(item));
    }
    QJsonArray weights;
    for (const FormatLineWeight& weight : text.lineWeights) {
        weights.append(QJsonObject{{QStringLiteral("text"), weight.text},
                                   {QStringLiteral("regularExpression"), weight.regularExpression},
                                   {QStringLiteral("matchCase"), weight.matchCase},
                                   {QStringLiteral("priority"), weight.priority}});
    }
    return {{QStringLiteral("charactersPerLineLimit"), text.charactersPerLineLimit},
            {QStringLiteral("trimTrailingWhitespace"), text.trimTrailingWhitespace},
            {QStringLiteral("leadingSpacesToTabs"), text.leadingSpacesToTabs},
            {QStringLiteral("grammar"), grammar},
            {QStringLiteral("lineWeights"), weights},
            {QStringLiteral("insertSpaces"), text.insertSpaces},
            {QStringLiteral("tabStop"), text.tabStop},
            {QStringLiteral("linesAreIndependent"), text.linesAreIndependent},
            {QStringLiteral("columnBasedData"), text.columnBasedData}};
}

TextFormatSettings textFromJson(const QJsonObject& object)
{
    TextFormatSettings text;
    read(object, "charactersPerLineLimit", text.charactersPerLineLimit, 0, 1'000'000'000);
    read(object, "trimTrailingWhitespace", text.trimTrailingWhitespace);
    read(object, "leadingSpacesToTabs", text.leadingSpacesToTabs);
    const QJsonArray grammar = object[QStringLiteral("grammar")].toArray();
    for (const QJsonValue& item : grammar) {
        text.grammar.append(itemFromJson(item.toObject()));
    }
    const QJsonArray weights = object[QStringLiteral("lineWeights")].toArray();
    for (const QJsonValue& value : weights) {
        FormatLineWeight weight;
        const QJsonObject source = value.toObject();
        read(source, "text", weight.text);
        read(source, "regularExpression", weight.regularExpression);
        read(source, "matchCase", weight.matchCase);
        read(source, "priority", weight.priority, 1, 100);
        text.lineWeights.append(weight);
    }
    read(object, "insertSpaces", text.insertSpaces);
    read(object, "tabStop", text.tabStop, 1, 99);
    read(object, "linesAreIndependent", text.linesAreIndependent);
    read(object, "columnBasedData", text.columnBasedData);
    return text;
}

QJsonObject tableToJson(const TableFormatSettings& table)
{
    return {{QStringLiteral("detectType"), table.detectType},
            {QStringLiteral("type"), nameOf(tableTypeNames, table.type)},
            {QStringLiteral("delimiters"), table.delimiters},
            {QStringLiteral("textQualifier"), table.textQualifier},
            {QStringLiteral("consecutiveDelimitersAsOne"), table.consecutiveDelimitersAsOne},
            {QStringLiteral("surroundingWhitespaceIsDelimiter"), table.surroundingWhitespaceIsDelimiter},
            {QStringLiteral("columnWidths"), table.columnWidths},
            {QStringLiteral("firstLine"), nameOf(firstLineNames, table.firstLine)},
            {QStringLiteral("useSystemRegion"), table.useSystemRegion},
            {QStringLiteral("decimalSeparator"), table.decimalSeparator},
            {QStringLiteral("thousandsSeparator"), table.thousandsSeparator},
            {QStringLiteral("dateOrder"), nameOf(dateOrderNames, table.dateOrder)},
            {QStringLiteral("dateSeparator"), table.dateSeparator}};
}

TableFormatSettings tableFromJson(const QJsonObject& object)
{
    TableFormatSettings table;
    read(object, "detectType", table.detectType);
    read(object, "type", tableTypeNames, table.type);
    read(object, "delimiters", table.delimiters);
    read(object, "textQualifier", table.textQualifier);
    read(object, "consecutiveDelimitersAsOne", table.consecutiveDelimitersAsOne);
    read(object, "surroundingWhitespaceIsDelimiter", table.surroundingWhitespaceIsDelimiter);
    read(object, "columnWidths", table.columnWidths);
    read(object, "firstLine", firstLineNames, table.firstLine);
    read(object, "useSystemRegion", table.useSystemRegion);
    read(object, "decimalSeparator", table.decimalSeparator);
    read(object, "thousandsSeparator", table.thousandsSeparator);
    read(object, "dateOrder", dateOrderNames, table.dateOrder);
    read(object, "dateSeparator", table.dateSeparator);
    return table;
}

} // namespace

QJsonObject fileFormatToJson(const FileFormat& format)
{
    QJsonObject object{
        {QStringLiteral("id"), format.id},
        {QStringLiteral("name"), format.name},
        {QStringLiteral("kind"), nameOf(kindNames, format.kind)},
        {QStringLiteral("mask"), format.mask},
        {QStringLiteral("description"), format.description},
        {QStringLiteral("enabled"), format.enabled},
        {QStringLiteral("isFallback"), format.isFallback},
        {QStringLiteral("conversion"),
         QJsonObject{{QStringLiteral("method"), nameOf(methodNames, format.conversion.method)},
                     {QStringLiteral("loading"), format.conversion.loading},
                     {QStringLiteral("disableEditing"), format.conversion.disableEditing},
                     {QStringLiteral("saving"), format.conversion.saving}}},
        {QStringLiteral("encoding"), format.encoding.encoding},
        {QStringLiteral("controlZIsEndOfFile"), format.encoding.controlZIsEndOfFile}};
    switch (format.kind) {
    case FileFormatKind::Text:
        object[QStringLiteral("text")] = textToJson(format.text);
        break;
    case FileFormatKind::Table:
        object[QStringLiteral("table")] = tableToJson(format.table);
        break;
    case FileFormatKind::External:
        object[QStringLiteral("external")]
            = QJsonObject{{QStringLiteral("quickCompare"), format.external.quickCompare},
                          {QStringLiteral("compareView"), format.external.compareView},
                          {QStringLiteral("quickMerge"), format.external.quickMerge},
                          {QStringLiteral("mergeView"), format.external.mergeView}};
        break;
    case FileFormatKind::Hex:
    case FileFormatKind::Picture:
    case FileFormatKind::Media:
        break;
    }
    return object;
}

FileFormat fileFormatFromJson(const QJsonObject& object)
{
    FileFormat format;
    read(object, "id", format.id);
    read(object, "name", format.name);
    read(object, "kind", kindNames, format.kind);
    read(object, "mask", format.mask);
    read(object, "description", format.description);
    read(object, "enabled", format.enabled);
    read(object, "isFallback", format.isFallback);
    const QJsonObject conversion = object[QStringLiteral("conversion")].toObject();
    read(conversion, "method", methodNames, format.conversion.method);
    read(conversion, "loading", format.conversion.loading);
    read(conversion, "disableEditing", format.conversion.disableEditing);
    read(conversion, "saving", format.conversion.saving);
    read(object, "encoding", format.encoding.encoding);
    read(object, "controlZIsEndOfFile", format.encoding.controlZIsEndOfFile);
    format.text = textFromJson(object[QStringLiteral("text")].toObject());
    format.table = tableFromJson(object[QStringLiteral("table")].toObject());
    const QJsonObject external = object[QStringLiteral("external")].toObject();
    read(external, "quickCompare", format.external.quickCompare);
    read(external, "compareView", format.external.compareView);
    read(external, "quickMerge", format.external.quickMerge);
    read(external, "mergeView", format.external.mergeView);
    return format;
}

} // namespace chrono_compare
