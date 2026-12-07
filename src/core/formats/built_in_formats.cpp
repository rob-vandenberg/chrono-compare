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
#include "formats/file_format_list.h"

#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// built_in_formats.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Spreadsheets
// v0.2.27: The tables of web pages
// v0.2.25: M4B files are media files too
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

class BuiltInFormats
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::BuiltInFormats)

public:
    static FileFormatList all()
    {
        return {
            text("batch", tr("Batch Files"), "*.bat;*.cmd", tr("Compares Windows batch files."), batchGrammar()),
            text("c", tr("C,C++,ObjC Source"),
                 "*.c;*.c++;*.cc;*.cpp;*.cppm;*.cxx;*.h;*.h++;*.hh;*.hpp;*.hxx;*.inl;*.ipp;*.ixx;*.m;*.mm",
                 tr("Compares C, C++ and Objective C source."), cGrammar()),
            text("csharp", tr("C# Source"), "*.cs;*.csx", tr("Compares C# source."), cSharpGrammar()),
            text("cmake", tr("CMake Files"), "*.cmake;CMakeLists.txt", tr("Compares CMake build files."),
                 cmakeGrammar()),
            text("cobol", tr("COBOL Source"), "*.cbl;*.cob;*.cpy", tr("Compares COBOL source in the fixed layout."),
                 cobolGrammar()),
            other("csv", tr("Comma Separated Values"), FileFormatKind::Table, "*.csv",
                  tr("Compares tables whose cells are separated by commas.")),
            text("css", tr("CSS"), "*.css;*.less;*.scss", tr("Compares style sheets."), cssGrammar()),
            text("pascalform", tr("Delphi Forms"), "*.dfm;*.fmx;*.lfm;*.nfm;*.xfm", tr("Compares Delphi forms."),
                 pascalFormGrammar()),
            text("pascal", tr("Delphi Source"), "*.dpk;*.dpr;*.inc;*.lpr;*.pas;*.pp",
                 tr("Compares Delphi and Pascal source."), pascalGrammar()),
            other("executable", tr("Executables"), FileFormatKind::Hex,
                  "*.a;*.dll;*.exe;*.ko;*.o;*.so;*.so.*", tr("Compares programs and libraries byte by byte.")),
            text("html", tr("HTML"), "*.asp;*.aspx;*.ascx;*.htm;*.html;*.jsp;*.shtml;*.vue;*.xhtml",
                 tr("Compares web pages."), htmlGrammar()),
            htmlTables(),
            text("ini", tr("INI Files"), "*.cfg;*.conf;*.desktop;*.editorconfig;*.ini;*.properties;*.reg;*.toml",
                 tr("Compares settings files."), iniGrammar()),
            text("java", tr("Java Source"), "*.jav;*.java", tr("Compares Java source."), javaGrammar()),
            text("javascript", tr("JavaScript Source"), "*.cjs;*.cts;*.js;*.jsx;*.mjs;*.mts;*.ts;*.tsx",
                 tr("Compares JavaScript and TypeScript source."), javaScriptGrammar()),
            text("json", tr("JSON"), "*.geojson;*.json;*.json5;*.jsonc;*.webmanifest", tr("Compares JSON data."),
                 jsonGrammar()),
            text("make", tr("Makefiles"), "*.mak;*.mk;GNUmakefile;Makefile;Makefile.am;Makefile.in",
                 tr("Compares makefiles."), makeGrammar(), 8),
            text("markdown", tr("Markdown"), "*.markdown;*.md;*.mkd", tr("Compares Markdown text."),
                 markdownGrammar()),
            other("media", tr("Media Files"), FileFormatKind::Media, "*.aac;*.flac;*.m4a;*.m4b;*.mp3;*.mp4;*.mpeg3",
                  tr("Compares the tags of media files.")),
            text("perl", tr("Perl Scripts"), "*.pl;*.pm;*.t", tr("Compares Perl scripts."), perlGrammar()),
            text("php", tr("PHP Source"), "*.php;*.php3;*.php4;*.php5;*.phtml", tr("Compares PHP source."),
                 phpGrammar()),
            other("picture", tr("Picture Files"), FileFormatKind::Picture,
                  "*.bmp;*.gif;*.ico;*.jpe;*.jpeg;*.jpg;*.png;*.tif;*.tiff;*.webp", tr("Compares pictures.")),
            text("python", tr("Python Scripts"), "*.py;*.pyi;*.pyw;SConstruct;SConscript",
                 tr("Compares Python scripts."), pythonGrammar()),
            text("ruby", tr("Ruby Scripts"), "*.gemspec;*.rake;*.rb;Gemfile;Rakefile", tr("Compares Ruby scripts."),
                 rubyGrammar()),
            text("shell", tr("Shell Scripts"), "*.bash;*.ksh;*.sh;*.zsh;.bash*;.profile;.zsh*",
                 tr("Compares shell scripts."), shellGrammar()),
            sorted(),
            spreadsheets(),
            text("sql", tr("SQL"), "*.ddl;*.dsql;*.pks;*.pkb;*.sql", tr("Compares SQL scripts."), sqlGrammar()),
            other("tsv", tr("Tab Separated Values"), FileFormatKind::Table, "*.tab;*.tsv",
                  tr("Compares tables whose cells are separated by tabs."), QStringLiteral("\t")),
            text("visualbasic", tr("Visual Basic Source"), "*.bas;*.cls;*.ctl;*.frm;*.vb;*.vbs",
                 tr("Compares Visual Basic source."), visualBasicGrammar()),
            text("xml", tr("XML"), "*.csproj;*.plist;*.qrc;*.svg;*.ui;*.vcxproj;*.wsdl;*.xaml;*.xml;*.xsd;*.xsl;*.xslt",
                 tr("Compares XML data."), xmlGrammar()),
            text("yaml", tr("YAML"), "*.clang-format;*.clang-tidy;*.yaml;*.yml", tr("Compares YAML data."),
                 yamlGrammar(), 2),
            everythingElse("text", FileFormatKind::Text),
            everythingElse("table", FileFormatKind::Table),
            everythingElse("hex", FileFormatKind::Hex),
            everythingElse("picture", FileFormatKind::Picture),
        };
    }

