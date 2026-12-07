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

#include "home/session_tree.h"

#include "frame/command_icon.h"
#include "home/session_tree_model.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QAction>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QSet>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// session_tree.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.9: Shared sessions
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

template <typename Visit>
void visitAll(const QAbstractItemModel& model, const QModelIndex& parent, const Visit& visit)
{
    for (int row = 0; row < model.rowCount(parent); ++row) {
        const QModelIndex index = model.index(row, 0, parent);
        visit(index);
        visitAll(model, index, visit);
    }
}

} // namespace

SessionTree::SessionTree(SessionStore& store, QWidget* parent)
    : QWidget(parent)
    , m_store(store)
    , m_model(new SessionTreeModel(store, this))
    , m_proxy(new QSortFilterProxyModel(this))
    , m_view(new QTreeView)
    , m_add(new QToolButton)
    , m_remove(new QToolButton)
    , m_search(new QLineEdit)
{
    m_proxy->setSourceModel(m_model);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_proxy->setRecursiveFilteringEnabled(true);
    m_proxy->setAutoAcceptChildRows(true);
    m_view->setModel(m_proxy);
    m_view->setHeaderHidden(true);
    m_view->setContextMenuPolicy(Qt::CustomContextMenu);
    m_view->setDragDropMode(QAbstractItemView::DragDrop);
    m_view->setDefaultDropAction(Qt::MoveAction);
    m_view->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_view->header()->setStretchLastSection(false);
    m_view->setExpandsOnDoubleClick(true);

    m_add->setIcon(artIcon(QStringLiteral("command-plus")));
    m_add->setToolTip(tr("New Folder"));
    m_remove->setIcon(artIcon(QStringLiteral("command-minus")));
    m_remove->setToolTip(tr("Delete"));
    m_search->setPlaceholderText(tr("Search"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(artIcon(QStringLiteral("command-search")), QLineEdit::LeadingPosition);

    auto* title = new QLabel(tr("Sessions"));
    whenScaled(title, [title] { title->setMargin(scaledSize(7)); });
    auto* bottom = new QHBoxLayout;
    setScaledMargins(bottom, {6, 6, 6, 6});
    bottom->addWidget(m_add);
    bottom->addWidget(m_remove);
    bottom->addWidget(m_search);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(title);
    layout->addWidget(m_view);
    layout->addLayout(bottom);

    auto* removeAction = new QAction(tr("Delete"), m_view);
    removeAction->setShortcut(QKeySequence::Delete);
    removeAction->setShortcutContext(Qt::WidgetShortcut);
    m_view->addAction(removeAction);

    connect(removeAction, &QAction::triggered, this, &SessionTree::removeCurrent);
    connect(m_add, &QToolButton::clicked, this, &SessionTree::addFolder);
    connect(m_remove, &QToolButton::clicked, this, &SessionTree::removeCurrent);
    connect(m_search, &QLineEdit::textChanged, this, &SessionTree::search);
    connect(m_view, &QTreeView::activated, this, &SessionTree::openIndex);
    connect(m_view, &QWidget::customContextMenuRequested, this, &SessionTree::showMenu);
    connect(m_view->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
        updateButtons();
        emit currentChanged();
    });
    connect(&store, &SessionStore::changed, this, &SessionTree::rebuild);
    m_view->expand(m_proxy->index(0, 0));
    m_view->setCurrentIndex(m_proxy->index(0, 0, m_proxy->index(0, 0)));
}

QString SessionTree::currentId() const
{
    return SessionTreeModel::id(m_view->currentIndex());
}

std::optional<SessionRecord> SessionTree::currentRecord() const
{
    const QModelIndex index = m_view->currentIndex();
    return SessionTreeModel::hasRecord(index) ? std::optional(m_model->record(index)) : std::nullopt;
}

QSet<QString> SessionTree::expandedIds() const
{
    QSet<QString> ids;
    visitAll(*m_proxy, {}, [&](const QModelIndex& index) {
        if (m_view->isExpanded(index)) {
            ids.insert(SessionTreeModel::id(index));
        }
    });
    return ids;
}

QModelIndex SessionTree::findId(const QString& id) const
{
    QModelIndex found;
    visitAll(*m_proxy, {}, [&](const QModelIndex& index) {
        if (SessionTreeModel::id(index) == id) {
            found = index;
        }
    });
    return found;
}

void SessionTree::rebuild()
{
    const QSet<QString> expanded = expandedIds();
    const QString current = currentId();
    {
        const QSignalBlocker blocker(m_view->selectionModel());
        m_model->rebuild();
    }
    visitAll(*m_proxy, {}, [&](const QModelIndex& index) {
        m_view->setExpanded(index, expanded.contains(SessionTreeModel::id(index)));
    });
    m_view->setCurrentIndex(findId(current));
    updateButtons();
    emit currentChanged();
}

void SessionTree::search(const QString& text)
{
    const bool wasSearching = !m_proxy->filterRegularExpression().pattern().isEmpty();
    if (!wasSearching) {
        m_expandedBeforeSearch = expandedIds();
    }
    m_proxy->setFilterFixedString(text);
    if (text.isEmpty()) {
        // Back to what was open before.
        visitAll(*m_proxy, {}, [&](const QModelIndex& index) {
            m_view->setExpanded(index, m_expandedBeforeSearch.contains(SessionTreeModel::id(index)));
        });
    } else {
        m_view->expandAll();
    }
}

bool SessionTree::canRemoveCurrent() const
{
    const QModelIndex index = m_view->currentIndex();
    if (!index.isValid()) {
        return false;
    }
    const auto kind = SessionTreeModel::kind(index);
    return kind == SessionTreeModel::Kind::Folder
        || (kind == SessionTreeModel::Kind::Session && !m_model->record(index).locked);
}

void SessionTree::updateButtons()
{
    m_remove->setEnabled(canRemoveCurrent());
}

void SessionTree::openIndex(const QModelIndex& index)
{
    if (SessionTreeModel::hasRecord(index)) {
        emit openRequested(m_model->record(index));
    }
}

void SessionTree::addFolder()
{
    const QString name = QInputDialog::getText(this, tr("New Folder"), tr("Folder name:")).trimmed();
    if (name.isEmpty()) {
        return;
    }
    const QModelIndex index = m_view->currentIndex();
    const bool inside = index.isValid() && SessionTreeModel::kind(index) == SessionTreeModel::Kind::Folder;
    const QString id = m_store.addFolder(inside ? SessionTreeModel::id(index) : SessionStore::savedRoot(), name);
    m_view->setCurrentIndex(findId(id));
}

void SessionTree::renameCurrent()
{
    const QModelIndex index = m_view->currentIndex();
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("Rename"), tr("New name:"), QLineEdit::Normal,
                                               index.data().toString(), &accepted)
                             .trimmed();
    if (accepted && !name.isEmpty()) {
        m_store.rename(currentId(), name);
    }
}

