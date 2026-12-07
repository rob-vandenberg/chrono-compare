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

#include "text/go_to_dialog.h"

#include "text/text_pane.h"
#include "textdocument/line_columns.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QSpinBox>

// --- Version ------------------------------------------------------------
// go_to_dialog.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

constexpr int largestColumn = 1000000;

} // namespace

GoToDialog::GoToDialog(TextPane& pane, QWidget* parent)
    : QDialog(parent)
    , m_pane(pane)
    , m_line(new QSpinBox(this))
    , m_column(new QSpinBox(this))
{
    setWindowTitle(tr("Go To"));
    m_line->setRange(1, pane.document().lineCount());
    m_line->setValue(pane.caret().line + 1);
    m_column->setRange(1, largestColumn);
    m_column->setValue(1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &GoToDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &GoToDialog::reject);
    auto* form = new QFormLayout(this);
    form->addRow(tr("&Line:"), m_line);
    form->addRow(tr("&Column:"), m_column);
    form->addRow(buttons);
    m_line->setFocus();
    m_line->selectAll();
}

void GoToDialog::accept()
{
    // The column is counted as it is displayed.
    const int line = std::min(m_line->value(), m_pane.document().lineCount()) - 1;
    m_pane.goTo(line, columnAtDisplay(m_pane.document().line(line), m_column->value() - 1, m_pane.settings().tabStop));
    QDialog::accept();
}

} // namespace chrono_compare
