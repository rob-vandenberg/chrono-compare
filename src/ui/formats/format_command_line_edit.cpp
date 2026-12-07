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

#include "formats/format_command_line_edit.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMenu>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// format_command_line_edit.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

FormatCommandLineEdit::FormatCommandLineEdit(QWidget* parent) : QWidget(parent)
{
    m_edit = new QLineEdit;
    auto* browseButton = new QToolButton;
    browseButton->setText(tr("..."));
    browseButton->setToolTip(tr("Find the program"));
    auto* variables = new QToolButton;
    variables->setArrowType(Qt::DownArrow);
    variables->setToolTip(tr("Insert a variable"));
    variables->setPopupMode(QToolButton::InstantPopup);
    // No arrow next to the arrow.
    variables->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; }"));
    auto* menu = new QMenu(variables);
    const auto add = [this, menu](const QString& text, const QString& variable) {
        connect(menu->addAction(text), &QAction::triggered, this, [this, variable] { m_edit->insert(variable); });
    };
    add(tr("%s - Source file"), QStringLiteral("%s"));
    add(tr("%t - Target file"), QStringLiteral("%t"));
    add(tr("%o - Original file"), QStringLiteral("%o"));
    variables->setMenu(menu);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_edit, 1);
    layout->addWidget(browseButton);
    layout->addWidget(variables);
    setFocusProxy(m_edit);
    connect(browseButton, &QToolButton::clicked, this, &FormatCommandLineEdit::browse);
    connect(m_edit, &QLineEdit::textChanged, this, &FormatCommandLineEdit::textChanged);
}

QString FormatCommandLineEdit::text() const
{
    return m_edit->text().trimmed();
}

void FormatCommandLineEdit::setText(const QString& text)
{
    m_edit->setText(text);
}

void FormatCommandLineEdit::browse()
{
    auto* dialog = new QFileDialog(this, tr("Conversion Program"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    connect(dialog, &QFileDialog::fileSelected, this, [this](QString program) {
        if (program.contains(QLatin1Char(' '))) {
            program = QLatin1Char('"') + program + QLatin1Char('"');
        }
        m_edit->setText(program + QStringLiteral(" %s %t"));
    });
    dialog->open();
}

} // namespace chrono_compare
