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

#pragma once

#include "frame/session_store.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// session_tree.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

class QLineEdit;
class QModelIndex;
class QSortFilterProxyModel;
class QToolButton;
class QTreeView;

namespace chrono_compare {

class SessionTreeModel;

// The sessions at the left of the Home view, with their search and menu.
class SessionTree : public QWidget
{
    Q_OBJECT

public:
    explicit SessionTree(SessionStore& store, QWidget* parent = nullptr);

    // The selected session or defaults.
    std::optional<SessionRecord> currentRecord() const;
    QTreeView* view() const { return m_view; }
    QLineEdit* searchEdit() const { return m_search; }

signals:
    void currentChanged();
    void openRequested(const chrono_compare::SessionRecord& record);
    void editRequested();

private:
    void rebuild();
    void search(const QString& text);
    void showMenu(const QPoint& position);
    void addFolder();
    void renameCurrent();
    void removeCurrent();
    void openIndex(const QModelIndex& index);
    QString currentId() const;
    bool canRemoveCurrent() const;
    void updateButtons();
    QSet<QString> expandedIds() const;
    QModelIndex findId(const QString& id) const;

    SessionStore& m_store;
    SessionTreeModel* m_model;
    QSortFilterProxyModel* m_proxy;
    QTreeView* m_view;
    QToolButton* m_add;
    QToolButton* m_remove;
    QLineEdit* m_search;
    QSet<QString> m_expandedBeforeSearch;
};

} // namespace chrono_compare
