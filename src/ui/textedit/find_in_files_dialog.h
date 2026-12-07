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

#include "textsearch/find_in_files.h"

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSettings;
class QTreeWidget;
class QTreeWidgetItem;

// --- Version ------------------------------------------------------------
// find_in_files_dialog.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

class PathEdit;

// Searches files for a text and lists the lines that were found.
class FindInFilesDialog : public QDialog
{
    Q_OBJECT

public:
    // The settings outlive the dialog.
    explicit FindInFilesDialog(QSettings& settings, QWidget* parent = nullptr);

    // What the search starts with; empty keeps what was there.
    void prepare(const QString& text, const QString& folder);
    QTreeWidget* results() const { return m_results; }
    // Starts the search, or stops the one that runs.
    void startOrStop();

signals:
    void lineChosen(const QString& path, int line, int column);

private:
    FindInFilesRequest request() const;
    void addLines(const QList<FoundLine>& lines);
    void showFinished(int searched, int unreadable, bool limitReached);
    void choose(const QTreeWidgetItem* item);

    QSettings& m_settings;
    FindInFiles m_search;
    QLineEdit* m_text;
    PathEdit* m_folder;
    QLineEdit* m_mask;
    QCheckBox* m_matchCase;
    QCheckBox* m_wholeWords;
    QCheckBox* m_regularExpression;
    QCheckBox* m_subfolders;
    QTreeWidget* m_results;
    QLabel* m_message;
    QPushButton* m_find;
    int m_lines = 0;
    bool m_stopped = false;
    bool m_folderNotReadable = false;
};

} // namespace chrono_compare
