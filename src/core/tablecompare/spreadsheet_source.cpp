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

#include "tablecompare/spreadsheet_source.h"

#include "tablecompare/ods_tables.h"
#include "tablecompare/spreadsheet_package.h"
#include "tablecompare/table_detection.h"
#include "tablecompare/xls_tables.h"
#include "tablecompare/xlsx_tables.h"

#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// spreadsheet_source.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 largestRelations = 1024 * 1024;

enum class Container { None, Zip, Ole };

Container containerOf(const BlockReader& file)
{
    const FileResult<QByteArray> beginning = file.read(0, 8);
    if (!beginning.ok()) {
        return Container::None;
    }
    if (beginning.value->startsWith("PK\x03\x04")) {
        return Container::Zip;
    }
    return *beginning.value == QByteArray::fromHex("d0cf11e0a1b11ae1") ? Container::Ole : Container::None;
}

std::vector<TableSheet> tablesOfZip(SpreadsheetPackage& package, const TableValueReader& region)
{
    QByteArray relations;
    bool isOds = false;
    bool isEncrypted = false;
    package.visit(
        [&](const QString& name) {
            isOds = isOds || name == u"content.xml";
            isEncrypted = isEncrypted || name == u"encrypted-package";
            return name == u"_rels/.rels" || name == u"meta-inf/manifest.xml";
        },
        [&](SpreadsheetPackage::Part& part) {
            const bool isManifest = part.name() != u"_rels/.rels";
            const QByteArray bytes = part.readAll(largestRelations);
            isEncrypted = isEncrypted || (isManifest && bytes.contains("encryption-data"));
            relations = isManifest ? relations : bytes;
        });
    if (isEncrypted) {
        encryptedSpreadsheet();
    }
    if (!relations.isEmpty()) {
        const QString workbook = relatedPart(relations, QLatin1String("/officeDocument"), {});
        if (workbook.startsWith(QLatin1String("xl/")) && workbook.endsWith(QLatin1String(".xml"))) {
            return xlsxTables(package, workbook, region);
        }
    }
    if (!isOds) {
        notASpreadsheet();
    }
    return odsTables(package);
}

} // namespace

bool SpreadsheetSource::reads(const TableReadRequest& request) const
{
    if (request.format.conversion.method != FormatConversion::Method::None) {
        return false; // another program makes text of it
    }
    const FileResult<BlockReader> file = BlockReader::open(request.path);
    return file.ok() && containerOf(*file.value) != Container::None;
}

TableContent SpreadsheetSource::read(const TableReadRequest& request, std::stop_token stop,
                                     const std::function<void(qint64, qint64)>& progress) const
{
    TableContent content;
    content.canBeSaved = false;
    content.encoding.name.clear(); // a spreadsheet has none
    const FileResult<BlockReader> file = BlockReader::open(request.path, stop);
    if (!file.ok()) {
        content.error = file.error;
        return content;
    }
    content.exists = true;
    content.stamp = file.value->stamp();
    const TableValueReader region(request.format.table);
    try {
        if (containerOf(*file.value) == Container::Ole) {
            content.sheets = xlsTables(request.path, region, stop);
        } else {
            SpreadsheetPackage package(*file.value, stop, progress);
            content.sheets = tablesOfZip(package, region);
        }
    } catch (const SpreadsheetProblem& problem) {
        content.error = problem.error;
        content.error.path = request.path;
        content.sheets.clear();
    }
    for (TableSheet& sheet : content.sheets) {
        sheet.headerRows = firstRowHoldsNames(request.format.table, sheet, region) ? 1 : 0;
    }
    return content;
}

TextSaveResult SpreadsheetSource::save(const QString& path, const TableReadRequest&, const TableContent&,
                                       const TableSheets&, const TextSaveOptions&, std::stop_token) const
{
    TextSaveResult result;
    result.error = {FileErrorKind::Other, path,
                    QCoreApplication::translate("chrono_compare::SpreadsheetSource",
                                                "Spreadsheets cannot be written.")};
    return result;
}

} // namespace chrono_compare
