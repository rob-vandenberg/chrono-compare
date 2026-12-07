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

#include "textcompare/text_settings_tabs.h"

#include "files/text_encoding.h"
#include "formats/file_format_library.h"
#include "formats/format_buttons.h"
#include "settings/path_edit.h"
#include "textcompare/format_choice.h"
#include "textcompare/text_replacement_dialog.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QToolButton>
#include <QTreeWidget>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// text_settings_tabs.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: None is there before the encodings
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

constexpr int largestSkew = 1000000;

// The whitespace and the rest of a line, before the elements of the grammar.
struct FixedElement
{
    const char* name;
    bool TextSessionSettings::* value;
};

constexpr std::array<FixedElement, 5> fixedElements{{
    {QT_TRANSLATE_NOOP("chrono_compare::TextImportanceTab", "Leading whitespace"),
     &TextSessionSettings::leadingWhitespace},
    {QT_TRANSLATE_NOOP("chrono_compare::TextImportanceTab", "Embedded whitespace"),
     &TextSessionSettings::embeddedWhitespace},
    {QT_TRANSLATE_NOOP("chrono_compare::TextImportanceTab", "Trailing whitespace"),
     &TextSessionSettings::trailingWhitespace},
    {QT_TRANSLATE_NOOP("chrono_compare::TextImportanceTab", "Everything else"), &TextSessionSettings::everythingElse},
    {QT_TRANSLATE_NOOP("chrono_compare::TextImportanceTab", "Character case"), &TextSessionSettings::characterCase},
}};

QLabel* labelFor(const QString& text, QWidget* buddy)
{
    auto* label = new QLabel(text);
    label->setBuddy(buddy);
    return label;
}

QHBoxLayout* buttonRow(const QList<QToolButton*>& buttons)
{
    auto* row = new QHBoxLayout;
    for (QToolButton* button : buttons) {
        row->addWidget(button);
    }
    row->addStretch(1);
    return row;
}

} // namespace

TextSpecsTab::TextSpecsTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_paths{new PathEdit(PathEdit::Kind::File), new PathEdit(PathEdit::Kind::File)}
    , m_disableEditing{new QCheckBox(tr("Disable editing")), new QCheckBox(tr("Disable editing"))}
    , m_description(new QPlainTextEdit)
{
    auto* swap = new QPushButton(tr("&Swap Sides"));
    connect(swap, &QPushButton::clicked, this, [this] {
        const QString left = m_paths[0]->path();
        m_paths[0]->setPath(m_paths[1]->path());
        m_paths[1]->setPath(left);
    });
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(labelFor(tr("&Left file:"), m_paths[0]));
    layout->addWidget(m_paths[0]);
    auto* between = new QHBoxLayout;
    between->addWidget(m_disableEditing[0]);
    between->addStretch(1);
    between->addWidget(swap);
    layout->addLayout(between);
    layout->addWidget(labelFor(tr("&Right file:"), m_paths[1]));
    layout->addWidget(m_paths[1]);
    layout->addWidget(m_disableEditing[1]);
    layout->addWidget(labelFor(tr("D&escription:"), m_description));
    m_description->setTabChangesFocus(true);
    layout->addWidget(m_description, 1);
}

void TextSpecsTab::load(const SessionRecord& record)
{
    const TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
    for (size_t side = 0; side < m_paths.size(); ++side) {
        m_paths[side]->setPath(record.paths.value(qsizetype(side)));
        m_disableEditing[side]->setChecked(settings.sides[side].disableEditing);
    }
    m_description->setPlainText(record.description);
}

void TextSpecsTab::store(SessionRecord& record) const
{
    TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
    record.paths.resize(2);
    for (size_t side = 0; side < m_paths.size(); ++side) {
        record.paths[qsizetype(side)] = m_paths[side]->path();
        settings.sides[side].disableEditing = m_disableEditing[side]->isChecked();
    }
    record.description = m_description->toPlainText();
    settings.store(record.settings);
}

