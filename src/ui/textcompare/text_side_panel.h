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

#include "text/text_pane.h"
#include "textcompare/text_file_side.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QMenu;
class QProgressBar;
class QPushButton;
class QToolButton;

// --- Version ------------------------------------------------------------
// text_side_panel.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Shared with Text Merge
// v0.0.12: Initial release

namespace chrono_compare {

// What lies over a pane without a text: that it is being read, or why it is not.
class PaneOverlay : public QWidget
{
    Q_OBJECT

public:
    // Covers the widget and follows its size.
    explicit PaneOverlay(QWidget* covered);

    void showProgress(const QString& text, int percent);
    void showMessage(const QString& text);

signals:
    void cancelClicked();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void place();

    QWidget* m_covered;
    QLabel* m_label;
    QProgressBar* m_bar;
    QPushButton* m_cancel;
};

// One side of a Text Compare view: the path bar, what is told about the file,
// and the pane.
class TextSidePanel : public QWidget
{
    Q_OBJECT

public:
    TextSidePanel(TextFileSide& side, TextRowModel& rows, QWidget* parent = nullptr);

    TextPane& pane() const { return *m_pane; }
    PaneOverlay& overlay() const { return *m_overlay; }
    void setHistory(const QStringList& paths);
    void setInfoVisible(bool visible);
    void setSaveVisible(bool visible);
    void setPlaceholder(const QString& text);
    // The path bar and what is told about the file, to stand somewhere else.
    QWidget* takeBars();
    void showFile();

signals:
    void pathEntered(const QString& path);
    void openClicked();
    void openClipboardClicked();
    void saveClicked();
    void filesDropped(const QStringList& paths);
    void formatMenuAboutToShow(QMenu* menu);
    void encodingMenuAboutToShow(QMenu* menu);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* buildPathBar();
    QWidget* buildInfo();

    TextFileSide& m_side;
    QWidget* m_bars = nullptr;
    QComboBox* m_path = nullptr;
    QToolButton* m_open = nullptr;
    QToolButton* m_save = nullptr;
    QWidget* m_info = nullptr;
    QLabel* m_stamp = nullptr;
    QLabel* m_size = nullptr;
    QToolButton* m_format = nullptr;
    QToolButton* m_encoding = nullptr;
    QLabel* m_ending = nullptr;
    TextPane* m_pane;
    PaneOverlay* m_overlay;
};

} // namespace chrono_compare
