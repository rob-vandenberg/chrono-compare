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

#include "settings/settings_section.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// settings_window.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QLabel;
class QListWidget;
class QScrollArea;
class QStackedWidget;

namespace chrono_compare {

// The settings: the sections as a list on the left, the fields of the chosen
// one on the right. Everything waits for OK, except the theme and the scale,
// which are seen at once and which Cancel puts back.
class SettingsWindow : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsWindow(const SettingsContext& context, QWidget* parent = nullptr);

    void showSection(const QString& id);
    QString currentSection() const;
    SettingsSection* section(const QString& id) const;
    // Of the section shown.
    void restoreDefaults();

    void accept() override;
    void reject() override;

protected:
    void done(int result) override;
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void fitSidebar();
    void fitToScale();
    void resizeToScale();
    QSize withinScreen(const QSize& size) const;

    const SettingsContext m_context;
    QListWidget* m_sidebar;
    QStackedWidget* m_pages;
    QLabel* m_message;
    QStringList m_ids;
    QList<SettingsSection*> m_sections;
    QSizeF m_sizeAtFullScale; // the person's own, as it is at 100%
    QSize m_givenSize;        // the one given for a scale, which is not the person's
    bool m_fitting = false;
};

} // namespace chrono_compare
