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

#include "settings/section_text_editing.h"

#include "frame/window_manager.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "settings/settings_section_registry.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>

// --- Version ------------------------------------------------------------
// section_text_editing.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<TextEditingSection> registrar(QStringLiteral("text-editing"),
                                                             QT_TRANSLATE_NOOP("SettingsSections", "Text Editing"),
                                                             500);

} // namespace

TextEditingSection::TextEditingSection(const SettingsContext& context)
    : m_settings(context.windows.settings())
    , m_autoIndent(new QCheckBox(tr("Auto indent")))
    , m_backspaceUnindents(new QCheckBox(tr("Backspace unindents")))
    , m_findCurrentWord(new QCheckBox(tr("Initialize \"Text to find\" to be current word")))
    , m_showFilteredLineCounts(new QCheckBox(tr("Show filtered line counts")))
    , m_contextLines(new QSpinBox)
{
    addHeading(tr("Text Editing"));
    for (QCheckBox* box : {m_autoIndent, m_backspaceUnindents, m_findCurrentWord, m_showFilteredLineCounts}) {
        rows()->addWidget(box);
    }
    auto* label = new QLabel(tr("Number of &context lines:"));
    label->setBuddy(m_contextLines);
    m_contextLines->setRange(0, 9999);
    auto* row = new QHBoxLayout;
    row->addWidget(label);
    row->addWidget(m_contextLines);
    row->addStretch(1);
    rows()->addLayout(row);
    auto* note = new QLabel(tr("To set tab stops, use Tools > File Formats."));
    note->setTextFormat(Qt::PlainText);
    note->setWordWrap(true);
    addScaledSpacing(rows(), QFontMetrics(programFontAtFullSize()).height() / 2);
    rows()->addWidget(note);
}

void TextEditingSection::show(const TextEditingOptions& options)
{
    m_autoIndent->setChecked(options.autoIndent);
    m_backspaceUnindents->setChecked(options.backspaceUnindents);
    m_findCurrentWord->setChecked(options.findCurrentWord);
    m_showFilteredLineCounts->setChecked(options.showFilteredLineCounts);
    m_contextLines->setValue(options.contextLines);
}

void TextEditingSection::load()
{
    show(TextEditingOptions::load(m_settings));
}

void TextEditingSection::apply()
{
    TextEditingOptions options;
    options.autoIndent = m_autoIndent->isChecked();
    options.backspaceUnindents = m_backspaceUnindents->isChecked();
    options.findCurrentWord = m_findCurrentWord->isChecked();
    options.showFilteredLineCounts = m_showFilteredLineCounts->isChecked();
    options.contextLines = m_contextLines->value();
    options.save(m_settings);
    TextViewOptionsNotifier::instance().notify();
}

void TextEditingSection::showDefaults()
{
    show({});
}

} // namespace chrono_compare
