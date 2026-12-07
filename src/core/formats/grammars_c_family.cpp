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
// grammars_c_family.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

using namespace grammar_building;

namespace {

constexpr const char* number
    = R"(\b0[xX][0-9a-fA-F][0-9a-fA-F'_]*(?:\.[0-9a-fA-F'_]*)?(?:[pP][+-]?\d+)?\w*|\b0[bB][01][01'_]*\w*|(?:\b\d[\d'_]*(?:\.[\d'_]*)?|\.\d[\d'_]*)(?:[eE][+-]?\d+)?\w*)";
constexpr const char* plainNumber
    = R"(\b0[xX][0-9a-fA-F_]+\w*|\b0[bB][01_]+\w*|\b0[oO][0-7_]+\w*|(?:\b\d[\d_]*(?:\.\d[\d_]*)?|\.\d[\d_]*)(?:[eE][+-]?\d+)?\w*)";
constexpr const char* operators = "{ } ( ) [ ] . , : ; ! ? | & + - / * % = > < ^ ~";

} // namespace

Grammar cGrammar()
{
    return {
        blockBetween("String", R"x(\b(?:u8|u|U|L)?R"\()x", R"x(\)")x"),
        words("Keyword",
              "alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t char32_t "
              "class compl concept const consteval constexpr constinit const_cast continue co_await co_return co_yield "
              "decltype default delete do double dynamic_cast else enum explicit export extern false float for friend "
              "goto if inline int long mutable namespace new noexcept not not_eq nullptr operator or or_eq private "
              "protected public register reinterpret_cast requires restrict return short signed sizeof static "
              "static_assert static_cast struct switch template this thread_local throw true try typedef typeid "
              "typename typeof union unsigned using virtual void volatile wchar_t while xor xor_eq _Alignas _Alignof "
              "_Atomic _Bool _Complex _Generic _Imaginary _Noreturn _Static_assert _Thread_local "
              "@autoreleasepool @catch @class @dynamic @encode @end @finally @implementation @import @interface "
              "@optional @package @private @property @protected @protocol @public @required @selector @synchronized "
              "@synthesize @throw @try"),
        expression("Identifier", R"([_\p{L}]\w*)"),
        expression("Number", number),
        inLine("String", "'", "'", "\\"),
        inLine("String", "\"", "\"", "\\"),
        inLine("String", "@\"", "\"", "\\"),
        expression("Compiler Directive", R"(^\s*\#\s*\w+)"),
        toEndOfLine("Comment", "//"),
        block("Comment", "/*", "*/"),
        words("Operator", operators),
    };
}

Grammar cSharpGrammar()
{
    return {
        words("Keyword",
              "abstract add alias as ascending async await base bool break by byte case catch char checked class const "
              "continue decimal default delegate descending do double dynamic else enum equals event explicit extern "
              "false file finally fixed float for foreach from get global goto group if implicit in init int interface "
              "internal into is join let lock long nameof namespace new not null object on operator or and orderby out "
              "override params partial private protected public readonly record ref remove required return sbyte "
              "scoped sealed select set short sizeof stackalloc static string struct switch this throw true try "
              "typeof uint ulong unchecked unmanaged unsafe ushort using value var virtual void volatile when where "
              "while with yield"),
        expression("Identifier", R"(@?[_\p{L}]\w*)"),
        expression("Number", plainNumber),
        block("String", "\"\"\"", "\"\"\""),
        blockBetween("String", R"x((?:\$@|@\$|@)")x", "\"", "\""),
        inLine("String", "$\"", "\"", "\\"),
        inLine("String", "\"", "\"", "\\"),
        inLine("String", "'", "'", "\\"),
        expression("Compiler Directive", R"(^\s*\#\s*\w+)"),
        toEndOfLine("Comment", "//"),
        block("Comment", "/*", "*/"),
        words("Operator", operators),
    };
}

Grammar javaGrammar()
{
    return {
        words("Keyword",
              "abstract assert boolean break byte case catch char class const continue default do double else enum "
              "exports extends false final finally float for goto if implements import instanceof int interface long "
              "module native new non-sealed null open opens package permits private protected provides public record "
              "requires return sealed short static strictfp super switch synchronized this throw throws to transient "
              "transitive true try uses var void volatile when while with yield"),
        expression("Annotation", R"(@[_\p{L}][\w.]*)"),
        expression("Identifier", R"([_$\p{L}][\w$]*)"),
        expression("Number", plainNumber),
        block("String", "\"\"\"", "\"\"\"", "\\"),
        inLine("String", "\"", "\"", "\\"),
        inLine("String", "'", "'", "\\"),
        toEndOfLine("Comment", "//"),
        block("Comment", "/*", "*/"),
        words("Operator", operators),
    };
}

