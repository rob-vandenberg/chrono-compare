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

#include "formats/format_page.h"

// --- Version ------------------------------------------------------------
// format_conversion_page.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

class QCheckBox;
class QComboBox;
class QSpinBox;

namespace chrono_compare {

class FormatCommandLineEdit;

// How files are loaded and saved.
class FormatConversionPage : public FormatPage
{
    Q_OBJECT

public:
    explicit FormatConversionPage(FileFormatKind kind, QWidget* parent = nullptr);

    QString title() const override;
    void store(FileFormat& format) const override;

protected:
    void display(const FileFormat& format) override;

private:
    void updateEnabled();
    void showEncoding(const QString& encoding);

    QComboBox* m_method;
    FormatCommandLineEdit* m_loading;
    QCheckBox* m_disableEditing;
    FormatCommandLineEdit* m_saving;
    QList<QWidget*> m_loadingWidgets;
    QList<QWidget*> m_savingWidgets;
    // Text and table formats
    QComboBox* m_encoding = nullptr;
    QCheckBox* m_controlZ = nullptr;
    // Text formats
    QSpinBox* m_lineLimit = nullptr;
    QCheckBox* m_trim = nullptr;
    QCheckBox* m_toTabs = nullptr;
};

} // namespace chrono_compare