TextFormatTab::TextFormatTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_formats{new QComboBox, new QComboBox}
    , m_same(new QCheckBox(tr("&Same as left file format")))
    , m_encodings{new QComboBox, new QComboBox}
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(labelFor(tr("&Left file format:"), m_formats[0]));
    layout->addWidget(m_formats[0]);
    layout->addWidget(labelFor(tr("&Right file format:"), m_formats[1]));
    layout->addWidget(m_formats[1]);
    layout->addWidget(m_same);
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    layout->addWidget(line);
    layout->addWidget(labelFor(tr("L&eft encoding override:"), m_encodings[0]));
    layout->addWidget(m_encodings[0]);
    layout->addWidget(labelFor(tr("Ri&ght encoding override:"), m_encodings[1]));
    layout->addWidget(m_encodings[1]);
    layout->addStretch(1);
    connect(m_same, &QCheckBox::toggled, this, [this](bool same) {
        m_formats[1]->setEnabled(!same);
        if (same) {
            m_formats[1]->setCurrentIndex(m_formats[0]->currentIndex());
        }
    });
    connect(m_formats[0], &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_same->isChecked()) {
            m_formats[1]->setCurrentIndex(index);
        }
    });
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

void TextFormatTab::load(const SessionRecord& record)
{
    const TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
    for (size_t side = 0; side < m_formats.size(); ++side) {
        QComboBox* box = m_formats[side];
        box->clear();
        box->addItem(detectedFormatCaption(record.paths.value(qsizetype(side))), QString());
        for (const FileFormat& format : textFormats()) {
            box->addItem(format.name, format.id);
        }
        box->setCurrentIndex(std::max(0, box->findData(settings.formatId(int(side)))));

        QComboBox* encodings = m_encodings[side];
        const QString wanted = settings.sides[side].encoding;
        if (encodings->findData(wanted) < 0) {
            encodings->addItem(wanted, wanted);
        }
        encodings->setCurrentIndex(encodings->findData(wanted));
    }
    m_same->setChecked(settings.rightFormatSameAsLeft);
    m_formats[1]->setEnabled(!settings.rightFormatSameAsLeft);
}

void TextFormatTab::store(SessionRecord& record) const
{
    TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
    settings.rightFormatSameAsLeft = m_same->isChecked();
    for (size_t side = 0; side < m_formats.size(); ++side) {
        settings.sides[side].formatId = m_formats[side]->currentData().toString();
        settings.sides[side].encoding = m_encodings[side]->currentData().toString();
    }
    settings.store(record.settings);
}

TextImportanceTab::TextImportanceTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_textList(new QListWidget)
    , m_remove(newFormatButton("remove", tr("Remove")))
    , m_edit(newFormatButton("edit", tr("Edit")))
    , m_elements(new QListWidget)
    , m_formatName(new QLabel)
    , m_editGrammar(new QPushButton(tr("Edit &Grammar...")))
    , m_orphans(new QCheckBox(tr("&Orphan lines are always important")))
    , m_lineEndings(new QCheckBox(tr("&Compare line endings (PC/Mac/Unix)")))
{
    QToolButton* add = newFormatButton("add", tr("New"));
    m_formatName->setTextFormat(Qt::PlainText);
    m_formatName->setWordWrap(true);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(labelFor(tr("&Unimportant text:"), m_textList));
    layout->addWidget(m_textList, 2);
    layout->addLayout(buttonRow({add, m_remove, m_edit}));
    layout->addWidget(labelFor(tr("Mark &grammar elements that are important to the comparison:"), m_elements));
    auto* elements = new QHBoxLayout;
    elements->addWidget(m_elements, 1);
    auto* beside = new QVBoxLayout;
    beside->addWidget(m_formatName);
    beside->addWidget(m_editGrammar);
    beside->addStretch(1);
    elements->addLayout(beside);
    layout->addLayout(elements, 3);
    layout->addWidget(m_orphans);
    layout->addWidget(m_lineEndings);

    connect(add, &QToolButton::clicked, this, [this] { editText(-1); });
    connect(m_edit, &QToolButton::clicked, this, [this] { editText(m_textList->currentRow()); });
    connect(m_textList, &QListWidget::itemDoubleClicked, this, [this] { editText(m_textList->currentRow()); });
    connect(m_textList, &QListWidget::currentRowChanged, this, &TextImportanceTab::updateButtons);
    connect(m_remove, &QToolButton::clicked, this, [this] {
        m_texts.removeAt(m_textList->currentRow());
        showTexts();
    });
    connect(m_editGrammar, &QPushButton::clicked, this, [this] { openFileFormats(this, m_formatId, true); });
    connect(&FileFormatLibrary::instance(), &FileFormatLibrary::changed, this, [this] {
        if (m_elements->count() > 0) {
            // What the person marked so far stays.
            SessionRecord record;
            store(record);
            m_settings = TextSessionSettings::fromMap(record.settings);
            fillElements();
        }
    });
    updateButtons();
}