Grammar javaScriptGrammar()
{
    return {
        toEndOfLine("Comment", "//"),
        block("Comment", "/*", "*/"),
        expression("Regular Expression",
                   R"((?<=[(=,:\[!&|?{};+]|[(=,:\[!&|?{};+] |return |^)/(?:\\.|\[(?:\\.|[^\]\\])*\]|[^/\\\[])+/[a-z]*)"),
        words("Keyword",
              "abstract any as asserts async await bigint boolean break case catch class const constructor continue "
              "debugger declare default delete do else enum export extends false finally for from function get if "
              "implements import in infer instanceof interface is keyof let module namespace never new null number "
              "object of override package private protected public readonly require return satisfies set static "
              "string super switch symbol this throw true try type typeof undefined unique unknown using var void "
              "while with yield"),
        expression("Identifier", R"([_$#\p{L}][\w$]*)"),
        expression("Number", plainNumber),
        block("String", "`", "`", "\\"),
        inLine("String", "\"", "\"", "\\"),
        inLine("String", "'", "'", "\\"),
        words("Operator", operators),
    };
}

Grammar phpGrammar()
{
    return {
        words("Tag", "<?php <?= <? ?>"),
        expression("Variable", R"(\$[_\p{L}]\w*)"),
        words("Keyword",
              "abstract and array as bool break callable case catch class clone const continue declare default die do "
              "echo else elseif empty enddeclare endfor endforeach endif endswitch endwhile enum eval exit extends "
              "false final finally float fn for foreach function global goto if implements include include_once "
              "instanceof insteadof int interface isset iterable list match mixed namespace never new null object or "
              "parent print private protected public readonly require require_once return self static string switch "
              "throw trait true try unset use var void while xor yield __CLASS__ __DIR__ __FILE__ __FUNCTION__ "
              "__LINE__ __METHOD__ __NAMESPACE__ __TRAIT__",
              Case::Ignored),
        expression("Identifier", R"([_\p{L}]\w*)"),
        expression("Number", plainNumber),
        block("String", "\"", "\"", "\\"),
        block("String", "'", "'", "\\"),
        expression("Comment", R"((?:\#(?!\[)|//).*?(?=\?>|$))"),
        block("Comment", "/*", "*/"),
        block("Comment", "<!--", "-->"),
        words("Operator", operators),
    };
}

Grammar cssGrammar()
{
    return {
        block("Comment", "/*", "*/"),
        // "//" starts a comment only in the dialects; in CSS itself it is part of addresses.
        expression("Comment", R"((?:^|(?<=[\s;{}]))//.*)"),
        expression("String", R"(\burl\((?!\s*["'])[^)]*\))"),
        inLine("String", "\"", "\"", "\\"),
        inLine("String", "'", "'", "\\"),
        expression("Keyword", R"(@[a-zA-Z-]+|!\s*(?:important|default|global)\b)", Case::Ignored),
        expression("Color", R"(\#(?:[0-9a-fA-F]{8}|[0-9a-fA-F]{6}|[0-9a-fA-F]{3,4})\b(?![\w-]))", Case::Ignored),
        expression("Property", R"((?:--|[$])?[a-zA-Z-]+(?=\s*:(?!:)\s*[^{]*(?:;|\}|$)))", Case::Ignored),
        expression("Selector", R"([.#][_a-zA-Z-][\w-]*)"),
        expression("Number", R"([+-]?(?:\d+(?:\.\d+)?|\.\d+)(?:e[+-]?\d+)?(?:%|[a-zA-Z]+)?)", Case::Ignored),
        expression("Identifier", R"(-{0,2}[_\p{L}][\w-]*)"),
        words("Operator", "{ } ( ) [ ] : ; , > + ~ * = | &"),
    };
}

Grammar sqlGrammar()
{
    return {
        words("Keyword",
              "add all alter analyze and any as asc authorization backup begin between bigint binary bit blob boolean "
              "break by cascade case cast char character check close cluster coalesce collate column comment commit "
              "constraint continue convert create cross cube current current_date current_time current_timestamp "
              "cursor database date datetime deallocate decimal declare default delete desc describe distinct do double "
              "drop else elsif end escape except exec execute exists explain fetch filter first float following for "
              "foreign from full function generated go grant group grouping having identity if ilike in index inner "
              "inout insert int integer intersect interval into is isolation join key last lateral left level like "
              "limit loop match materialized merge minus modify natural next no not null nullif nulls numeric of off "
              "offset on only open option or order out outer over package partition percent precision preceding "
              "primary privileges procedure public raise range read real recursive references rename replace return "
              "returning returns revoke right rollback rollup row rowid rownum rows savepoint schema select sequence "
              "serial session set show smallint some start synonym table temporary text then time timestamp tinyint to "
              "top transaction trigger truncate unbounded union unique update use using values varbinary varchar "
              "varchar2 varying view when where while window with within without work xml",
              Case::Ignored),
        expression("Identifier", R"([@:\#]*[_\p{L}][\w$#]*)", Case::Ignored),
        expression("Number", R"(\b0x[0-9a-f]+\b|(?:\b\d+(?:\.\d*)?|\.\d+)(?:e[+-]?\d+)?)", Case::Ignored),
        block("String", "'", "'", "'"),
        inLine("Quoted Identifier", "\"", "\"", "\""),
        inLine("Quoted Identifier", "`", "`"),
        toEndOfLine("Comment", "--"),
        block("Comment", "/*", "*/"),
        words("Operator", "{ } ( ) [ ] . , : ; ! | & + - / * % = > <"),
    };
}

} // namespace chrono_compare
