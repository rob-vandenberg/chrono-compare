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

#include "formats/format_general_page.h"

#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// format_general_page.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

FormatGeneralPage::FormatGeneralPage(FileFormatKind kind, QWidget* parent) : FormatPage(parent)
{
    auto* layout = new QVBoxLayout(this);
    const auto addLine = [this, layout](const QString& label, const char* name) {
        auto* caption = new QLabel(label);
        auto* edit = new QLineEdit;
        edit->setObjectName(QLatin1String(name));
        caption->setBuddy(edit);
        layout->addWidget(caption);
        layout->addWidget(edit);
        connect(edit, &QLineEdit::textChanged, this, &FormatGeneralPage::notifyChanged);
        return edit;
    };
    m_mask = addLine(tr("&Mask:"), "formatMask");
    if (kind == FileFormatKind::External) {
        m_quickCompare = addLine(tr("&Quick compare command line:"), "quickCompare");
        m_compareView = addLine(tr("&Compare view command line:"), "compareView");
        m_quickMerge = addLine(tr("Q&uick merge command line:"), "quickMerge");
        m_mergeView = addLine(tr("Merge &view command line:"), "mergeView");
    }
    auto* caption = new QLabel(tr("D&escription:"));
    m_description = new QPlainTextEdit;
    m_description->setObjectName(QStringLiteral("formatDescription"));
    caption->setBuddy(m_description);
    layout->addWidget(caption);
    layout->addWidget(m_description, 1);
    connect(m_description, &QPlainTextEdit::textChanged, this, &FormatGeneralPage::notifyChanged);
}

QString FormatGeneralPage::title() const
{
    return tr("General");
}

void FormatGeneralPage::display(const FileFormat& format)
{
    m_mask->setText(format.mask);
    m_mask->setEnabled(!format.isFallback);
    m_description->setPlainText(format.description);
    if (m_quickCompare) {
        m_quickCompare->setText(format.external.quickCompare);
        m_compareView->setText(format.external.compareView);
        m_quickMerge->setText(format.external.quickMerge);
        m_mergeView->setText(format.external.mergeView);
    }
}

void FormatGeneralPage::store(FileFormat& format) const
{
    format.mask = m_mask->text().trimmed();
    format.description = m_description->toPlainText();
    if (m_quickCompare) {
        format.external.quickCompare = m_quickCompare->text().trimmed();
        format.external.compareView = m_compareView->text().trimmed();
        format.external.quickMerge = m_quickMerge->text().trimmed();
        format.external.mergeView = m_mergeView->text().trimmed();
    }
}

} // namespace chrono_compare