void TextImportanceTab::updateButtons()
{
    m_remove->setEnabled(m_textList->currentRow() >= 0);
    m_edit->setEnabled(m_textList->currentRow() >= 0);
}

void TextImportanceTab::showTexts()
{
    const int current = m_textList->currentRow();
    m_textList->clear();
    for (const UnimportantText& text : std::as_const(m_texts)) {
        m_textList->addItem(text.text);
    }
    m_textList->setCurrentRow(std::min(current, int(m_texts.size()) - 1));
    updateButtons();
}

void TextImportanceTab::editText(int row)
{
    auto* dialog = new UnimportantTextDialog(m_texts.value(row), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, row] {
        if (row >= 0 && row < m_texts.size()) {
            m_texts[row] = dialog->text();
        } else {
            m_texts.append(dialog->text());
        }
        showTexts();
    });
    dialog->open();
}

void TextImportanceTab::fillElements()
{
    m_elements->clear();
    const auto add = [this](const QString& text, bool checked) {
        auto* item = new QListWidgetItem(text, m_elements);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
        item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
        return item;
    };
    const qsizetype index = indexOfFileFormat(FileFormatLibrary::instance().formats(), m_formatId);
    if (index >= 0) {
        const FileFormat& format = FileFormatLibrary::instance().formats().at(index);
        m_formatName->setText(format.name);
        const QStringList names = grammarElementNames(format.text.grammar);
        for (const QString& name : names) {
            add(name, !m_settings.unimportantElements.contains(name))->setData(Qt::UserRole, name);
        }
    }
    for (const FixedElement& element : fixedElements) {
        add(tr(element.name), m_settings.*element.value);
    }
    m_editGrammar->setEnabled(index >= 0);
}

void TextImportanceTab::load(const SessionRecord& record)
{
    m_settings = TextSessionSettings::fromMap(record.settings);
    m_texts = m_settings.unimportantTexts;
    m_formatId = textFormatFor(m_settings, record.paths, 0).id;
    m_orphans->setChecked(m_settings.orphanLinesAlwaysImportant);
    m_lineEndings->setChecked(m_settings.compareLineEndings);
    showTexts();
    fillElements();
}

void TextImportanceTab::store(SessionRecord& record) const
{
    TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
    settings.unimportantTexts = m_texts;
    settings.orphanLinesAlwaysImportant = m_orphans->isChecked();
    settings.compareLineEndings = m_lineEndings->isChecked();
    // Elements of other grammars keep what they were.
    settings.unimportantElements = m_settings.unimportantElements;
    size_t fixed = 0;
    for (int row = 0; row < m_elements->count(); ++row) {
        const QListWidgetItem* item = m_elements->item(row);
        const bool checked = item->checkState() == Qt::Checked;
        const QString name = item->data(Qt::UserRole).toString();
        if (name.isEmpty()) {
            settings.*fixedElements[fixed++].value = checked;
        } else if (checked) {
            settings.unimportantElements.remove(name);
        } else {
            settings.unimportantElements.insert(name);
        }
    }
    settings.store(record.settings);
}

TextAlignmentTab::TextAlignmentTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_neverAlign(new QCheckBox(tr("&Never align differences")))
    , m_methods(new QButtonGroup(this))
    , m_skew(new QSpinBox)
    , m_closeness(new QCheckBox(tr("Use &closeness matching")))
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_neverAlign);
    const std::array<std::pair<AlignmentMethod, QString>, 4> methods{{
        {AlignmentMethod::Unaligned, tr("&Unaligned")},
        {AlignmentMethod::Standard, tr("&Standard alignment")},
        {AlignmentMethod::Myers, tr("&Myers O(ND) alignment")},
        {AlignmentMethod::Patience, tr("&Patience Diff alignment")},
    }};
    for (const auto& [method, text] : methods) {
        auto* button = new QRadioButton(text);
        m_methods->addButton(button, int(method));
        layout->addWidget(button);
    }
    layout->addWidget(labelFor(tr("Ske&w tolerance:"), m_skew));
    m_skew->setRange(1, largestSkew);
    auto* row = new QHBoxLayout;
    row->addWidget(m_skew);
    row->addWidget(new QLabel(tr("lines (default %1)").arg(AlignmentSettings().skewTolerance)));
    row->addStretch(1);
    layout->addLayout(row);
    layout->addWidget(m_closeness);
    layout->addStretch(1);
    connect(m_methods, &QButtonGroup::idToggled, this, [this] {
        const auto method = static_cast<AlignmentMethod>(m_methods->checkedId());
        m_skew->setEnabled(method == AlignmentMethod::Standard);
        m_closeness->setEnabled(method == AlignmentMethod::Standard || method == AlignmentMethod::Patience);
        m_neverAlign->setEnabled(method != AlignmentMethod::Unaligned);
    });
}

