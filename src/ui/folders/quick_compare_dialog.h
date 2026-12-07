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

#include "folders/content_tests.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// quick_compare_dialog.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QLabel;
class QRadioButton;

namespace chrono_compare {

// Compares two files and says what came out, without opening them.
class QuickCompareDialog : public QDialog
{
    Q_OBJECT

public:
    QuickCompareDialog(const folders::ContentFile& first, const QString& firstName,
                       const folders::ContentFile& second, const QString& secondName,
                       folders::ContentMethod method, std::shared_ptr<const folders::RulesComparer> rules,
                       QWidget* parent = nullptr);
    ~QuickCompareDialog() override;

    QString resultText() const;

signals:
    void compared();

private:
    folders::ContentMethod method() const;
    void compare();

    folders::ContentFile m_first;
    folders::ContentFile m_second;
    std::shared_ptr<const folders::RulesComparer> m_rules;
    std::shared_ptr<folders::JobToken> m_token;
    QRadioButton* m_crc;
    QRadioButton* m_binary;
    QRadioButton* m_rulesBased;
    QLabel* m_result;
};

} // namespace chrono_compare
