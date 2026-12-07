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

#include "textmerge/text_merge_settings_tabs.h"

#include "files/text_encoding.h"
#include "settings/path_edit.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "textcompare/format_choice.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// text_merge_settings_tabs.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.17: Initial release

namespace chrono_compare {

namespace {

constexpr int largestDistance = 9999;
// In the paths of a record.
enum Path { LeftPath, RightPath, CenterPath, OutputPath };

QLabel* labelFor(const QString& text, QWidget* buddy)
{
    auto* label = new QLabel(text);
    label->setBuddy(buddy);
    return label;
}

} // namespace

TextMergeSpecsTab::TextMergeSpecsTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_toLeft(new QRadioButton(tr("Left")))
    , m_toRight(new QRadioButton(tr("Right")))
    , m_toOther(new QRadioButton(tr("Other:")))
    , m_description(new QPlainTextEdit)
{
    for (PathEdit*& path : m_paths) {
        path = new PathEdit(PathEdit::Kind::File);
    }
    auto* swap = new QPushButton(tr("&Swap Sides"));
    connect(swap, &QPushButton::clicked, this, [this] {
        const QString left = m_paths[LeftPath]->path();
        m_paths[LeftPath]->setPath(m_paths[RightPath]->path());
        m_paths[RightPath]->setPath(left);
    });
    auto* between = new QHBoxLayout;
    between->addStretch(1);
    between->addWidget(swap);
    auto* targets = new QHBoxLayout;
    targets->addWidget(new QLabel(tr("Merge to:")));
    for (QRadioButton* button : {m_toLeft, m_toRight, m_toOther}) {
        targets->addWidget(button);
    }
    targets->addStretch(1);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(labelFor(tr("&Left file:"), m_paths[LeftPath]));
    layout->addWidget(m_paths[LeftPath]);
    layout->addLayout(between);
    layout->addWidget(labelFor(tr("&Right file:"), m_paths[RightPath]));
    layout->addWidget(m_paths[RightPath]);
    layout->addWidget(labelFor(tr("&Center file:"), m_paths[CenterPath]));
    layout->addWidget(m_paths[CenterPath]);
    layout->addLayout(targets);
    layout->addWidget(m_paths[OutputPath]);
    layout->addWidget(labelFor(tr("D&escription:"), m_description));
    m_description->setTabChangesFocus(true);
    layout->addWidget(m_description, 1);
    connect(m_toOther, &QRadioButton::toggled, m_paths[OutputPath], &QWidget::setEnabled);
}

void TextMergeSpecsTab::load(const SessionRecord& record)
{
    for (size_t path = 0; path < m_paths.size(); ++path) {
        m_paths[path]->setPath(record.paths.value(qsizetype(path)));
    }
    const QString output = record.paths.value(OutputPath);
    QRadioButton* target = m_toOther;
    if (!output.isEmpty() && output == record.paths.value(LeftPath)) {
        target = m_toLeft;
    } else if (!output.isEmpty() && output == record.paths.value(RightPath)) {
        target = m_toRight;
    }
    target->setChecked(true);
    m_paths[OutputPath]->setEnabled(target == m_toOther);
    m_description->setPlainText(record.description);
}

void TextMergeSpecsTab::store(SessionRecord& record) const
{
    record.paths.resize(qsizetype(m_paths.size()));
    for (size_t path = 0; path < m_paths.size(); ++path) {
        record.paths[qsizetype(path)] = m_paths[path]->path();
    }
    if (m_toLeft->isChecked()) {
        record.paths[OutputPath] = record.paths.at(LeftPath);
    } else if (m_toRight->isChecked()) {
        record.paths[OutputPath] = record.paths.at(RightPath);
    }
    record.description = m_description->toPlainText();
}

TextMergeFormatTab::TextMergeFormatTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_format(new QComboBox)
    , m_encodings{new QComboBox, new QComboBox, new QComboBox}
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(labelFor(tr("&All file formats:"), m_format));
    layout->addWidget(m_format);
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    layout->addWidget(line);
    layout->addWidget(labelFor(tr("L&eft encoding override:"), m_encodings[0]));
    layout->addWidget(m_encodings[0]);
    layout->addWidget(labelFor(tr("Ri&ght encoding override:"), m_encodings[2]));
    layout->addWidget(m_encodings[2]);
    layout->addWidget(labelFor(tr("&Center encoding override:"), m_encodings[1]));
    layout->addWidget(m_encodings[1]);
    layout->addStretch(1);
    for (QComboBox* box : m_encodings) {
        box->addItem(tr("None"), QString());
    }
    // Which encodings there are is asked of the computer.
    QtConcurrent::run(&usualEncodings).then(this, [this](const QStringList& encodings) {
        for (QComboBox* box : m_encodings) {
            for (const QString& name : encodings) {
                if (box->findData(name) < 0) {
                    box->addItem(name, name);
                }
            }
        }
    });
}

