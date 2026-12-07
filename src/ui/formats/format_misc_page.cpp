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

#include "formats/format_misc_page.h"

#include <QCheckBox>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// format_misc_page.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

FormatMiscPage::FormatMiscPage(QWidget* parent) : FormatPage(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_insertSpaces = new QCheckBox(tr("&Insert spaces instead of tabs"));
    auto* caption = new QLabel(tr("&Tab stop:"));
    m_tabStop = new QSpinBox;
    m_tabStop->setObjectName(QStringLiteral("tabStop"));
    m_tabStop->setRange(1, 99);
    caption->setBuddy(m_tabStop);
    m_linesAreIndependent = new QCheckBox(tr("&Lines are independent"));
    m_columnBasedData = new QCheckBox(tr("&Column-based data"));
    layout->addWidget(m_insertSpaces);
    layout->addWidget(caption);
    layout->addWidget(m_tabStop, 0, Qt::AlignLeft);
    layout->addWidget(m_linesAreIndependent);
    layout->addWidget(m_columnBasedData);
    layout->addStretch();
    for (QCheckBox* box : {m_insertSpaces, m_linesAreIndependent, m_columnBasedData}) {
        connect(box, &QCheckBox::toggled, this, &FormatMiscPage::notifyChanged);
    }
    connect(m_tabStop, &QSpinBox::valueChanged, this, &FormatMiscPage::notifyChanged);
}

QString FormatMiscPage::title() const
{
    return tr("Misc");
}

void FormatMiscPage::display(const FileFormat& format)
{
    m_insertSpaces->setChecked(format.text.insertSpaces);
    m_tabStop->setValue(format.text.tabStop);
    m_linesAreIndependent->setChecked(format.text.linesAreIndependent);
    m_columnBasedData->setChecked(format.text.columnBasedData);
}

void FormatMiscPage::store(FileFormat& format) const
{
    format.text.insertSpaces = m_insertSpaces->isChecked();
    format.text.tabStop = m_tabStop->value();
    format.text.linesAreIndependent = m_linesAreIndependent->isChecked();
    format.text.columnBasedData = m_columnBasedData->isChecked();
}

} // namespace chrono_compare