void SessionTree::removeCurrent()
{
    if (!canRemoveCurrent()) {
        return;
    }
    const QModelIndex index = m_view->currentIndex();
    const QString question = SessionTreeModel::kind(index) == SessionTreeModel::Kind::Folder
                               ? tr("Delete the folder \"%1\" with every session in it?")
                               : tr("Delete the session \"%1\"?");
    if (QMessageBox::question(this, tr("Delete"), question.arg(index.data().toString())) == QMessageBox::Yes) {
        m_store.remove(currentId());
    }
}

void SessionTree::showMenu(const QPoint& position)
{
    const QModelIndex index = m_view->indexAt(position);
    QMenu menu(this);
    if (index.isValid()) {
        m_view->setCurrentIndex(index);
        const auto kind = SessionTreeModel::kind(index);
        if (SessionTreeModel::hasRecord(index)) {
            connect(menu.addAction(tr("&Open")), &QAction::triggered, this, [this] {
                openIndex(m_view->currentIndex());
            });
            connect(menu.addAction(tr("&Edit")), &QAction::triggered, this, &SessionTree::editRequested);
            menu.addSeparator();
        }
        if (kind == SessionTreeModel::Kind::Session || kind == SessionTreeModel::Kind::Folder) {
            QAction* remove = menu.addAction(tr("&Delete"));
            remove->setEnabled(canRemoveCurrent());
            connect(remove, &QAction::triggered, this, &SessionTree::removeCurrent);
            QAction* rename = menu.addAction(tr("&Rename"));
            rename->setEnabled(canRemoveCurrent());
            connect(rename, &QAction::triggered, this, &SessionTree::renameCurrent);
        }
        if (kind == SessionTreeModel::Kind::Session && !m_store.isReadOnly(SessionTreeModel::id(index))) {
            const SessionRecord record = m_model->record(index);
            QAction* lock = menu.addAction(tr("&Lock"));
            lock->setCheckable(true);
            lock->setChecked(record.locked);
            connect(lock, &QAction::triggered, this,
                    [this, id = record.storeId](bool locked) { m_store.setLocked(id, locked); });
        }
        menu.addSeparator();
    }
    connect(menu.addAction(tr("&New Folder...")), &QAction::triggered, this, &SessionTree::addFolder);
    menu.exec(m_view->viewport()->mapToGlobal(position));
}

} // namespace chrono_compare
