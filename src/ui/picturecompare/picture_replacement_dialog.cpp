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

#include "picturecompare/picture_replacement_dialog.h"

#include "settings/scaled_sizes.h"
#include "settings/section_file_view_colors.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QRadioButton>

// --- Version ------------------------------------------------------------
// picture_replacement_dialog.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr int firstWidth = 360;

} // namespace

PictureReplacementDialog::PictureReplacementDialog(const PictureReplacement& replacement, QWidget* parent)
    : QDialog(parent)
    , m_find(new ColorChoice)
    , m_replaceWith(new ColorChoice)
    , m_left(new QRadioButton(tr("&Left side")))
    , m_right(new QRadioButton(tr("&Right side")))
    , m_either(new QRadioButton(tr("E&ither side")))
{
    setWindowTitle(tr("Picture Replacement"));
    const auto show = [](ColorChoice* choice, PicturePixel color) {
        choice->setDefaultAllowed(false);
        choice->setColor(QColor::fromRgb(color | 0xff000000), {});
    };
    show(m_find, replacement.find);
    show(m_replaceWith, replacement.replaceWith);
    QRadioButton* side = replacement.side == PictureReplacement::Side::Left ? m_left
        : replacement.side == PictureReplacement::Side::Right               ? m_right
                                                                            : m_either;
    side->setChecked(true);
    auto* form = new QFormLayout(this);
    form->addRow(tr("Color to find:"), m_find);
    form->addRow(tr("Replace with:"), m_replaceWith);
    form->addRow(tr("Find on:"), m_left);
    form->addRow(QString(), m_right);
    form->addRow(QString(), m_either);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    form->addRow(buttons);
    setScaledMinimumWidth(this, firstWidth);
}

PictureReplacement PictureReplacementDialog::replacement() const
{
    const auto color = [](const ColorChoice* choice) { return PicturePixel(choice->color().rgb()) & 0xffffff; };
    return {color(m_find), color(m_replaceWith),
            m_left->isChecked()        ? PictureReplacement::Side::Left
                : m_right->isChecked() ? PictureReplacement::Side::Right
                                       : PictureReplacement::Side::Either};
}

} // namespace chrono_compare
