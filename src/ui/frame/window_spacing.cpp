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

#include "window_spacing.h"

#include "settings/program_scale.h"

#include <QBoxLayout>
#include <QSpacerItem>

#include <algorithm>

// --- Version ------------------------------------------------------------
// window_spacing.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release

namespace chrono_compare {

namespace {

constexpr int edge = 12;          // pixels at 100%, on all four sides
constexpr int aboveButtons = 24; // pixels at 100%, above the row of buttons

} // namespace

void applySpacingStandard(QBoxLayout* windowLayout)
{
    // Before the last item (the buttons): room that makes 24 together with the layout's own spacing, which Qt puts on
    // one side of a spacer only.
    auto* room = new QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed);
    windowLayout->insertSpacerItem(windowLayout->count() - 1, room);
    whenScaled(windowLayout, [windowLayout, room] {
        const int margin = scaledSize(edge);
        windowLayout->setContentsMargins(margin, margin, margin, margin);
        room->changeSize(0, std::max(0, scaledSize(aboveButtons) - std::max(windowLayout->spacing(), 0)),
                         QSizePolicy::Minimum, QSizePolicy::Fixed);
        windowLayout->invalidate();
    });
}

} // namespace chrono_compare
