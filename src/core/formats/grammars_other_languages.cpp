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
// grammars_other_languages.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

using namespace grammar_building;

Grammar pascalGrammar()
{
    return {
        words("Keyword",
              "absolute abstract and array as asm assembler at automated begin case cdecl class const constructor "
              "contains default deprecated destructor dispid dispinterface div do downto dynamic else end except export "
              "exports external far file final finalization finally for forward function goto helper if implementation "
              "implements in index inherited initialization inline interface is label library message mod name near nil "
              "nodefault not object of on operator or out overload override package packed pascal platform private "
              "procedure program property protected public published raise read readonly record reference register "
              "reintroduce repeat requires resourcestring safecall sealed set shl shr static stdcall stored strict "
              "string then threadvar to try type unit until uses var varargs virtual while with write writeonly xor",
              Case::Ignored),
        expression("Identifier", R"(&?[_\p{L}]\w*)", Case::Ignored),
        expression("Number", R"(\$[0-9a-f_]+|%[01_]+|\b\d[\d_]*(?:\.\d[\d_]*)?(?:e[+-]?\d+)?)", Case::Ignored),
        inLine("String", "'", "'", "'"),
        expression("String", R"(\#\$?[0-9a-fA-F]+)"),
        block("Compiler Directive", "{$", "}"),
        block("Compiler Directive", "(*$", "*)"),
        toEndOfLine("Comment", "//"),
        block("Comment", "{", "}"),
        block("Comment", "(*", "*)"),
        words("Operator", "( ) [ ] . , : ; + - / * = > < ^ @"),
    };
}

Grammar pascalFormGrammar()
{
    return {
        words("Keyword", "object inherited inline item end True False", Case::Ignored),
        expression("Identifier", R"([_\p{L}][\w.]*)", Case::Ignored),
        expression("Number", R"(\$[0-9a-f]+|-?\b\d+(?:\.\d+)?(?:e[+-]?\d+)?)", Case::Ignored),
        inLine("String", "'", "'", "'"),
        expression("String", R"(\#\d+)"),
        block("Binary Data", "{", "}"),
        words("Operator", "( ) [ ] < > = : , + -"),
    };
}

Grammar visualBasicGrammar()
{
    return {
        expression("Comment", R"('.*|\brem(?:\s.*|$))", Case::Ignored),
        expression("Compiler Directive", R"(^\s*\#\s*(?:const|elseif|else|end\s+if|end\s+region|if|region)\b)",
                   Case::Ignored),
        words("Keyword",
              "AddHandler AddressOf Alias And AndAlso As Attribute Boolean ByRef Byte ByVal Call Case Catch CBool CByte "
              "CChar CDate CDbl CDec Char CInt Class CLng CObj Const Continue CSng CStr CType Currency Date Decimal "
              "Declare Default Delegate Dim DirectCast Do Double Each Else ElseIf Empty End Enum Erase Error Event Exit "
              "Explicit False Finally For Friend Function Get GetType Global GoSub GoTo Handles If Implements Imports In "
              "Inherits Integer Interface Is IsNot Let Lib Like Long Loop Me Mod Module MustInherit MustOverride MyBase "
              "MyClass Namespace Narrowing New Next Not Nothing NotInheritable NotOverridable Null Object Of On Operator "
              "Option Optional Or OrElse Overloads Overridable Overrides ParamArray Partial Preserve Private Property "
              "Protected Public RaiseEvent ReadOnly ReDim RemoveHandler Resume Return Select Set Shadows Shared Short "
              "Single Static Step Stop String Structure Sub SyncLock Then Throw To True Try TryCast Type TypeOf Until "
              "Using Variant Wend When While Widening With WithEvents WriteOnly Xor",
              Case::Ignored),
        expression("Identifier", R"([_\p{L}]\w*)", Case::Ignored),
        expression("Number", R"(&h[0-9a-f]+|&o[0-7]+|(?:\b\d+(?:\.\d+)?|\.\d+)(?:e[+-]?\d+)?)", Case::Ignored),
        inLine("String", "\"", "\"", "\""),
        expression("Date", R"(\#\d[^#]*\#)"),
        words("Operator", "( ) { } . , : & + - / \\ * = > < ^"),
    };
}

Grammar cobolGrammar()
{
    return {
        // The fixed layout: a sequence number, an indicator, and the program's name at the end.
        columns("Sequence Number", 1, 6),
        columnsFrom("Program Identification", 73),
        expression("Comment", R"((?<=^.{6})[*/].*|\*>.*)"),
        words("Keyword",
              "accept access add after all alphabetic also alter and any are area ascending assign at author before "
              "binary blank block by call cancel close common comp compute computational configuration contains continue "
              "copy corresponding count currency data date day decimal-point declaratives delete delimited depending "
              "descending display divide division down duplicates dynamic else end end-call end-compute end-evaluate "
              "end-if end-perform end-read end-search end-string end-write environment error evaluate exception exit "
              "extend external false fd file file-control filler first footing for from function giving global go goback "
              "greater group high-value high-values identification if in index indexed initial initialize input "
              "input-output inspect into invalid is just justified key label leading left less line linkage low-value "
              "low-values merge mode move multiply negative next no not number numeric object-computer occurs of off "
              "omitted on open optional or order organization other output overflow packed-decimal page perform pic "
              "picture pointer positive procedure program program-id quote quotes random read record redefines relative "
              "release remainder renames replace replacing return returning reverse rewind rewrite right rounded run "
              "search section select sentence separate sequence sequential set sign size sort source-computer space "
              "spaces special-names standard start status stop string subtract symbolic sync synchronized tallying test "
              "than then through thru time times to trailing true type unstring until up upon usage use using value "
              "values varying when with working-storage write zero zeroes zeros",
              Case::Ignored),
        expression("Identifier", R"(\p{L}[\w-]*)", Case::Ignored),
        expression("Number", R"(\b\d+(?:\.\d+)?)"),
        inLine("String", "\"", "\"", "\""),
        inLine("String", "'", "'", "'"),
        words("Operator", "( ) . , : ; + - / * = > <"),
    };
}

} // namespace chrono_compare
