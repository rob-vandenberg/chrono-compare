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
// grammars_scripts.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

using namespace grammar_building;

namespace {

constexpr const char* operators = "{ } ( ) [ ] . , : ; ! ? | & + - / * % = > < ^ ~ @";

} // namespace

Grammar pythonGrammar()
{
    return {
        toEndOfLine("Comment", "#"),
        blockBetween("String", R"((?:\b(?:[rR][bBfF]?|[bBfF][rR]?|[uU]))?""")", R"(""")", "\\"),
        blockBetween("String", R"((?:\b(?:[rR][bBfF]?|[bBfF][rR]?|[uU]))?''')", R"(''')", "\\"),
        inLine("String", "\"", "\"", "\\"),
        inLine("String", "'", "'", "\\"),
        expression("Decorator", R"(^\s*@[_\p{L}][\w.]*)"),
        words("Keyword",
              "False None True and as assert async await break case class continue def del elif else except finally for "
              "from global if import in is lambda match nonlocal not or pass raise return try type while with yield"),
        expression("Identifier", R"([_\p{L}]\w*)"),
        expression(
            "Number",
            R"(\b0[xX][0-9a-fA-F_]+|\b0[oO][0-7_]+|\b0[bB][01_]+|(?:\b\d[\d_]*(?:\.[\d_]*)?|\.\d[\d_]*)(?:[eE][+-]?\d+)?[jJ]?)"),
        words("Operator", operators),
    };
}

Grammar perlGrammar()
{
    return {
        blockBetween("Comment", R"(^=(?:pod|head\d|over|item|back|begin|end|for|encoding)\b)", R"(^=cut\b.*)"),
        blockBetween("Comment", R"(^__(?:END|DATA)__$)", R"((?!))"),
        expression("Variable", R"([$@%&]\#?(?:\{\^?\w+\}|[_\p{L}][\w:']*|\d+)|\$[&`'+!@/\\,;.])"),
        words("Keyword",
              "and bless chomp chop close cmp continue default defined delete die do each else elsif eq eval exists exit "
              "for foreach ge given goto grep gt if join keys last lc le length local lt map my ne next no not open or "
              "our package pop print printf push redo ref require return reverse say shift sort splice split sprintf "
              "state sub substr tie uc undef unless unshift untie until use values wantarray warn when while x xor"),
        expression("Regular Expression",
                   R"((?:(?<=[=!]~)|(?<=[=!]~ ))(?:m|qr)?/(?:\\.|[^/\\])*/[a-z]*|\b(?:s|tr|y)/(?:\\.|[^/\\])*/(?:\\.|[^/\\])*/[a-z]*)"),
        expression("String", R"(\bq[qwx]?\([^)]*\)|\bq[qwx]?\{[^}]*\}|\bq[qwx]?\[[^\]]*\]|\bq[qwx]?/[^/]*/)"),
        expression("Identifier", R"([_\p{L}]\w*)"),
        expression("Number", R"(\b0[xX][0-9a-fA-F_]+|\b0[bB][01_]+|(?:\b\d[\d_]*(?:\.\d[\d_]*)?|\.\d[\d_]*)(?:[eE][+-]?\d+)?)"),
        block("String", "\"", "\"", "\\"),
        block("String", "'", "'", "\\"),
        inLine("String", "`", "`", "\\"),
        toEndOfLine("Comment", "#"),
        words("Operator", operators),
    };
}

Grammar rubyGrammar()
{
    return {
        blockBetween("Comment", R"(^=begin\b)", R"(^=end\b.*)"),
        blockBetween("Comment", R"(^__END__$)", R"((?!))"),
        words("Keyword",
              "BEGIN END __ENCODING__ __FILE__ __LINE__ alias and begin break case class def defined? do else elsif end "
              "ensure false for if in module next nil not or redo rescue retry return self super then true undef unless "
              "until when while yield"),
        expression("Variable", R"((?:@@?|\$)[_\p{L}]\w*|\$[0-9~*$?!@/\\;,.=:&`'+"<>])"),
        expression("Symbol", R"((?<!:):[_\p{L}]\w*[?!=]?|[_\p{L}]\w*:(?=\s))"),
        expression("Regular Expression",
                   R"((?<=[(=,~!&|?{};]|[(=,~!&|?{};] |^)/(?:\\.|[^/\\])+/[a-z]*)"),
        expression("String", R"(%[qQwWiI]?\([^)]*\)|%[qQwWiI]?\{[^}]*\}|%[qQwWiI]?\[[^\]]*\])"),
        expression("Identifier", R"([_\p{L}]\w*[?!]?)"),
        expression("Number", R"(\b0[xX][0-9a-fA-F_]+|\b0[bB][01_]+|\b\d[\d_]*(?:\.\d[\d_]*)?(?:[eE][+-]?\d+)?)"),
        block("String", "\"", "\"", "\\"),
        block("String", "'", "'", "\\"),
        inLine("String", "`", "`", "\\"),
        toEndOfLine("Comment", "#"),
        words("Operator", operators),
    };
}

Grammar shellGrammar()
{
    return {
        expression("Comment", R"((?:^|(?<=[\s;&|()]))\#.*)"),
        expression("Variable", R"(\$(?:\{[^}]*\}|\w+|[@*#?$!-])|\b[_a-zA-Z]\w*(?=\+?=))"),
        block("String", "'", "'"),
        block("String", "\"", "\"", "\\"),
        block("String", "`", "`", "\\"),
        expression("Keyword",
                   R"((?<![\w.-])(?:alias|break|case|cd|continue|declare|do|done|echo|elif|else|esac|eval|exec|exit|export|false|fi|for|function|getopts|if|in|let|local|printf|pwd|read|readonly|return|select|set|shift|source|test|then|time|trap|true|type|typeset|ulimit|umask|unalias|unset|until|wait|while)(?![\w.-]))"),
        expression("Identifier", R"([_\p{L}][\w-]*)"),
        expression("Number", R"(\b\d+\b)"),
        words("Operator", "{ } ( ) [ ] ; ! | & = > < * ? ~"),
    };
}

Grammar batchGrammar()
{
    return {
        expression("Comment", R"(^\s*@?rem(?:[\s.:,;=/].*|$)|^\s*::.*|&\s*rem\s.*)", Case::Ignored),
        expression("Label", R"(^\s*:[^:\s]\S*)", Case::Ignored),
        expression("Variable", R"(%~?[a-z]*\d|%%~?[a-z$:]*[a-z]|%\*|%[^%\s=]+%|![^!\s]+!)", Case::Ignored),
        inLine("String", "\"", "\""),
        expression("Keyword",
                   R"((?<![\w.-])(?:assoc|attrib|break|call|cd|chcp|chdir|choice|cls|cmd|color|copy|date|defined|del|dir|do|echo|else|endlocal|equ|erase|errorlevel|exist|exit|for|ftype|geq|goto|gtr|if|in|leq|lss|md|mkdir|mklink|move|neq|not|nul|path|pause|popd|prompt|pushd|rd|ren|rename|rmdir|set|setlocal|shift|start|time|title|type|ver|verify|vol)(?![\w.-]))",
                   Case::Ignored),
        expression("Identifier", R"([_\p{L}][\w-]*)", Case::Ignored),
        expression("Number", R"(\b\d+\b)"),
        words("Operator", "@ ( ) & | = > < ! ^ * ? , ;"),
    };
}

Grammar cmakeGrammar()
{
    return {
        blockBetween("Comment", R"(\#\[\[)", R"(\]\])"),
        toEndOfLine("Comment", "#"),
        blockBetween("String", R"(\[\[)", R"(\]\])"),
        block("String", "\"", "\"", "\\"),
        expression("Variable", R"(\$(?:ENV|CACHE)?\{[^}]*\}|\$<[^>\s]*>)"),
        expression("Keyword", R"(\b[_a-z]\w*(?=\s*\())", Case::Ignored),
        expression("Identifier", R"([_\p{L}][\w-]*)"),
        expression("Number", R"(\b\d+(?:\.\d+)*\b)"),
        words("Operator", "( ) ; ="),
    };
}

Grammar makeGrammar()
{
    return {
        expression("Comment", R"((?<!\\)\#.*)"),
        expression("Variable", R"(\$(?:\([^()]*\)|\{[^}]*\}|[@<^+?*%|$])|^\s*[\w.-]+(?=\s*(?:::?|[+?!])?=))"),
        expression("Target", R"(^[^\s:=#][^:=#]*(?=::?(?!=)))"),
        inLine("String", "\"", "\"", "\\"),
        inLine("String", "'", "'"),
        expression("Keyword",
                   R"(^\s*-?(?:define|else|endef|endif|export|ifdef|ifeq|ifndef|ifneq|include|override|private|sinclude|undefine|unexport|vpath)\b)"),
        expression("Identifier", R"([_\p{L}][\w-]*)"),
        expression("Number", R"(\b\d+\b)"),
        words("Operator", "( ) { } ; : = + ? | & > < @"),
    };
}

} // namespace chrono_compare