void TextAlignmentTab::load(const SessionRecord& record)
{
    const AlignmentSettings alignment = TextSessionSettings::fromMap(record.settings).alignment;
    m_neverAlign->setChecked(alignment.neverAlignDifferences);
    m_methods->button(int(alignment.method))->setChecked(true);
    m_skew->setValue(alignment.skewTolerance);
    m_closeness->setChecked(alignment.closenessMatching);
}

void TextAlignmentTab::store(SessionRecord& record) const
{
    TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
    settings.alignment.neverAlignDifferences = m_neverAlign->isChecked();
    settings.alignment.method = static_cast<AlignmentMethod>(m_methods->checkedId());
    settings.alignment.skewTolerance = m_skew->value();
    settings.alignment.closenessMatching = m_closeness->isChecked();
    settings.store(record.settings);
}

TextReplacementsTab::TextReplacementsTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_list(new QTreeWidget)
    , m_remove(newFormatButton("remove", tr("Remove")))
    , m_edit(newFormatButton("edit", tr("Edit")))
{
    QToolButton* add = newFormatButton("add", tr("New"));
    m_list->setColumnCount(3);
    m_list->setHeaderLabels({tr("Left"), QString(), tr("Right")});
    m_list->setRootIsDecorated(false);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(2, QHeaderView::Stretch);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_list, 1);
    layout->addLayout(buttonRow({add, m_remove, m_edit}));
    const auto row = [this] { return m_list->indexOfTopLevelItem(m_list->currentItem()); };
    connect(add, &QToolButton::clicked, this, [this] { edit(-1); });
    connect(m_edit, &QToolButton::clicked, this, [this, row] { edit(row()); });
    connect(m_list, &QTreeWidget::itemDoubleClicked, this, [this, row] { edit(row()); });
    connect(m_list, &QTreeWidget::currentItemChanged, this, &TextReplacementsTab::updateButtons);
    connect(m_remove, &QToolButton::clicked, this, [this, row] {
        m_replacements.removeAt(row());
        showItems();
    });
    updateButtons();
}

void TextReplacementsTab::updateButtons()
{
    m_remove->setEnabled(m_list->currentItem() != nullptr);
    m_edit->setEnabled(m_list->currentItem() != nullptr);
}

void TextReplacementsTab::showItems()
{
    m_list->clear();
    for (const TextReplacement& item : std::as_const(m_replacements)) {
        const bool fromRight = item.side == ReplacementSide::Right;
        const QString arrow = item.side == ReplacementSide::Either ? QStringLiteral("↔")
            : fromRight                                            ? QStringLiteral("←")
                                                                   : QStringLiteral("→");
        m_list->addTopLevelItem(new QTreeWidgetItem(
            {fromRight ? item.replaceWith : item.find, arrow, fromRight ? item.find : item.replaceWith}));
    }
    updateButtons();
}

void TextReplacementsTab::edit(int row)
{
    auto* dialog = new TextReplacementDialog(m_replacements.value(row), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, row] {
        if (row >= 0 && row < m_replacements.size()) {
            m_replacements[row] = dialog->replacement();
        } else {
            m_replacements.append(dialog->replacement());
        }
        showItems();
    });
    dialog->open();
}

void TextReplacementsTab::load(const SessionRecord& record)
{
    m_replacements = TextSessionSettings::fromMap(record.settings).replacements;
    showItems();
}

void TextReplacementsTab::store(SessionRecord& record) const
{
    TextSessionSettings settings = TextSessionSettings::fromMap(record.settings);
    settings.replacements = m_replacements;
    settings.store(record.settings);
}

SessionSettingsEditor* createTextSettingsEditor(QWidget* parent)
{
    return new SessionSettingsTabs({new TextSpecsTab, new TextFormatTab, new TextImportanceTab, new TextAlignmentTab,
                                    new TextReplacementsTab},
                                   parent);
}

} // namespace chrono_compare
