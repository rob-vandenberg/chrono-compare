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

#include "operations/side_operation_dialog.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QRadioButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// side_operation_dialog.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

using folders::Side;

namespace {

QString titleOf(const SideOperationDialog::Setup& setup)
{
    switch (setup.operation) {
    case SideOperation::Copy:
        if (!setup.toSide)
            return SideOperationDialog::tr("Copy to Side");
        return *setup.toSide == Side::Left ? SideOperationDialog::tr("Copy to Left")
                                           : SideOperationDialog::tr("Copy to Right");
    case SideOperation::Move:
        if (!setup.toSide)
            return SideOperationDialog::tr("Move to Side");
        return *setup.toSide == Side::Left ? SideOperationDialog::tr("Move to Left")
                                           : SideOperationDialog::tr("Move to Right");
    case SideOperation::Exchange:
        return SideOperationDialog::tr("Exchange");
    case SideOperation::Merge:
        return SideOperationDialog::tr("Merge");
    case SideOperation::CopyToOutput:
        return SideOperationDialog::tr("Copy to Output");
    }
    return {};
}

QString sentenceOf(const SideOperationDialog::Setup& setup, const QString& items)
{
    const bool toLeft = setup.toSide == Side::Left;
    const QString& from = toLeft ? setup.rightFolder : setup.leftFolder;
    const QString& to = toLeft ? setup.leftFolder : setup.rightFolder;
    switch (setup.operation) {
    case SideOperation::Copy:
        return setup.toSide ? SideOperationDialog::tr("Copy %1\nfrom: %2\nto: %3").arg(items, from, to)
                            : SideOperationDialog::tr("Copy %1 to which side?").arg(items);
    case SideOperation::Move:
        return setup.toSide ? SideOperationDialog::tr("Move %1\nfrom: %2\nto: %3").arg(items, from, to)
                            : SideOperationDialog::tr("Move %1 to which side?").arg(items);
    case SideOperation::Exchange:
        return SideOperationDialog::tr("Exchange %1\nbetween: %2\nand: %3").arg(items, from, to);
    case SideOperation::Merge:
        return SideOperationDialog::tr("Merge %1\nto: %2").arg(items, setup.outputFolder);
    case SideOperation::CopyToOutput:
        return SideOperationDialog::tr("Copy %1\nto: %2").arg(items, setup.outputFolder);
    }
    return {};
}

} // namespace

SideOperationDialog::SideOperationDialog(const Setup& setup, QWidget* parent)
    : OperationDialog(titleOf(setup), sentenceOf(setup, describe(setup.selection)), parent)
    , m_fixedSide(setup.toSide.value_or(Side::Right))
{
    const bool isTransfer = setup.operation == SideOperation::Copy || setup.operation == SideOperation::Move;
    if (isTransfer && !setup.toSide) {
        m_sides = new QButtonGroup(this);
        auto* left = new QRadioButton(tr("&Left: %1").arg(setup.leftFolder));
        auto* right = new QRadioButton(tr("&Right: %1").arg(setup.rightFolder));
        m_sides->addButton(left, int(Side::Left));
        m_sides->addButton(right, int(Side::Right));
        content()->addWidget(left);
        content()->addWidget(right);
        // The wrong direction overwrites the wrong files: neither is chosen beforehand.
        setAcceptable(false);
        connect(m_sides, &QButtonGroup::idClicked, this, [this] { setAcceptable(true); });
    }
    m_includeHidden = addIncludeHidden(setup.includeHidden);
    m_includeHidden->setVisible(setup.selection.folders > 0);
}

Side SideOperationDialog::targetSide() const
{
    return m_sides ? Side(m_sides->checkedId()) : m_fixedSide;
}

bool SideOperationDialog::includeHidden() const
{
    return m_includeHidden->isChecked();
}

} // namespace chrono_compare::operations
