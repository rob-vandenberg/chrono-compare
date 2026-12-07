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

#include "formats/format_page.h"

// --- Version ------------------------------------------------------------
// format_table_pages.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Spreadsheets
// v0.2.27: Tables of HTML pages
// v0.0.6: Initial release

class QCheckBox;
class QComboBox;
class QLineEdit;
class QRadioButton;

namespace chrono_compare {

// How a table format cuts its lines into cells.
class FormatTableTypePage : public FormatPage
{
    Q_OBJECT

public:
    explicit FormatTableTypePage(QWidget* parent = nullptr);

    QString title() const override;
    void store(FileFormat& format) const override;

protected:
    void display(const FileFormat& format) override;

private:
    void updateEnabled();

    QCheckBox* m_detect;
    QRadioButton* m_delimited;
    QRadioButton* m_fixed;
    QRadioButton* m_html;
    QRadioButton* m_spreadsheet;
    QList<QCheckBox*> m_usualDelimiters; // in the order of their characters
    QLineEdit* m_otherDelimiters;
    QLineEdit* m_textQualifier;
    QCheckBox* m_consecutive;
    QCheckBox* m_whitespace;
    QLineEdit* m_columnWidths;
    QComboBox* m_firstLine;
    QWidget* m_delimitedOptions;
    QWidget* m_fixedOptions;
};

// How a table format reads numbers and dates.
class FormatTableRegionalPage : public FormatPage
{
    Q_OBJECT

public:
    explicit FormatTableRegionalPage(QWidget* parent = nullptr);

    QString title() const override;
    void store(FileFormat& format) const override;

protected:
    void display(const FileFormat& format) override;

private:
    QCheckBox* m_useSystem;
    QWidget* m_own;
    QLineEdit* m_decimal;
    QLineEdit* m_thousands;
    QComboBox* m_dateOrder;
    QLineEdit* m_dateSeparator;
};

} // namespace chrono_compare
