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

#include "tablecompare/table_column_dialog.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleValidator>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// table_column_dialog.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr int largestDateTolerance = 1000000;
constexpr std::array<int, 4> unitSeconds{1, 60, 3600, 86400};

QLocale numberLocale()
{
    QLocale locale = QLocale::c();
    locale.setNumberOptions(QLocale::OmitGroupSeparator | QLocale::RejectGroupSeparator);
    return locale;
}

} // namespace

TableColumnDialog::TableColumnDialog(const TableColumnHandling& handling, const TableColumnHandling& usual,
                                     bool isDefault, QWidget* parent)
    : QDialog(parent)
    , m_usual(usual)
    , m_key(new QCheckBox(tr("&Key")))
    , m_useDefault(new QCheckBox(tr("Use &default")))
    , m_own(new QWidget)
    , m_type(new QComboBox)
    , m_unimportant(new QCheckBox(tr("&Unimportant")))
    , m_case(new QCheckBox(tr("Character &case (ABC = abc)")))
    , m_whitespace(new QCheckBox(tr("&Whitespace")))
    , m_numeric(new QLineEdit)
    , m_date(new QSpinBox)
    , m_dateUnit(new QComboBox)
{
    setWindowTitle(isDefault ? tr("Default Column Handling") : tr("Column Handling"));
    m_type->addItem(tr("General"), int(TableColumnHandling::Type::General));
    m_type->addItem(tr("Text"), int(TableColumnHandling::Type::Text));
    m_type->setToolTip(tr("General finds out by itself which cells are numbers and dates"));
    auto* text = new QGroupBox(tr("Text important, except for"));
    auto* textLayout = new QVBoxLayout(text);
    textLayout->addWidget(m_case);
    textLayout->addWidget(m_whitespace);
    auto* validator = new QDoubleValidator(0, 1e300, 15, m_numeric);
    validator->setLocale(numberLocale());
    m_numeric->setValidator(validator);
    m_date->setRange(0, largestDateTolerance);
    const QStringList units{tr("seconds"), tr("minutes"), tr("hours"), tr("days")};
    for (size_t i = 0; i < unitSeconds.size(); ++i) {
        m_dateUnit->addItem(units.at(qsizetype(i)), unitSeconds[i]);
    }
    auto* dateRow = new QHBoxLayout;
    dateRow->addWidget(m_date, 1);
    dateRow->addWidget(m_dateUnit);
    auto* own = new QVBoxLayout(m_own);
    own->setContentsMargins(0, 0, 0, 0);
    auto* typeRow = new QFormLayout;
    typeRow->addRow(tr("&Type:"), m_type);
    own->addLayout(typeRow);
    own->addWidget(m_unimportant);
    own->addWidget(text);
    auto* tolerances = new QFormLayout;
    auto* dateLabel = new QLabel(tr("Date t&olerance:"));
    dateLabel->setBuddy(m_date);
    tolerances->addRow(dateLabel, dateRow);
    tolerances->addRow(tr("&Numeric tolerance:"), m_numeric);
    own->addLayout(tolerances);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_key);
    layout->addWidget(m_useDefault);
    layout->addWidget(m_own);
    layout->addStretch(1);
    layout->addWidget(buttons);
    m_key->setVisible(!isDefault);
    m_useDefault->setVisible(!isDefault);
    m_key->setChecked(handling.key);
    m_useDefault->setChecked(handling.useDefault && !isDefault);
    show(handling.useDefault && !isDefault ? usual : handling);
    connect(m_useDefault, &QCheckBox::toggled, this, [this](bool useDefault) {
        if (useDefault) {
            show(m_usual);
        }
        updateEnabled();
    });
    connect(m_type, &QComboBox::currentIndexChanged, this, &TableColumnDialog::updateEnabled);
    connect(m_unimportant, &QCheckBox::toggled, this, &TableColumnDialog::updateEnabled);
    updateEnabled();
}

void TableColumnDialog::show(const TableColumnHandling& handling)
{
    m_type->setCurrentIndex(m_type->findData(int(handling.type)));
    m_unimportant->setChecked(handling.unimportant);
    m_case->setChecked(handling.ignoreCase);
    m_whitespace->setChecked(handling.ignoreWhitespace);
    m_numeric->setText(numberLocale().toString(handling.numericTolerance, 'g', 15));
    size_t unit = unitSeconds.size() - 1;
    while (unit > 0 && (handling.dateTolerance == 0 || handling.dateTolerance % unitSeconds[unit] != 0)) {
        --unit;
    }
    m_dateUnit->setCurrentIndex(int(unit));
    m_date->setValue(int(std::min<qint64>(handling.dateTolerance / unitSeconds[unit], largestDateTolerance)));
}

void TableColumnDialog::updateEnabled()
{
    m_own->setEnabled(!m_useDefault->isChecked());
    const bool isGeneral = m_type->currentData().toInt() == int(TableColumnHandling::Type::General);
    const bool compares = !m_unimportant->isChecked();
    m_numeric->setEnabled(isGeneral && compares);
    m_date->setEnabled(isGeneral && compares);
    m_dateUnit->setEnabled(isGeneral && compares);
    m_case->setEnabled(compares);
    m_whitespace->setEnabled(compares);
}

TableColumnHandling TableColumnDialog::handling() const
{
    TableColumnHandling handling;
    handling.key = m_key->isChecked();
    handling.useDefault = m_useDefault->isChecked();
    handling.type = TableColumnHandling::Type(m_type->currentData().toInt());
    handling.unimportant = m_unimportant->isChecked();
    handling.ignoreCase = m_case->isChecked();
    handling.ignoreWhitespace = m_whitespace->isChecked();
    handling.numericTolerance = std::max(0.0, numberLocale().toDouble(m_numeric->text()));
    handling.dateTolerance = qint64(m_date->value()) * m_dateUnit->currentData().toInt();
    return handling;
}

QString tableColumnSummary(const TableColumnHandling& handling)
{
    QStringList parts;
    if (handling.key) {
        parts.append(TableColumnDialog::tr("Key"));
    }
    if (handling.useDefault) {
        parts.append(TableColumnDialog::tr("Default"));
        return parts.join(QStringLiteral(", "));
    }
    parts.append(handling.type == TableColumnHandling::Type::Text ? TableColumnDialog::tr("Text")
                                                                  : TableColumnDialog::tr("General"));
    if (handling.unimportant) {
        parts.append(TableColumnDialog::tr("unimportant"));
        return parts.join(QStringLiteral(", "));
    }
    if (handling.ignoreCase) {
        parts.append(TableColumnDialog::tr("no case"));
    }
    if (handling.ignoreWhitespace) {
        parts.append(TableColumnDialog::tr("no whitespace"));
    }
    if (handling.type == TableColumnHandling::Type::General && handling.numericTolerance > 0) {
        parts.append(
            TableColumnDialog::tr("tolerance %1").arg(numberLocale().toString(handling.numericTolerance, 'g', 15)));
    }
    if (handling.type == TableColumnHandling::Type::General && handling.dateTolerance > 0) {
        parts.append(TableColumnDialog::tr("date tolerance"));
    }
    return parts.join(QStringLiteral(", "));
}

} // namespace chrono_compare