private:
    static FileFormat other(const char* id, const QString& name, FileFormatKind kind, const char* mask,
                            const QString& description, const QString& delimiters = QStringLiteral(","))
    {
        FileFormat format;
        format.id = QLatin1String("builtin.") + QLatin1String(id);
        format.name = name;
        format.kind = kind;
        format.mask = QString::fromLatin1(mask);
        format.description = description;
        format.table.delimiters = delimiters;
        return format;
    }
    static FileFormat text(const char* id, const QString& name, const char* mask, const QString& description,
                           const Grammar& grammar, int tabStop = 4)
    {
        FileFormat format = other(id, name, FileFormatKind::Text, mask, description);
        format.text.grammar = grammar;
        format.text.tabStop = tabStop;
        return format;
    }
    static FileFormat htmlTables()
    {
        FileFormat format = other("htmltables", tr("HTML Tables"), FileFormatKind::Table, "*.htm;*.html;*.shtml;*.xhtml",
                                  tr("Compares the tables of web pages, each as a sheet."));
        format.table.detectType = false;
        format.table.type = TableFormatSettings::Type::Html;
        return format;
    }
    static FileFormat spreadsheets()
    {
        FileFormat format = other("spreadsheets", tr("Spreadsheets"), FileFormatKind::Table,
                                  "*.xlsx;*.xlsm;*.xls;*.ods",
                                  tr("Compares the cells of spreadsheets, each sheet on its own. Formulas show the "
                                     "result that is stored in the file. The files cannot be edited."));
        format.table.detectType = false;
        format.table.type = TableFormatSettings::Type::Spreadsheet;
        return format;
    }
    static FileFormat sorted()
    {
        FileFormat format = text("sorted", tr("Sorted"), "",
                                 tr("Sorts the lines before they are compared. Pick it in the session."), {});
        format.conversion.method = FormatConversion::Method::ExternalProgram;
        format.conversion.loading = QStringLiteral("sort -o %t -- %s");
        format.text.linesAreIndependent = true;
        return format;
    }
    static FileFormat everythingElse(const char* kindName, FileFormatKind kind)
    {
        FileFormat format = other(kindName, tr("Everything Else"), kind, "*.*",
                                  tr("Used for files that no other file format matches."));
        format.id = QLatin1String("builtin.everything-else.") + QLatin1String(kindName);
        format.isFallback = true;
        return format;
    }
};

} // namespace

FileFormatList defaultFileFormats()
{
    return BuiltInFormats::all();
}

} // namespace chrono_compare
