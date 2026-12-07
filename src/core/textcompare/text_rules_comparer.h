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
#include "formats/file_format_list.h"
#include "textcompare/text_session_settings.h"

#include <functional>
#include <memory>

// --- Version ------------------------------------------------------------
// text_rules_comparer.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// Compares files of a folder as a Text Compare session with these settings
// would. The formats are asked for each pair, on the thread that compares.
using FileFormatFinderSource = std::function<std::shared_ptr<const FileFormatFinder>()>;

std::shared_ptr<const folders::RulesComparer> makeTextRulesComparer(FileFormatFinderSource formats,
                                                                    const TextSessionSettings& settings = {});

} // namespace chrono_compare
