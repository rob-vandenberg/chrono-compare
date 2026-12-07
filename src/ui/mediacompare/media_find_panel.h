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

#include <QWidget>

// --- Version ------------------------------------------------------------
// media_find_panel.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

class QCheckBox;
class QComboBox;
class QLabel;

namespace chrono_compare {

struct MediaFindRequest
{
    QString text{};
    bool matchCase = false;
    bool wrap = true;
    bool left = true; // the sides that are searched
    bool right = true;
};

// The panel at the bottom that finds text in the names and the values.
class MediaFindPanel : public QWidget
{
    Q_OBJECT

public:
    explicit MediaFindPanel(QWidget* parent = nullptr);

    void open();
    MediaFindRequest request() const;
    void setText(const QString& text);
    void showMessage(const QString& text);
    QString messageText() const;

signals:
    void findRequested(bool forward);
    void closed(); // the focus goes back to the items

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    void search(bool forward);
    void closePanel();

    QComboBox* m_find;
    QCheckBox* m_matchCase;
    QCheckBox* m_wrap;
    QCheckBox* m_left;
    QCheckBox* m_right;
    QCheckBox* m_closeAutomatically;
    QLabel* m_message;
};

} // namespace chrono_compare
