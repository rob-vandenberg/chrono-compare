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

#include <functional>

// --- Version ------------------------------------------------------------
// translated_texts.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: texts that follow a change of language

class QWidget;

namespace chrono_compare {

// Sets texts now, and again whenever the language changes, for as long as the owner lives. The owner is the widget
// the texts belong to, or one that lives as long as they do.
void showTranslated(QWidget* owner, std::function<void()> setTexts);

} // namespace chrono_compare
