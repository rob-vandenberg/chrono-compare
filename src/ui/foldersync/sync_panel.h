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

#include "foldersync/sync_plan.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QSettings;
class QToolButton;

// --- Version ------------------------------------------------------------
// sync_panel.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

// Above the preview: the operations, the filters, what is going to happen, and Sync Now.
class SyncPanel : public QWidget
{
    Q_OBJECT

public:
    explicit SyncPanel(QSettings& settings, QWidget* parent = nullptr);

    // What is in force.
    void showSettings(const foldersync::SyncRules& rules, const QString& filters);
    void showTotals(const QStringList& texts);
    void setSyncEnabled(bool enabled);
    // Edits that are not accepted yet, here or in the paths.
    void setPending(bool pending);

    bool isEdited() const;
    // Custom when the rules stay as they are.
    foldersync::SyncPreset preset() const;
    QString filters() const;

signals:
    void edited();
    void accepted();
    void cancelled();
    void rulesRequested();
    void filtersRequested();
    void syncRequested();

private:
    void showDescription();

    QSettings& m_settings;
    QComboBox* m_operations;
    QComboBox* m_filters;
    QLabel* m_description;
    QLabel* m_totals;
    QPushButton* m_accept;
    QPushButton* m_cancel;
    QPushButton* m_sync;
    foldersync::SyncPreset m_shownPreset = foldersync::SyncPreset::Custom;
    QString m_shownFilters;
};

} // namespace chrono_compare
