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


#include "sessions/workspace_manager_dialog.h"

#include "frame/command_settings.h"
#include "sessions/startup_options.h"
#include "sessions/workspace_store.h"
#include "settings/shortcut_edit.h"

#include <QAction>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>

// --- Version ------------------------------------------------------------
// workspace_manager_dialog.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

WorkspaceManagerDialog::WorkspaceManagerDialog(WorkspaceStore& store, QSettings& settings,
                                               const CommandSettings& commands, QWidget* parent)
    : QDialog(parent)
    , m_store(store)
    , m_settings(settings)
    , m_commands(commands)
    , m_list(new QListWidget)
    , m_shortcut(new ShortcutEdit)
    , m_removeShortcut(new QPushButton(tr("Remove")))
    , m_message(new QLabel)
    , m_load(new QComboBox)
    , m_save(new QComboBox)
    , m_rename(new QPushButton(tr("&Rename")))
    , m_delete(new QPushButton(tr("&Delete")))
{
    setWindowTitle(tr("Manage Workspaces"));
    m_message->setWordWrap(true);
    m_message->setTextFormat(Qt::PlainText);
    for (QPushButton* button : {m_removeShortcut, m_rename, m_delete}) {
        button->setAutoDefault(false);
    }
    const StartupOptions options = StartupOptions::load(settings);
    for (QComboBox* box : {m_load, m_save}) {
        box->setEditable(true);
        box->addItem(QString());
        box->addItems(store.names());
    }
    m_load->setCurrentText(options.loadWorkspace);
    m_save->setCurrentText(options.saveWorkspaceOnExit);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);

    const auto labelFor = [](const QString& text, QWidget* buddy) {
        auto* label = new QLabel(text);
        label->setBuddy(buddy);
        return label;
    };
    auto* grid = new QGridLayout(this);
    grid->addWidget(m_list, 0, 0, 3, 3);
    grid->addWidget(m_rename, 0, 3);
    grid->addWidget(m_delete, 1, 3);
    grid->addWidget(labelFor(tr("&Shortcut:"), m_shortcut), 3, 0);
    grid->addWidget(m_shortcut, 3, 1, 1, 2);
    grid->addWidget(m_removeShortcut, 3, 3);
    grid->addWidget(m_message, 4, 1, 1, 3);
    grid->addWidget(labelFor(tr("On startup, &load:"), m_load), 5, 0);
    grid->addWidget(m_load, 5, 1, 1, 2);
    grid->addWidget(labelFor(tr("On exit, sa&ve as:"), m_save), 6, 0);
    grid->addWidget(m_save, 6, 1, 1, 2);
    grid->addWidget(buttons, 7, 0, 1, 4);
    grid->setRowStretch(2, 1);
    grid->setColumnStretch(1, 1);

    const auto addKey = [this](QKeySequence key, void (WorkspaceManagerDialog::*run)()) {
        auto* action = new QAction(m_list);
        action->setShortcut(key);
        action->setShortcutContext(Qt::WidgetShortcut);
        m_list->addAction(action);
        connect(action, &QAction::triggered, this, run);
    };
    addKey(QKeySequence(Qt::Key_Delete), &WorkspaceManagerDialog::removeCurrent);
    // F2 starts the editing by itself.
    m_list->setEditTriggers(QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);

    connect(m_rename, &QPushButton::clicked, this, [this] { m_list->editItem(m_list->currentItem()); });
    connect(m_delete, &QPushButton::clicked, this, &WorkspaceManagerDialog::removeCurrent);
    connect(m_list, &QListWidget::currentItemChanged, this, &WorkspaceManagerDialog::showCurrent);
    connect(m_list, &QListWidget::itemChanged, this, &WorkspaceManagerDialog::renameItem);
    connect(m_shortcut, &ShortcutEdit::shortcutPressed, this, &WorkspaceManagerDialog::takeShortcut);
    connect(m_removeShortcut, &QPushButton::clicked, this, [this] { m_store.setShortcut(currentName(), {}); });
    connect(m_load, &QComboBox::editTextChanged, this, &WorkspaceManagerDialog::keepStartup);
    connect(m_save, &QComboBox::editTextChanged, this, &WorkspaceManagerDialog::keepStartup);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    // Queued: the list is not filled again from within its own editing.
    connect(&store, &WorkspaceStore::changed, this, &WorkspaceManagerDialog::fill, Qt::QueuedConnection);
    fill();
}

QString WorkspaceManagerDialog::currentName() const
{
    return m_list->currentItem() == nullptr ? QString() : m_list->currentItem()->data(Qt::UserRole).toString();
}

void WorkspaceManagerDialog::fill()
{
    const QString current = currentName();
    {
        const QSignalBlocker blocker(m_list);
        m_list->clear();
        for (const QString& name : m_store.names()) {
            auto* item = new QListWidgetItem(name, m_list);
            item->setFlags(item->flags() | Qt::ItemIsEditable);
            item->setData(Qt::UserRole, name);
            if (m_list->currentItem() == nullptr || name == current) {
                m_list->setCurrentItem(item);
            }
        }
    }
    showCurrent();
}

void WorkspaceManagerDialog::showCurrent()
{
    const bool any = m_list->currentItem() != nullptr;
    const QString shortcut = m_store.workspace(currentName()).shortcut;
    m_shortcut->setText(shortcutText(shortcut));
    m_shortcut->setEnabled(any);
    m_removeShortcut->setEnabled(!shortcut.isEmpty());
    m_rename->setEnabled(any);
    m_delete->setEnabled(any);
    m_message->clear();
}

void WorkspaceManagerDialog::renameItem(QListWidgetItem* item)
{
    const QString name = item->data(Qt::UserRole).toString();
    const QString newName = item->text().trimmed();
    if (newName == name) {
        return;
    }
    if (!m_store.rename(name, newName)) {
        {
            const QSignalBlocker blocker(m_list);
            item->setText(name);
        }
        m_message->setText(newName.isEmpty() ? QString() : tr("There is a workspace \"%1\" already.").arg(newName));
        return;
    }
    const QSignalBlocker blocker(m_list);
    item->setData(Qt::UserRole, newName);
    // What is loaded and saved keeps meaning this one.
    for (QComboBox* box : {m_load, m_save}) {
        if (box->currentText() == name) {
            box->setCurrentText(newName);
        }
    }
}

void WorkspaceManagerDialog::removeCurrent()
{
    const QString name = currentName();
    if (!name.isEmpty()
        && QMessageBox::question(this, windowTitle(), tr("Delete the workspace \"%1\"?").arg(name))
               == QMessageBox::Yes) {
        m_store.remove(name);
    }
}

void WorkspaceManagerDialog::takeShortcut(const QString& shortcut)
{
    for (const SessionType type : allSessionTypes()) {
        if (const Command* holder = m_commands.commandWithShortcut(type, shortcut)) {
            m_message->setText(tr("%1 is the shortcut of the command \"%2\".")
                                   .arg(shortcutText(shortcut), commandPlainCaption(*holder)));
            return;
        }
    }
    m_store.setShortcut(currentName(), shortcut);
}

void WorkspaceManagerDialog::keepStartup()
{
    StartupOptions options = StartupOptions::load(m_settings);
    options.loadWorkspace = m_load->currentText().trimmed();
    options.saveWorkspaceOnExit = m_save->currentText().trimmed();
    options.save(m_settings);
}

} // namespace chrono_compare
