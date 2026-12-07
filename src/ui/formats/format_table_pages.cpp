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

#include "formats/format_table_pages.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// format_table_pages.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Spreadsheets
// v0.2.27: Tables of HTML pages
// v0.1.23: Every size follows the scale
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

const QString usualDelimiters = QStringLiteral("\t,;| ");

} // namespace

FormatTableTypePage::FormatTableTypePage(QWidget* parent) : FormatPage(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_detect = new QCheckBox(tr("D&etect"));
    m_delimited = new QRadioButton(tr("&Delimited"));
    m_fixed = new QRadioButton(tr("&Fixed"));
    m_html = new QRadioButton(tr("&Tables of a web page"));
    m_spreadsheet = new QRadioButton(tr("&Spreadsheet"));

    m_delimitedOptions = new QWidget;
    auto* delimited = new QFormLayout(m_delimitedOptions);
    setScaledMargins(delimited, {20, 0, 0, 0});
    auto* boxes = new QHBoxLayout;
    for (const QString& name : {tr("Tab"), tr("Comma"), tr("Semicolon"), tr("Bar"), tr("Space")}) {
        auto* box = new QCheckBox(name);
        m_usualDelimiters.append(box);
        boxes->addWidget(box);
        connect(box, &QCheckBox::toggled, this, &FormatTableTypePage::notifyChanged);
    }
    boxes->addStretch();
    m_otherDelimiters = new QLineEdit;
    m_textQualifier = new QLineEdit;
    m_textQualifier->setMaxLength(1);
    m_consecutive = new QCheckBox(tr("Treat c&onsecutive delimiters as one"));
    m_whitespace = new QCheckBox(tr("Treat surrounding &whitespace as part of delimiter"));
    delimited->addRow(tr("Delimiters:"), boxes);
    delimited->addRow(tr("Other:"), m_otherDelimiters);
    delimited->addRow(tr("Text &qualifier:"), m_textQualifier);
    delimited->addRow(m_consecutive);
    delimited->addRow(m_whitespace);

    m_fixedOptions = new QWidget;
    auto* fixed = new QFormLayout(m_fixedOptions);
    setScaledMargins(fixed, {20, 0, 0, 0});
    m_columnWidths = new QLineEdit;
    m_columnWidths->setPlaceholderText(tr("Widths separated by semicolons"));
    fixed->addRow(tr("Column widt&hs:"), m_columnWidths);

    auto* all = new QFormLayout;
    m_firstLine = new QComboBox;
    m_firstLine->addItem(tr("Detect"), static_cast<int>(TableFormatSettings::FirstLine::Detect));
    m_firstLine->addItem(tr("Data"), static_cast<int>(TableFormatSettings::FirstLine::Data));
    m_firstLine->addItem(tr("Column names"), static_cast<int>(TableFormatSettings::FirstLine::ColumnNames));
    all->addRow(tr("First &line contains:"), m_firstLine);

    layout->addWidget(m_detect);
    layout->addWidget(m_delimited);
    layout->addWidget(m_delimitedOptions);
    layout->addWidget(m_fixed);
    layout->addWidget(m_fixedOptions);
    layout->addWidget(m_html);
    layout->addWidget(m_spreadsheet);
    layout->addLayout(all);
    layout->addStretch();

    for (QAbstractButton* button :
         std::initializer_list<QAbstractButton*>{m_detect, m_delimited, m_fixed, m_spreadsheet}) {
        connect(button, &QAbstractButton::toggled, this, [this] {
            updateEnabled();
            notifyChanged();
        });
    }
    for (QCheckBox* box : {m_consecutive, m_whitespace}) {
        connect(box, &QCheckBox::toggled, this, &FormatTableTypePage::notifyChanged);
    }
    for (QLineEdit* edit : {m_otherDelimiters, m_textQualifier, m_columnWidths}) {
        connect(edit, &QLineEdit::textChanged, this, &FormatTableTypePage::notifyChanged);
    }
    connect(m_firstLine, &QComboBox::currentIndexChanged, this, &FormatTableTypePage::notifyChanged);
}

QString FormatTableTypePage::title() const
{
    return tr("Type");
}

void FormatTableTypePage::updateEnabled()
{
    const bool detect = m_detect->isChecked();
    m_delimited->setEnabled(!detect);
    m_fixed->setEnabled(!detect);
    m_html->setEnabled(!detect);
    m_spreadsheet->setEnabled(!detect);
    m_delimitedOptions->setEnabled(!detect && m_delimited->isChecked());
    m_fixedOptions->setEnabled(!detect && m_fixed->isChecked());
}

