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

#include "folders/folder_node.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// folder_path_bar.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.15: For the center and the output of a merge
// v0.0.13: Without the buttons of Folder Compare
// v0.0.10: Initial release

class QComboBox;
class QSettings;
class QToolButton;

namespace chrono_compare {

// The base folder of one side: its path with the earlier ones, and the buttons next to it.
class FolderPathBar : public QWidget
{
    Q_OBJECT

public:
    FolderPathBar(folders::Side side, QSettings& settings, QWidget* parent = nullptr);

    QString path() const;
    // Shows the path and keeps it among the earlier ones.
    void setPath(const QString& path);
    void setHistoryState(bool canGoBack, bool canGoForward);
    void focusPath();
    // Only the path and Browse for Folder.
    void showBrowseOnly(bool withLoad = false);
    // Such a path may be left out.
    void setPlaceholder(const QString& text);
    void setMayBeEmpty(bool mayBeEmpty) { m_mayBeEmpty = mayBeEmpty; }
    bool isEdited() const { return path() != m_shown; }

    // Where the path must end so that the buttons stand against the center, from the left of the bar.
    int buttonsWidth() const;

signals:
    void pathEdited();
    void pathEntered(const QString& path);
    void browseRequested();
    void browseUsingProfileRequested();
    void upRequested();
    void upBothRequested();
    void backRequested();
    void forwardRequested();
    void backMenuRequested(const QPoint& globalPosition);
    void forwardMenuRequested(const QPoint& globalPosition);

private:
    void enter();
    void fillHistory(const QString& path);
    QToolButton* addButton(const QString& icon, const QString& toolTip);

    QSettings& m_settings;
    QComboBox* m_path;
    QToolButton* m_load;
    QToolButton* m_browse = nullptr;
    QToolButton* m_back = nullptr;
    QToolButton* m_forward = nullptr;
    QString m_shown;
    bool m_mayBeEmpty = false;
};

} // namespace chrono_compare
