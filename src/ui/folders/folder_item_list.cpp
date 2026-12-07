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

#include "folders/folder_item_list.h"

#include "frame/command_icon.h"

#include <QHBoxLayout>
#include <QListWidget>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// folder_item_list.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

FolderItemList::FolderItemList(QWidget* parent)
    : QWidget(parent)
    , m_list(new QListWidget)
{
    auto* buttons = new QHBoxLayout;
    const auto add = [buttons](const QString& icon, const QString& toolTip) {
        auto* button = new QToolButton;
        button->setIcon(artIcon(icon));
        button->setToolTip(toolTip);
        buttons->addWidget(button);
        return button;
    };
    auto* create = add(QStringLiteral("command-plus"), tr("New"));
    auto* remove = add(QStringLiteral("command-minus"), tr("Delete"));
    auto* edit = add(QStringLiteral("folder-log-options"), tr("Edit"));
    auto* duplicate = add(QStringLiteral("folder-duplicate"), tr("Duplicate"));
    buttons->addStretch();
    m_needItem = {remove, edit, duplicate};
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_list, 1);
    layout->addLayout(buttons);
    connect(create, &QToolButton::clicked, this, &FolderItemList::newRequested);
    connect(remove, &QToolButton::clicked, this, [this] { emit deleteRequested(current()); });
    connect(edit, &QToolButton::clicked, this, [this] { emit editRequested(current()); });
    connect(duplicate, &QToolButton::clicked, this, [this] { emit duplicateRequested(current()); });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this] { emit editRequested(current()); });
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        for (QToolButton* button : std::as_const(m_needItem)) {
            button->setEnabled(row >= 0);
        }
    });
    show({}, -1);
}

int FolderItemList::current() const
{
    return m_list->currentRow();
}

void FolderItemList::show(const QStringList& texts, int current)
{
    m_list->clear();
    m_list->addItems(texts);
    m_list->setCurrentRow(std::min(current, static_cast<int>(texts.size()) - 1));
    for (QToolButton* button : std::as_const(m_needItem)) {
        button->setEnabled(m_list->currentRow() >= 0);
    }
}

} // namespace chrono_compare