void FormatTableTypePage::display(const FileFormat& format)
{
    const TableFormatSettings& table = format.table;
    m_detect->setChecked(table.detectType);
    m_delimited->setChecked(table.type == TableFormatSettings::Type::Delimited);
    m_fixed->setChecked(table.type == TableFormatSettings::Type::Fixed);
    m_html->setChecked(table.type == TableFormatSettings::Type::Html);
    m_spreadsheet->setChecked(table.type == TableFormatSettings::Type::Spreadsheet);
    QString others = table.delimiters;
    for (qsizetype index = 0; index < usualDelimiters.size(); ++index) {
        m_usualDelimiters[index]->setChecked(table.delimiters.contains(usualDelimiters[index]));
        others.remove(usualDelimiters[index]);
    }
    m_otherDelimiters->setText(others);
    m_textQualifier->setText(table.textQualifier);
    m_consecutive->setChecked(table.consecutiveDelimitersAsOne);
    m_whitespace->setChecked(table.surroundingWhitespaceIsDelimiter);
    m_columnWidths->setText(table.columnWidths);
    m_firstLine->setCurrentIndex(m_firstLine->findData(static_cast<int>(table.firstLine)));
    updateEnabled();
}

void FormatTableTypePage::store(FileFormat& format) const
{
    TableFormatSettings& table = format.table;
    table.detectType = m_detect->isChecked();
    table.type = m_delimited->isChecked() ? TableFormatSettings::Type::Delimited
        : m_fixed->isChecked()            ? TableFormatSettings::Type::Fixed
        : m_spreadsheet->isChecked()      ? TableFormatSettings::Type::Spreadsheet
                                          : TableFormatSettings::Type::Html;
    table.delimiters.clear();
    for (qsizetype index = 0; index < usualDelimiters.size(); ++index) {
        if (m_usualDelimiters[index]->isChecked()) {
            table.delimiters += usualDelimiters[index];
        }
    }
    table.delimiters += m_otherDelimiters->text();
    table.textQualifier = m_textQualifier->text();
    table.consecutiveDelimitersAsOne = m_consecutive->isChecked();
    table.surroundingWhitespaceIsDelimiter = m_whitespace->isChecked();
    table.columnWidths = m_columnWidths->text().trimmed();
    table.firstLine = static_cast<TableFormatSettings::FirstLine>(m_firstLine->currentData().toInt());
}

FormatTableRegionalPage::FormatTableRegionalPage(QWidget* parent) : FormatPage(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_useSystem = new QCheckBox(tr("Use &system"));
    m_own = new QWidget;
    auto* form = new QFormLayout(m_own);
    setScaledMargins(form, {20, 0, 0, 0});
    m_decimal = new QLineEdit;
    m_thousands = new QLineEdit;
    m_dateSeparator = new QLineEdit;
    m_dateOrder = new QComboBox;
    m_dateOrder->addItem(tr("Month, day, year"), static_cast<int>(TableFormatSettings::DateOrder::MonthDayYear));
    m_dateOrder->addItem(tr("Day, month, year"), static_cast<int>(TableFormatSettings::DateOrder::DayMonthYear));
    m_dateOrder->addItem(tr("Year, month, day"), static_cast<int>(TableFormatSettings::DateOrder::YearMonthDay));
    form->addRow(tr("&Decimal separator:"), m_decimal);
    form->addRow(tr("&Thousands separator:"), m_thousands);
    form->addRow(tr("Date &order:"), m_dateOrder);
    form->addRow(tr("Date s&eparator:"), m_dateSeparator);
    layout->addWidget(m_useSystem);
    layout->addWidget(m_own);
    layout->addStretch();
    connect(m_useSystem, &QCheckBox::toggled, this, [this](bool system) {
        m_own->setEnabled(!system);
        notifyChanged();
    });
    for (QLineEdit* edit : {m_decimal, m_thousands, m_dateSeparator}) {
        edit->setMaxLength(1);
        connect(edit, &QLineEdit::textChanged, this, &FormatTableRegionalPage::notifyChanged);
    }
    connect(m_dateOrder, &QComboBox::currentIndexChanged, this, &FormatTableRegionalPage::notifyChanged);
}

QString FormatTableRegionalPage::title() const
{
    return tr("Regional");
}

void FormatTableRegionalPage::display(const FileFormat& format)
{
    const TableFormatSettings& table = format.table;
    m_useSystem->setChecked(table.useSystemRegion);
    m_own->setEnabled(!table.useSystemRegion);
    m_decimal->setText(table.decimalSeparator);
    m_thousands->setText(table.thousandsSeparator);
    m_dateOrder->setCurrentIndex(m_dateOrder->findData(static_cast<int>(table.dateOrder)));
    m_dateSeparator->setText(table.dateSeparator);
}

void FormatTableRegionalPage::store(FileFormat& format) const
{
    TableFormatSettings& table = format.table;
    table.useSystemRegion = m_useSystem->isChecked();
    table.decimalSeparator = m_decimal->text();
    table.thousandsSeparator = m_thousands->text();
    table.dateOrder = static_cast<TableFormatSettings::DateOrder>(m_dateOrder->currentData().toInt());
    table.dateSeparator = m_dateSeparator->text();
}

} // namespace chrono_compare
