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

#include "settings/section_file_view_colors.h"

#include "frame/window_manager.h"
#include "settings/exact_font.h"
#include "settings/program_scale.h"
#include "settings/settings_section_registry.h"
#include "text/syntax_elements.h"
#include "text/text_pane_settings.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QEvent>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>

// --- Version ------------------------------------------------------------
// section_file_view_colors.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.17: The color of edited output
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<FileViewColorsSection> registrar(QStringLiteral("file-view-colors"),
                                                                QT_TRANSLATE_NOOP("SettingsSections",
                                                                                  "Colors, Fonts: File Views"),
                                                                420);

// The syntax elements stand behind the others.
constexpr int firstSyntaxElement = 1000;
constexpr int noElement = -1;

} // namespace

ColorChoice::ColorChoice(QWidget* parent)
    : QWidget(parent)
    , m_button(new QPushButton)
    , m_default(new QCheckBox(tr("Default")))
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_button, 1);
    layout->addWidget(m_default);
    connect(m_button, &QPushButton::clicked, this, &ColorChoice::pick);
    connect(m_default, &QCheckBox::clicked, this, [this](bool isDefault) {
        m_color = isDefault ? QColor() : m_standard;
        showColor();
        emit picked();
    });
}

void ColorChoice::setColor(const QColor& color, const QColor& standard)
{
    m_color = color;
    m_standard = color.isValid() ? color : standard;
    showColor();
}

void ColorChoice::setDefaultAllowed(bool allowed)
{
    m_default->setVisible(allowed);
}

void ColorChoice::showColor()
{
    m_default->setChecked(!m_color.isValid());
    m_button->setText(m_color.isValid() ? m_color.name() : tr("Default"));
    if (!m_color.isValid()) {
        m_button->setIcon({});
        return;
    }
    QPixmap pixmap(m_button->iconSize());
    pixmap.fill(m_color);
    m_button->setIcon(pixmap);
}

void ColorChoice::pick()
{
    const QColor color = QColorDialog::getColor(m_standard, this);
    if (color.isValid()) {
        setColor(color, color);
        emit picked();
    }
}

FileViewColorsSection::FileViewColorsSection(const SettingsContext& context)
    : m_settings(context.windows.settings())
    , m_tree(new QTreeWidget)
    , m_textLabel(new QLabel(tr("Text color:")))
    , m_backgroundLabel(new QLabel(tr("Background:")))
    , m_textBackgroundLabel(new QLabel(tr("Text background:")))
    , m_text(new ColorChoice)
    , m_background(new ColorChoice)
    , m_textBackground(new ColorChoice)
    , m_bold(new QCheckBox(tr("Bold")))
    , m_italic(new QCheckBox(tr("Italic")))
    , m_stripes(new QCheckBox(tr("Use stripes")))
    , m_systemSelection(new QCheckBox(tr("Use system")))
    , m_sample(new QLabel(tr("Sample Text")))
{
    addHeading(tr("Colors and Fonts of the File Views"));
    m_tree->setHeaderHidden(true);
    auto* right = new QVBoxLayout;
    for (QWidget* widget : std::initializer_list<QWidget*>{m_textLabel, m_text, m_backgroundLabel, m_background,
                                                           m_textBackgroundLabel, m_textBackground, m_bold, m_italic,
                                                           m_stripes, m_systemSelection}) {
        right->addWidget(widget);
    }
    right->addStretch(1);
    auto* top = new QHBoxLayout;
    top->addWidget(m_tree, 3);
    top->addLayout(right, 2);
    rows()->addWidget(new QLabel(tr("Elements:")));
    rows()->addLayout(top, 1);
    auto* font = new QPushButton(tr("&Editor Font..."));
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(font);
    bottom->addWidget(m_sample, 1);
    rows()->addLayout(bottom);
    fillHeight();

    connect(m_tree, &QTreeWidget::currentItemChanged, this, &FileViewColorsSection::showCurrent);
    for (ColorChoice* choice : {m_text, m_background, m_textBackground}) {
        connect(choice, &ColorChoice::picked, this, &FileViewColorsSection::takeCurrent);
    }
    for (QCheckBox* box : {m_bold, m_italic, m_stripes, m_systemSelection}) {
        connect(box, &QCheckBox::toggled, this, &FileViewColorsSection::takeCurrent);
    }
    connect(font, &QPushButton::clicked, this, &FileViewColorsSection::pickFont);
    buildTree();
}

QTreeWidgetItem* FileViewColorsSection::addElement(QTreeWidgetItem* parent, const QString& text, int element)
{
    auto* item = new QTreeWidgetItem(QStringList{text});
    item->setData(0, Qt::UserRole, element);
    if (parent != nullptr) {
        parent->addChild(item);
    } else {
        m_tree->addTopLevelItem(item);
    }
    return item;
}

