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

#include "files/file_error.h"
#include "formats/file_format_list.h"

#include <QDialog>
#include <QHash>
#include <QThreadPool>

#include <functional>

// --- Version ------------------------------------------------------------
// file_formats_dialog.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

class QPushButton;
class QStackedWidget;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace chrono_compare {

class FormatSettingsView;

// The File Formats window: the list of all formats and the settings of the
// chosen one. Changes of the list are saved at once, changes of the settings
// with the Save button.
class FileFormatsDialog : public QDialog
{
    Q_OBJECT

public:
    // Called in a thread of its own, never twice at the same time.
    using SaveFormats = std::function<FileError(const FileFormatList&)>;

    FileFormatsDialog(const FileFormatList& formats, SaveFormats save, QWidget* parent = nullptr);
    ~FileFormatsDialog() override;

    const FileFormatList& formats() const { return m_formats; }
    void selectFormat(const QString& id);
    // For the Edit Grammar button of a session.
    void selectGrammar(const QString& id);

    void reject() override;

signals:
    // The formats the program works with from now on.
    void formatsChanged(const chrono_compare::FileFormatList& formats);

private:
    void buildList();
    void showList();
    void colorList();
    void currentChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous);
    void showCurrent();
    void updateButtons();
    qsizetype currentIndex() const;
    FormatSettingsView* viewOf(FileFormatKind kind);
    // Asks about changes that are not saved; false when the person stays with them.
    bool leaveCurrent();
    void listChanged();

    void addFormat(FileFormatKind kind);
    void insertCopy(const FileFormat& source, const QString& name);
    void copyCurrent();
    void renameCurrent();
    void removeCurrent();
    void moveCurrent(int by);
    void itemEdited(QTreeWidgetItem* item, int column);
    void restoreCurrent();
    void saveCurrent();
    void saveCurrentAs();
    void cancelCurrent();

    FileFormatList m_formats;
    SaveFormats m_save;
    QThreadPool m_saver; // one thread: what is saved last stays
    int m_saving = 0;
    bool m_closing = false;
    bool m_modified = false;
    bool m_showing = false;

    QTreeWidget* m_list;
    QToolButton* m_remove;
    QToolButton* m_up;
    QToolButton* m_down;
    QStackedWidget* m_stack;
    QHash<int, FormatSettingsView*> m_views;
    QPushButton* m_factory;
    QPushButton* m_saveButton;
    QPushButton* m_saveAs;
    QPushButton* m_cancel;
    QPushButton* m_close;
};

} // namespace chrono_compare
