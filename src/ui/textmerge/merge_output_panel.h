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
class QRadioButton;
class QToolButton;

// --- Version ------------------------------------------------------------
// merge_output_panel.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

class ThumbnailWidget;

// The output of a merge: where it goes, the thumbnail and the pane. It can
// stand in a window of its own.
class MergeOutputPanel : public QWidget
{
    Q_OBJECT

public:
    enum class Target { Left, Right, Other };

    MergeOutputPanel(TextFileSide& file, TextRowModel& rows, QWidget* parent = nullptr);

    TextPane& pane() const { return *m_pane; }
    ThumbnailWidget& thumbnail() const { return *m_thumbnail; }
    void setHistory(const QStringList& paths);
    void showTarget(Target target, const QString& path);
    void setSaveEnabled(bool enabled);
    void setTitle(const QString& title);

signals:
    void targetChosen(chrono_compare::MergeOutputPanel::Target target, const QString& path);
    void saveClicked();
    void detachClicked();
    // The window it stands in was closed.
    void closed();

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QRadioButton* m_left;
    QRadioButton* m_right;
    QRadioButton* m_other;
    QComboBox* m_path;
    QToolButton* m_save;
    ThumbnailWidget* m_thumbnail;
    TextPane* m_pane;
};

} // namespace chrono_compare
