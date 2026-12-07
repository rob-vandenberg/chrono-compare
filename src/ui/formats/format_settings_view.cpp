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

#include "formats/format_settings_view.h"

#include "formats/format_conversion_page.h"
#include "formats/format_general_page.h"
#include "formats/format_grammar_page.h"
#include "formats/format_misc_page.h"
#include "formats/format_table_pages.h"

// --- Version ------------------------------------------------------------
// format_settings_view.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

FormatSettingsView::FormatSettingsView(FileFormatKind kind, QWidget* parent) : QTabWidget(parent)
{
    add(new FormatGeneralPage(kind));
    switch (kind) {
    case FileFormatKind::Text:
        add(new FormatConversionPage(kind));
        add(new FormatGrammarPage);
        add(new FormatMiscPage);
        break;
    case FileFormatKind::Table:
        add(new FormatConversionPage(kind));
        add(new FormatTableTypePage);
        add(new FormatTableRegionalPage);
        break;
    case FileFormatKind::Hex:
        add(new FormatConversionPage(kind));
        break;
    case FileFormatKind::Picture:
    case FileFormatKind::Media:
    case FileFormatKind::External:
        break;
    }
}

void FormatSettingsView::add(FormatPage* page)
{
    m_pages.append(page);
    addTab(page, page->title());
    connect(page, &FormatPage::changed, this, &FormatSettingsView::changed);
}

void FormatSettingsView::load(const FileFormat& format)
{
    for (FormatPage* page : std::as_const(m_pages)) {
        page->load(format);
    }
}

void FormatSettingsView::store(FileFormat& format) const
{
    for (const FormatPage* page : m_pages) {
        page->store(format);
    }
}

void FormatSettingsView::showGrammar()
{
    for (FormatPage* page : std::as_const(m_pages)) {
        if (qobject_cast<FormatGrammarPage*>(page)) {
            setCurrentWidget(page);
        }
    }
}

} // namespace chrono_compare
