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


#include "sessions/save_session_dialog.h"

#include "frame/command_icon.h"
#include "frame/session_store.h"

#include <QDialogButtonBox>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <functional>

// --- Version ------------------------------------------------------------
// save_session_dialog.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

// The folder a saved session stands in.
QString folderOf(const SessionStore& store, const QString& sessionId, const QString& folderId)
{
    for (const SessionNode& node : store.children(folderId)) {
        if (node.id == sessionId) {
            return folderId;
        }
        if (node.isFolder) {
            if (const QString found = folderOf(store, sessionId, node.id); !found.isEmpty()) {
                return found;
            }
        }
    }
    return {};
}

} // namespace

SaveSessionDialog::SaveSessionDialog(SessionStore& store, const QString& name, const QString& currentId,
                                     QWidget* parent)
    : QDialog(parent)
    , m_store(store)
    , m_folderId(currentId.isEmpty() ? QString() : folderOf(store, currentId, SessionStore::savedRoot()))
    , m_name(new QLineEdit(name))
    , m_folders(new QTreeWidget)
{
    setWindowTitle(tr("Save Session As"));
    if (m_folderId.isEmpty()) {
        m_folderId = SessionStore::savedRoot();
    }
    m_folders->setHeaderHidden(true);
    auto* nameLabel = new QLabel(tr("Session &name:"));
    nameLabel->setBuddy(m_name);
    auto* foldersLabel = new QLabel(tr("Save in &folder:"));
    foldersLabel->setBuddy(m_folders);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_ok = buttons->button(QDialogButtonBox::Ok);
    QPushButton* newFolder = buttons->addButton(tr("New Folder..."), QDialogButtonBox::ResetRole);
    newFolder->setAutoDefault(false);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(nameLabel);
    layout->addWidget(m_name);
    layout->addWidget(foldersLabel);
    layout->addWidget(m_folders, 1);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &SaveSessionDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(newFolder, &QPushButton::clicked, this, &SaveSessionDialog::addFolder);
    connect(m_folders, &QTreeWidget::currentItemChanged, this, [this](const QTreeWidgetItem* item) {
        if (item != nullptr) {
            m_folderId = item->data(0, Qt::UserRole).toString();
        }
    });
    const auto updateOk = [this] { m_ok->setEnabled(!this->name().isEmpty()); };
    connect(m_name, &QLineEdit::textChanged, this, updateOk);
    connect(&store, &SessionStore::changed, this, &SaveSessionDialog::fill);
    updateOk();
    fill();
    m_name->selectAll();
}

void SaveSessionDialog::fill()
{
    const QSignalBlocker blocker(m_folders);
    m_folders->clear();
    auto* root = new QTreeWidgetItem(m_folders, {tr("Sessions")});
    root->setIcon(0, artIcon(QStringLiteral("session-group")));
    root->setData(0, Qt::UserRole, SessionStore::savedRoot());
    m_folders->setCurrentItem(root);
    addFolders(root, SessionStore::savedRoot());
    m_folders->expandAll();
    m_folderId = m_folders->currentItem()->data(0, Qt::UserRole).toString();
}

void SaveSessionDialog::addFolders(QTreeWidgetItem* parent, const QString& parentId)
{
    for (const SessionNode& node : m_store.children(parentId)) {
        if (!node.isFolder) {
            continue;
        }
        auto* item = new QTreeWidgetItem(parent, {node.name});
        item->setIcon(0, artIcon(QStringLiteral("session-group")));
        item->setData(0, Qt::UserRole, node.id);
        if (node.id == m_folderId) {
            m_folders->setCurrentItem(item);
        }
        addFolders(item, node.id);
    }
}

void SaveSessionDialog::addFolder()
{
    const QString name = QInputDialog::getText(this, tr("New Folder"), tr("Folder name:")).trimmed();
    if (name.isEmpty()) {
        return;
    }
    if (const QString id = m_store.addFolder(m_folderId, name); !id.isEmpty()) {
        m_folderId = id;
        fill();
    }
}

QString SaveSessionDialog::name() const
{
    return m_name->text().trimmed();
}

QString SaveSessionDialog::folderId() const
{
    return m_folderId;
}

QString SaveSessionDialog::existingId() const
{
    for (const SessionNode& node : m_store.children(m_folderId)) {
        if (!node.isFolder && node.record.name == name()) {
            return node.id;
        }
    }
    return {};
}

void SaveSessionDialog::accept()
{
    const QString id = existingId();
    if (!id.isEmpty() && m_store.node(id).record.locked) {
        QMessageBox::warning(this, windowTitle(), tr("The session \"%1\" is locked. Pick another name.").arg(name()));
        return;
    }
    if (!id.isEmpty()
        && QMessageBox::question(this, windowTitle(), tr("Replace the session \"%1\"?").arg(name()))
               != QMessageBox::Yes) {
        return;
    }
    QDialog::accept();
}

} // namespace chrono_compare
