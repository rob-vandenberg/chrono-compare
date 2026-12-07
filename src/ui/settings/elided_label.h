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

#include <QLabel>

// --- Version ------------------------------------------------------------
// elided_label.h 0.4.39

// --- Version history ----------------------------------------------------
// v0.4.39: Initial release

namespace chrono_compare {

// One line of text that ends in "…" when it does not fit, so it never makes its row wider than the room it is given.
class ElidedLabel : public QLabel
{
    Q_OBJECT

public:
    explicit ElidedLabel(const QString& text, QWidget* parent = nullptr);

    QSize minimumSizeHint() const override;

    // The text as it is drawn now: whole, or shortened with "…".
    QString shownText() const;

protected:
    void paintEvent(QPaintEvent* event) override;
};

} // namespace chrono_compare
