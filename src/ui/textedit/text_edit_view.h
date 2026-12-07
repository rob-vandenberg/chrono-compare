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

#include "frame/session_view.h"
#include "text/text_finder.h"
#include "text/text_view_options.h"
#include "textcompare/text_file_side.h"
#include "textcompare/text_session_settings.h"
#include "textcompare/text_view_state.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>

// --- Version ------------------------------------------------------------
// text_edit_view.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

class FindInFilesDialog;
class FindPanel;
class GrammarSyntaxSource;
class LineRowModel;
class MessageStrip;
class SyntaxRefresher;
class TextPane;
class TextSidePanel;

// The Text Edit view: one file in an editor.
class TextEditView : public SessionView
{
    Q_OBJECT

public:
    explicit TextEditView(FrameServices& services, QWidget* parent = nullptr);
    ~TextEditView() override;

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    QString title() const override;
    QList<StatusText> statusTexts() const override;
    bool isModified() const override { return m_file->isModified(); }

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    TextFileSide& file() const { return *m_file; }
    TextPane& pane() const;
    // Once the file is read.
    void goToLine(int line, int column);

protected:
    CloseAnswer saveBeforeClose() override;
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    void buildPane();
    void applyOptions();
    void applyColors();
    void applyState();
    void showFileState();
    void announce();
    void load();
    void openPath(const QString& path);
    void afterSaving(const std::function<void()>& then);
    void save();
    void saved();
    void browse();
    void onChangedOnDisk(bool deleted);
    void fillFormatMenu(QMenu& menu);
    void fillEncodingMenu(QMenu& menu);
    void readAs(const TextSessionSettings& settings);
    bool runFileCommand(const QString& id);
    bool runSearchCommand(const QString& id);
    bool runViewCommand(const QString& id, bool checked);
    void findInFiles();

    TextFileSide* m_file;
    LineRowModel* m_rows;
    GrammarSyntaxSource* m_syntax;
    SyntaxRefresher* m_refresher;
    TextSidePanel* m_panel;
    TextFinder* m_finder;
    FindPanel* m_findPanel;
    MessageStrip* m_message;
    QPointer<FindInFilesDialog> m_findInFiles;
    QString m_path;
    TextSessionSettings m_settings;
    TextEditingOptions m_options;
    TextViewState m_state;
    bool m_waitingForFormats = false;
    std::optional<TextPosition> m_goTo;
    QElapsedTimer m_loadTime;
    double m_loadSeconds = -1;
    QTimer m_diskTimer;
    QTimer m_announceTimer;
};

} // namespace chrono_compare
