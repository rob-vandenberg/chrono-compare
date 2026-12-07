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

#include <QPointer>
#include <QWidget>

// --- Version ------------------------------------------------------------
// line_ruler.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

class TextPane;

// The columns of the pane below it.
class LineRuler : public QWidget
{
    Q_OBJECT

public:
    explicit LineRuler(QWidget* parent = nullptr);

    void setPane(TextPane* pane);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QPointer<TextPane> m_pane;
};

} // namespace chrono_compare