void FileViewColorsSection::buildTree()
{
    const auto add = [this](QTreeWidgetItem* parent, const QString& text, TextElement element) {
        addElement(parent, text, int(element));
    };
    add(nullptr, tr("Default text"), TextElement::DefaultText);
    add(nullptr, tr("Gutter"), TextElement::Gutter);
    add(nullptr, tr("Visible whitespace"), TextElement::VisibleWhitespace);
    add(nullptr, tr("Current"), TextElement::Current);
    add(nullptr, tr("Selection"), TextElement::Selection);
    QTreeWidgetItem* compare = addElement(nullptr, tr("Compare colors"), noElement);
    add(compare, tr("Important difference"), TextElement::ImportantDifference);
    add(compare, tr("Unimportant difference"), TextElement::UnimportantDifference);
    add(compare, tr("Replacement"), TextElement::Replacement);
    add(compare, tr("Orphan"), TextElement::Orphan);
    QTreeWidgetItem* merge = addElement(nullptr, tr("Merge colors"), noElement);
    add(merge, tr("Left change"), TextElement::LeftChange);
    add(merge, tr("Right change"), TextElement::RightChange);
    add(merge, tr("Same change"), TextElement::SameChange);
    add(merge, tr("Conflict"), TextElement::Conflict);
    add(merge, tr("Edited"), TextElement::EditedOutput);
    QTreeWidgetItem* syntax = addElement(nullptr, tr("Syntax highlighting"), noElement);
    const QStringList names = syntaxElementNames();
    for (const QString& name : names) {
        addElement(syntax, name, firstSyntaxElement + syntaxElementNumber(name));
    }
    m_tree->expandAll();
    m_tree->setCurrentItem(m_tree->topLevelItem(0));
}

void FileViewColorsSection::showCurrent()
{
    const QTreeWidgetItem* item = m_tree->currentItem();
    const int element = item == nullptr ? noElement : item->data(0, Qt::UserRole).toInt();
    const bool isSyntax = element >= firstSyntaxElement;
    const bool isAny = element != noElement;
    const auto is = [element](TextElement wanted) { return element == int(wanted); };
    const TextStyle style = !isAny ? TextStyle{}
        : isSyntax                 ? m_colors.syntaxStyle(element - firstSyntaxElement)
                                   : m_colors.style(static_cast<TextElement>(element));
    const TextStyle& standard = m_colors.style(TextElement::DefaultText);
    m_showing = true;
    m_text->setColor(style.text, standard.text);
    m_background->setColor(style.background, standard.background);
    m_textBackground->setColor(style.textBackground, standard.background);
    m_bold->setChecked(style.bold);
    m_italic->setChecked(style.italic);
    m_stripes->setChecked(m_colors.useStripes);
    m_systemSelection->setChecked(m_colors.useSystemSelection);
    m_showing = false;

    // There is nothing above it that could give it a color.
    m_text->setDefaultAllowed(!is(TextElement::DefaultText));
    m_background->setDefaultAllowed(!is(TextElement::DefaultText));
    const bool isDifference = is(TextElement::ImportantDifference) || is(TextElement::UnimportantDifference)
        || is(TextElement::Replacement) || is(TextElement::Orphan);
    const bool hasBackground = isAny && !isSyntax && !is(TextElement::VisibleWhitespace) && !is(TextElement::Current)
        && !is(TextElement::Selection);
    const bool hasTextBackground = isSyntax || isDifference || is(TextElement::Selection);
    const bool hasText = isAny && !is(TextElement::LeftChange) && !is(TextElement::RightChange)
        && !is(TextElement::SameChange) && !is(TextElement::EditedOutput);
    for (QWidget* widget : std::initializer_list<QWidget*>{m_textLabel, m_text}) {
        widget->setVisible(hasText);
    }
    for (QWidget* widget : std::initializer_list<QWidget*>{m_backgroundLabel, m_background}) {
        widget->setVisible(hasBackground);
    }
    for (QWidget* widget : std::initializer_list<QWidget*>{m_textBackgroundLabel, m_textBackground}) {
        widget->setVisible(hasTextBackground);
    }
    m_bold->setVisible(isSyntax || isDifference);
    m_italic->setVisible(isSyntax || isDifference);
    m_stripes->setVisible(is(TextElement::DefaultText));
    m_systemSelection->setVisible(is(TextElement::Selection));
}

void FileViewColorsSection::takeCurrent()
{
    const QTreeWidgetItem* item = m_tree->currentItem();
    const int element = item == nullptr ? noElement : item->data(0, Qt::UserRole).toInt();
    if (m_showing || element == noElement) {
        return;
    }
    const TextStyle style{m_text->color(), m_background->color(), m_textBackground->color(), m_bold->isChecked(),
                          m_italic->isChecked()};
    if (element >= firstSyntaxElement) {
        m_colors.setSyntaxStyle(element - firstSyntaxElement, style);
    } else {
        m_colors.setStyle(static_cast<TextElement>(element), style);
    }
    m_colors.useStripes = m_stripes->isChecked();
    m_colors.useSystemSelection = m_systemSelection->isChecked();
}

void FileViewColorsSection::showFont()
{
    m_sample->setFont(scaledFont(m_font));
    m_sample->setToolTip(QStringLiteral("%1, %2").arg(m_font.family()).arg(m_font.pointSizeF()));
}

void FileViewColorsSection::pickFont()
{
    if (const std::optional<QFont> font = chooseFont(this, m_font, tr("Editor Font"))) {
        m_font = *font;
        showFont();
    }
}

void FileViewColorsSection::changeEvent(QEvent* event)
{
    SettingsSection::changeEvent(event);
    // The theme was changed on another page: these are the colors of the theme shown.
    if (event->type() == QEvent::PaletteChange) {
        m_colors = loadTextColors(m_settings, palette());
        showCurrent();
    }
}

void FileViewColorsSection::load()
{
    m_colors = loadTextColors(m_settings, palette());
    m_font = loadEditorFont(m_settings);
    showFont();
    showCurrent();
}

void FileViewColorsSection::apply()
{
    saveTextColors(m_settings, palette(), m_colors);
    saveEditorFont(m_settings, m_font);
    TextViewOptionsNotifier::instance().notify();
}

void FileViewColorsSection::showDefaults()
{
    m_colors = TextColors::forPalette(palette());
    addSyntaxColors(m_colors, palette());
    m_font = TextPaneSettings::defaultFont();
    showFont();
    showCurrent();
}

} // namespace chrono_compare
