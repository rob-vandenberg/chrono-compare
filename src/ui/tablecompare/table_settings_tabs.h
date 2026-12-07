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

#include "sessions/session_settings_tabs.h"
#include "tablecompare/table_samples.h"

// --- Version ------------------------------------------------------------
// table_settings_tabs.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

class QCheckBox;
class QComboBox;
class QPlainTextEdit;
class QToolButton;

namespace chrono_compare {

class PathEdit;
class TablePairsEditor;
class TableRowsEditor;

// The files.
class TableSpecsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TableSpecsTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Specs"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;
    bool isSpecs() const override { return true; }

private:
    std::array<PathEdit*, 2> m_paths;
    std::array<QCheckBox*, 2> m_disableEditing;
    QPlainTextEdit* m_description;
};

// How the files are read.
class TableFormatTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TableFormatTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Format"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    std::array<QComboBox*, 2> m_formats;
    QCheckBox* m_same;
    std::array<QComboBox*, 2> m_encodings;
};

// Which sheets stand beside each other.
class TableSheetsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TableSheetsTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Sheets"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    TablePairsEditor* m_pairs;
};

// A tab with settings of each comparison sheet.
class TablePerSheetTab : public SessionSettingsTab
{
    Q_OBJECT

protected:
    explicit TablePerSheetTab(QWidget* parent);
    void loadSheets(const SessionRecord& record);
    // What the tab shows goes to the settings, and the other way round.
    virtual void takeSheet() = 0;
    virtual void showSheet() = 0;
    int sheet() const;
    QWidget* sheetRow() const { return m_sheetRow; }
    TableSamples::Sheet sampleOf(int side) const;

    TableSessionSettings m_settings;
    TableSamples m_samples;

private:
    QWidget* m_sheetRow;
    QComboBox* m_sheet;
    QList<TablePair> m_places;
    int m_shown = 0;
};

// Which columns stand beside each other, and how their cells are compared.
class TableColumnsTab : public TablePerSheetTab
{
    Q_OBJECT

public:
    explicit TableColumnsTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Columns"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    void takeSheet() override;
    void showSheet() override;
    void showHandling();
    void editColumn(int row);
    void editDefault();

    TablePairsEditor* m_pairs;
    QToolButton* m_edit;
};

// How the rows are put beside each other.
class TableRowsTab : public TablePerSheetTab
{
    Q_OBJECT

public:
    explicit TableRowsTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Rows"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    void takeSheet() override;
    void showSheet() override;
    void editDefault();

    QCheckBox* m_useDefault;
    TableRowsEditor* m_rows;
};

// All of them, in their order.
QList<SessionSettingsTab*> createTableSettingsTabs();

} // namespace chrono_compare
