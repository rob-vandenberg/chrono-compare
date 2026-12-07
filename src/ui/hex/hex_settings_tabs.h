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

#include "hex/hex_settings.h"
#include "sessions/session_settings_tabs.h"

// --- Version ------------------------------------------------------------
// hex_settings_tabs.h 0.0.14

// --- Version history ----------------------------------------------------
// v0.0.14: The tabs every session type has
// v0.0.11: Initial release

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;

namespace chrono_compare {

class HexSpecsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit HexSpecsTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Specs"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;
    bool isSpecs() const override { return true; }

private:
    void browse(QLineEdit* edit);

    QLineEdit* m_left;
    QLineEdit* m_right;
    QCheckBox* m_leftDisabled;
    QCheckBox* m_rightDisabled;
    QPlainTextEdit* m_description;
};

class HexFormatTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit HexFormatTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Format"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    QComboBox* m_left;
    QComboBox* m_right;
    QCheckBox* m_same;
};

class HexComparisonTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit HexComparisonTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Comparison"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    QButtonGroup* m_alignment;
    QSpinBox* m_memoryLimit;
};

// All of them, in their order.
QList<SessionSettingsTab*> createHexSettingsTabs();

HexSettings hexSettingsOf(const SessionRecord& record);
void storeHexSettings(SessionRecord& record, const HexSettings& settings);

} // namespace chrono_compare
