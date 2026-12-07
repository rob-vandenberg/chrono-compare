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

#include "hex/hex_pane.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// hex_side_panel.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

class QComboBox;
class QLabel;
class QToolButton;

namespace chrono_compare {

// One side: the path, what is known of the file, and its bytes.
class HexSidePanel : public QWidget
{
    Q_OBJECT

public:
    HexSidePanel(HexSide side, HexSession& session, HexCursor& cursor, HexEditor& editor, QWidget* parent = nullptr);

    HexPane* pane() const { return m_pane; }
    QComboBox* pathBox() const { return m_path; }
    QString infoText() const;
    void setOptions(const HexViewOptions& options);
    void setRecentPaths(const QStringList& paths);

signals:
    void pathEntered(const QString& path);
    void openRequested();
    void saveRequested();
    void formatChosen(const QString& id);

private:
    void enterPath();
    void showSide();
    void fillFormats();

    const HexSide m_side;
    HexSession& m_session;
    QComboBox* m_path;
    QToolButton* m_open;
    QToolButton* m_save;
    QWidget* m_infoBar;
    QLabel* m_date;
    QLabel* m_size;
    QToolButton* m_format;
    QLabel* m_error;
    HexPane* m_pane;
};

} // namespace chrono_compare
