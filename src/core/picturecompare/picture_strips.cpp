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

#include "picturecompare/picture_strips.h"

#include <QtConcurrentMap>

#include <algorithm>
#include <vector>

// --- Version ------------------------------------------------------------
// picture_strips.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr int stripRows = 32;

} // namespace

bool forEachPictureStrip(int rows, const PictureCancelled& isCancelled,
                         const std::function<void(int, int)>& work)
{
    const auto stopped = [&isCancelled] { return isCancelled && isCancelled(); };
    std::vector<int> strips;
    for (int first = 0; first < rows; first += stripRows) {
        strips.push_back(first);
    }
    const auto one = [&](int first) {
        if (!stopped()) {
            work(first, std::min(rows, first + stripRows));
        }
    };
    if (strips.size() <= 4) {
        std::ranges::for_each(strips, one);
    } else {
        QtConcurrent::blockingMap(strips, one);
    }
    return !stopped();
}

} // namespace chrono_compare
