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

#include "formats/built_in_grammars.h"
#include "formats/grammar_building.h"

// --- Version ------------------------------------------------------------
// grammars_markup.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

using namespace grammar_building;

Grammar htmlGrammar()
{
    return {
        block("Comment", "<!--", "-->"),
        block("Script", "<%", "%>"),
        block("Script", "<?", "?>"),
        expression("Tag", R"(<!doctype\b[^>]*>?|</?[a-z][\w:.-]*|/?>)", Case::Ignored),
        expression("Attribute", R"((?<![\w:@.#*-])[\w:@.#*-]+(?=\s*=\s*["'\w]))", Case::Ignored),
        blockBetween("String", R"x((?<==)"|(?<== )")x", "\""),
        blockBetween("String", R"((?<==)'|(?<== )')", "'"),
        expression("Entity", R"(&(?:\w+|\#\d+|\#x[0-9a-f]+);)", Case::Ignored),
    };
}

Grammar xmlGrammar()
{
    return {
        block("Comment", "<!--", "-->"),
        block("Character Data", "<![CDATA[", "]]>"),
        block("Processing Instruction", "<?", "?>"),
        expression("Declaration", R"(<!\w+[^>\[]*[>\[]?)"),
        expression("Tag", R"(</?[_:\p{L}][\w:.-]*|/?>)"),
        expression("Attribute", R"((?<![\w:.-])[_:\p{L}][\w:.-]*(?=\s*=\s*["']))"),
        blockBetween("String", R"x((?<==)"|(?<== )")x", "\""),
        blockBetween("String", R"((?<==)'|(?<== )')", "'"),
        expression("Entity", R"(&(?:[\w.-]+|\#\d+|\#x[0-9a-fA-F]+);)"),
    };
}

Grammar iniGrammar()
{
    return {
        expression("Comment", R"(^\s*[;#].*|(?<=\s);.*)"),
        expression("Section", R"(^\s*\[[^\]]*\])", Case::Ignored),
        expression("Key", R"(^\s*(?:"[^"]*"|[^=:\[;#"][^=:]*?)(?=\s*[=:]))", Case::Ignored),
        inLine("String", "\"", "\"", "\\"),
        expression("Number", R"((?<![\w.-])-?\d+(?:\.\d+)?(?![\w.]))"),
        words("Operator", "= : ,"),
    };
}

Grammar jsonGrammar()
{
    return {
        expression("Key", R"("(?:\\.|[^"\\])*"(?=\s*:))"),
        inLine("String", "\"", "\"", "\\"),
        words("Keyword", "true false null"),
        expression("Number", R"(-?\b\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)"),
        // Not JSON itself, but configuration files written in it have them.
        toEndOfLine("Comment", "//"),
        block("Comment", "/*", "*/"),
        words("Operator", "{ } [ ] : ,"),
    };
}

Grammar yamlGrammar()
{
    return {
        expression("Comment", R"((?:^|(?<=\s))\#.*)"),
        expression("Document", R"(^(?:---|\.\.\.)(?=\s|$)|^%.*)"),
        expression("Key", R"((?:"(?:\\.|[^"\\])*"|'(?:''|[^'])*'|(?<![^\s{\[,-])[^\s\-?:,\[\]{}#&*!|>'"%@`][^:#,\[\]{}]*?)(?=\s*:(?:\s|$)))"),
        block("String", "\"", "\"", "\\"),
        blockBetween("String", R"((?<![\w])')", "'", "'"),
        expression("Anchor", R"((?<!\S)[&*][^\s,\[\]{}]+)"),
        expression("Type", R"((?<!\S)!\S*)"),
        expression("Keyword", R"((?<![^\s\[{,])(?:true|false|yes|no|on|off|null|~)(?=\s*(?:$|[,\]}#])))", Case::Ignored),
        expression("Number", R"((?<![\w.-])[+-]?(?:0x[0-9a-fA-F]+|0o[0-7]+|\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)(?![\w.:-]))"),
        words("Operator", "- : ? , [ ] { } | >"),
    };
}

Grammar markdownGrammar()
{
    return {
        block("Comment", "<!--", "-->"),
        blockBetween("Code", R"(^\s{0,3}```)", R"(^\s{0,3}```\s*$)"),
        blockBetween("Code", R"(^\s{0,3}~~~)", R"(^\s{0,3}~~~\s*$)"),
        expression("Heading", R"(^\s{0,3}\#{1,6}(?:\s.*|$)|^\s{0,3}(?:=+|-{2,})\s*$)"),
        expression("Quote", R"(^\s{0,3}>+)"),
        expression("List", R"(^\s*(?:[-*+]|\d{1,9}[.)])(?=\s))"),
        expression("Code", R"(``[^`].*?``|`[^`]+`)"),
        expression("Link", R"(!?\[[^\]]*\]\([^)]*\)|!?\[[^\]]+\]\[[^\]]*\]|^\s{0,3}\[[^\]]+\]:.*|<https?://[^>\s]+>|\bhttps?://[^\s<>)]+)"),
        expression("Strong", R"(\*\*(?=\S).+?\*\*|(?<!\w)__(?=\S).+?__(?!\w))"),
        expression("Emphasis", R"(\*(?=[^\s*]).+?\*|(?<!\w)_(?=[^\s_]).+?_(?!\w))"),
        expression("Entity", R"(&(?:\w+|\#\d+|\#x[0-9a-fA-F]+);)"),
        expression("Tag", R"(</?[a-zA-Z][^>]*>)"),
    };
}

} // namespace chrono_compare