void TextMergeFormatTab::load(const SessionRecord& record)
{
    const TextMergeSettings settings = TextMergeSettings::fromMap(record.settings);
    m_format->clear();
    m_format->addItem(detectedFormatCaption(record.paths.value(0)), QString());
    for (const FileFormat& format : textFormats()) {
        m_format->addItem(format.name, format.id);
    }
    m_format->setCurrentIndex(std::max(0, m_format->findData(settings.text.formatId(0))));
    for (int input = 0; input < 3; ++input) {
        QComboBox* box = m_encodings[size_t(input)];
        const QString wanted = settings.encoding(input);
        if (box->findData(wanted) < 0) {
            box->addItem(wanted, wanted);
        }
        box->setCurrentIndex(box->findData(wanted));
    }
}

void TextMergeFormatTab::store(SessionRecord& record) const
{
    TextMergeSettings settings = TextMergeSettings::fromMap(record.settings);
    settings.text.sides[0].formatId = m_format->currentData().toString();
    settings.text.sides[0].encoding = m_encodings[0]->currentData().toString();
    settings.centerEncoding = m_encodings[1]->currentData().toString();
    settings.text.sides[1].encoding = m_encodings[2]->currentData().toString();
    settings.store(record.settings);
}

TextMergeAlignmentTab::TextMergeAlignmentTab(QWidget* parent)
    : TextAlignmentTab(parent)
    , m_onlyDifferent(new QRadioButton(tr("Only &different change lines")))
    , m_separated(new QRadioButton(tr("Left change and right change se&parated by lines:")))
    , m_distance(new QSpinBox)
{
    // A group of its own: the alignment methods are another choice.
    auto* group = new QButtonGroup(this);
    group->addButton(m_onlyDifferent);
    group->addButton(m_separated);
    m_distance->setRange(0, largestDistance);
    auto* row = new QHBoxLayout;
    addScaledSpacing(row, QFontMetrics(programFontAtFullSize()).height() * 3 / 2);
    row->addWidget(m_distance);
    row->addStretch(1);
    // Before the room at the end of the tab.
    auto* box = static_cast<QVBoxLayout*>(layout());
    const int end = box->count() - 1;
    box->insertWidget(end, new QLabel(tr("A merge conflict is:")));
    box->insertWidget(end + 1, m_onlyDifferent);
    box->insertWidget(end + 2, m_separated);
    box->insertLayout(end + 3, row);
    connect(m_separated, &QRadioButton::toggled, m_distance, &QWidget::setEnabled);
}

void TextMergeAlignmentTab::load(const SessionRecord& record)
{
    TextAlignmentTab::load(record);
    const TextMergeSettings settings = TextMergeSettings::fromMap(record.settings);
    (settings.onlyDifferentChangeLines ? m_onlyDifferent : m_separated)->setChecked(true);
    m_distance->setEnabled(!settings.onlyDifferentChangeLines);
    m_distance->setValue(settings.conflictDistance);
}

void TextMergeAlignmentTab::store(SessionRecord& record) const
{
    TextAlignmentTab::store(record);
    TextMergeSettings settings = TextMergeSettings::fromMap(record.settings);
    settings.onlyDifferentChangeLines = m_onlyDifferent->isChecked();
    settings.conflictDistance = m_distance->value();
    settings.store(record.settings);
}

SessionSettingsEditor* createTextMergeSettingsEditor(QWidget* parent)
{
    return new SessionSettingsTabs(
        {new TextMergeSpecsTab, new TextMergeFormatTab, new TextImportanceTab, new TextMergeAlignmentTab}, parent);
}

} // namespace chrono_compare
