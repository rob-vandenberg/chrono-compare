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

#include "folders/folder_settings.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// other_filter_dialog.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QCheckBox;
class QComboBox;
class QDateTimeEdit;
class QDialogButtonBox;
class QLineEdit;
class QSpinBox;
class QStackedWidget;

namespace chrono_compare {

// "Exclude files older than 30 days"
QString describeOtherFilter(const folders::OtherFilter& filter);

// Edits one other filter.
class OtherFilterDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OtherFilterDialog(const folders::OtherFilter& filter, QWidget* parent = nullptr);

    folders::OtherFilter filter() const;

private:
    QWidget* createDatePage(const folders::OtherFilter& filter);
    QWidget* createSizePage(const folders::OtherFilter& filter);
    QWidget* createTextPage(const folders::OtherFilter& filter);
    QWidget* createTypePage(const folders::OtherFilter& filter);
    folders::OtherFilter::Kind kind() const;
    void update();

    QComboBox* m_kind;
    QStackedWidget* m_pages;
    QCheckBox* m_daysAgo = nullptr;
    QSpinBox* m_days = nullptr;
    QDateTimeEdit* m_date = nullptr;
    QSpinBox* m_size = nullptr;
    QComboBox* m_sizeUnit = nullptr;
    QLineEdit* m_text = nullptr;
    QCheckBox* m_matchCase = nullptr;
    QCheckBox* m_wholeWords = nullptr;
    QCheckBox* m_regularExpression = nullptr;
    QComboBox* m_type = nullptr;
    QDialogButtonBox* m_buttons;
};

} // namespace chrono_compare
