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

#include "files/block_reader.h"

#include <QXmlStreamReader>

#include <functional>

struct archive;

// --- Version ------------------------------------------------------------
// spreadsheet_package.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

// Why a spreadsheet could not be read: thrown within its readers only, and caught where they are called.
struct SpreadsheetProblem
{
    FileError error;
};
[[noreturn]] void damagedSpreadsheet();
[[noreturn]] void tooLargeSpreadsheet();
[[noreturn]] void encryptedSpreadsheet();
[[noreturn]] void notASpreadsheet();

// The zip file a spreadsheet is. Every name is compared without its case, with "/" between folders.
class SpreadsheetPackage
{
public:
    // The bytes of one part, as they come out.
    class Part
    {
    public:
        const QString& name() const { return m_name; }
        QByteArray read(); // the next ones; empty at the end
        QByteArray readAll(qint64 most);

    private:
        friend class SpreadsheetPackage;
        Part(SpreadsheetPackage& package, archive* from, QString name)
            : m_package(package), m_from(from), m_name(std::move(name))
        {
        }
        SpreadsheetPackage& m_package;
        archive* m_from;
        QString m_name;
    };
    using Progress = std::function<void(qint64, qint64)>;

    SpreadsheetPackage(const BlockReader& file, std::stop_token stop, Progress progress);

    // Gives each part that is wanted, in the order they stand in. The progress runs from `from` to `to` in 100.
    void visit(const std::function<bool(const QString&)>& wanted, const std::function<void(Part&)>& give, int from = 0,
               int to = 0);
    void throwWhenStopped() const;

private:
    struct Source;

    const BlockReader& m_file;
    std::stop_token m_stop;
    Progress m_progress;
    qint64 m_unpacked = 0; // of all visits: what keeps a small file from becoming endless
    qint64 m_mostUnpacked;
};

// Reads the XML of a part piece by piece.
class SpreadsheetXml
{
public:
    explicit SpreadsheetXml(SpreadsheetPackage::Part& part);

    // The next token; false at the end.
    bool next();
    QXmlStreamReader::TokenType token() const { return m_xml.tokenType(); }
    bool isStart(QLatin1StringView name) const { return m_xml.isStartElement() && m_xml.name() == name; }
    bool isEnd(QLatin1StringView name) const { return m_xml.isEndElement() && m_xml.name() == name; }
    QStringView name() const { return m_xml.name(); }
    QStringView text() const { return m_xml.text(); }
    // Whatever namespace it is in, because there are two sets of them.
    QString attribute(QLatin1StringView name) const;
    // To the end of the element that has just started.
    void skipElement();
    int depth() const { return m_depth; }

private:
    SpreadsheetPackage::Part& m_part;
    QXmlStreamReader m_xml;
    int m_depth = 0;
};

} // namespace chrono_compare
