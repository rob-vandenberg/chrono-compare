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

#include "formats/grammar.h"

// --- Version ------------------------------------------------------------
// built_in_grammars.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// The grammars that come with the program, written from the definitions of
// the languages themselves.
Grammar cGrammar();
Grammar cSharpGrammar();
Grammar javaGrammar();
Grammar javaScriptGrammar();
Grammar phpGrammar();
Grammar cssGrammar();
Grammar sqlGrammar();
Grammar pythonGrammar();
Grammar perlGrammar();
Grammar rubyGrammar();
Grammar shellGrammar();
Grammar batchGrammar();
Grammar cmakeGrammar();
Grammar makeGrammar();
Grammar pascalGrammar();
Grammar pascalFormGrammar();
Grammar visualBasicGrammar();
Grammar cobolGrammar();
Grammar htmlGrammar();
Grammar xmlGrammar();
Grammar iniGrammar();
Grammar jsonGrammar();
Grammar yamlGrammar();
Grammar markdownGrammar();

} // namespace chrono_compare
