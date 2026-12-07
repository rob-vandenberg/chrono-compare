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

#include "folders/find_filename_dialog.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>

// --- Version ------------------------------------------------------------
// find_filename_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

QRegularExpression FilenameSearch::expression() const
{
    QString pattern = regularExpression ? text : QRegularExpression::escape(text);
    if (wholeWords) {
        pattern = QStringLiteral("\\b(?:%1)\\b").arg(pattern);
    }
    QRegularExpression::PatternOptions options = QRegularExpression::UseUnicodePropertiesOption;
    if (!matchCase) {
        options |= QRegularExpression::CaseInsensitiveOption;
    }
    return QRegularExpression(pattern, options);
}

bool FilenameSearch::matches(const FolderNode& node, const QRegularExpression& compiled) const
{
    for (const Side side : {Side::Left, Side::Right}) {
        if (sides.has(side) && node.has(side) && compiled.match(node.entry(side)->name).hasMatch()) {
            return true;
        }
    }
    return false;
}

FindFilenameDialog::FindFilenameDialog(const FilenameSearch& search, QWidget* parent)
    : QDialog(parent)
    , m_text(new QLineEdit(search.text))
    , m_matchCase(new QCheckBox(tr("Match &character case")))
    , m_wholeWords(new QCheckBox(tr("&Whole words only")))
    , m_regularExpression(new QCheckBox(tr("&Regular expression")))
    , m_wrap(new QCheckBox(tr("Wra&p search")))
    , m_up(new QCheckBox(tr("Search &up")))
    , m_sides(new QComboBox)
{
    setWindowTitle(tr("Find Filename"));
    m_sides->addItems({tr("Both sides"), tr("Left side"), tr("Right side")});
    m_sides->setCurrentIndex(search.sides.both() ? 0 : (search.sides.left ? 1 : 2));
    m_matchCase->setChecked(search.matchCase);
    m_wholeWords->setChecked(search.wholeWords);
    m_regularExpression->setChecked(search.regularExpression);
    m_wrap->setChecked(search.wrap);
    m_up->setChecked(search.up);
    m_text->selectAll();
    setScaledMinimumWidth(m_text, 300);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&Find"));
    auto* layout = new QFormLayout(this);
    layout->addRow(tr("&Text to find:"), m_text);
    layout->addRow(m_matchCase);
    layout->addRow(m_wholeWords);
    layout->addRow(m_regularExpression);
    layout->addRow(m_wrap);
    layout->addRow(m_up);
    layout->addRow(tr("&Sides:"), m_sides);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    const auto update = [this, buttons] {
        buttons->button(QDialogButtonBox::Ok)
            ->setEnabled(!m_text->text().isEmpty() && this->search().expression().isValid());
    };
    connect(m_text, &QLineEdit::textChanged, this, update);
    connect(m_regularExpression, &QCheckBox::toggled, this, update);
    update();
}

FilenameSearch FindFilenameDialog::search() const
{
    return {m_text->text(),
            m_matchCase->isChecked(),
            m_wholeWords->isChecked(),
            m_regularExpression->isChecked(),
            m_wrap->isChecked(),
            m_up->isChecked(),
            {m_sides->currentIndex() != 2, m_sides->currentIndex() != 1}};
}

} // namespace chrono_compare
