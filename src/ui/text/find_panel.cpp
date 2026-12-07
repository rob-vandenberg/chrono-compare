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

#include "text/find_panel.h"

#include "frame/command_icon.h"
#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// find_panel.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.1.21: The icons of the theme in use
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

constexpr int longestHistory = 20;

QComboBox* textBox(QWidget* parent)
{
    auto* box = new QComboBox(parent);
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);
    box->setMaxCount(longestHistory);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    // The history is a list to pick from, not something to be completed with.
    box->setCompleter(nullptr);
    return box;
}

QStringList itemsOf(const QComboBox& box)
{
    QStringList items;
    for (int i = 0; i < box.count(); ++i) {
        items.append(box.itemText(i));
    }
    return items;
}

} // namespace

FindPanel::FindPanel(TextFinder& finder, const QStringList& sideNames, QWidget* parent)
    : QWidget(parent)
    , m_finder(finder)
{
    auto* layout = new QGridLayout(this);
    setScaledMargins(layout, {6, 4, 6, 4});
    buildFindRow(*layout);
    buildReplaceRow(*layout);
    buildOptions(*layout, sideNames);
    layout->setColumnStretch(1, 1);
    connect(&m_finder, &TextFinder::message, m_message, &QLabel::setText);
    hide();
}

void FindPanel::buildFindRow(QGridLayout& layout)
{
    auto* label = new QLabel(tr("&Find:"), this);
    m_find = textBox(this);
    label->setBuddy(m_find);
    auto* previous = new QPushButton(tr("&Previous"), this);
    auto* next = new QPushButton(tr("&Next"), this);
    auto* all = new QPushButton(tr("Select &All"), this);
    auto* close = new QToolButton(this);
    close->setAutoRaise(true);
    close->setIcon(artIcon(QStringLiteral("command-close-tab")));
    close->setToolTip(tr("Close"));
    layout.addWidget(label, 0, 0);
    layout.addWidget(m_find, 0, 1);
    layout.addWidget(elementButton(), 0, 2);
    layout.addWidget(next, 0, 3);
    layout.addWidget(previous, 0, 4);
    layout.addWidget(all, 0, 5);
    layout.addWidget(close, 0, 6);
    connect(m_find->lineEdit(), &QLineEdit::returnPressed, this, [this] { search(true); });
    connect(next, &QPushButton::clicked, this, [this] { search(true); });
    connect(previous, &QPushButton::clicked, this, [this] { search(false); });
    connect(all, &QPushButton::clicked, this, [this] {
        takeRequest();
        if (m_finder.selectAll() > 0 && m_closeAutomatically->isChecked()) {
            closePanel();
        }
    });
    connect(close, &QToolButton::clicked, this, &FindPanel::closePanel);
}

QWidget* FindPanel::elementButton()
{
    m_elements = new QToolButton(this);
    m_elements->setArrowType(Qt::DownArrow);
    m_elements->setPopupMode(QToolButton::InstantPopup);
    m_elements->setToolTip(tr("Insert Regular Expression Element"));
    auto* menu = new QMenu(m_elements);
    const auto add = [this, menu](const QString& element, const QString& meaning) {
        QAction* action = menu->addAction(QStringLiteral("%1\t%2").arg(meaning, element));
        connect(action, &QAction::triggered, this, [this, element] {
            m_regularExpression->setChecked(true);
            m_find->lineEdit()->insert(element);
            m_find->setFocus();
        });
    };
    add(QStringLiteral("."), tr("Any character"));
    add(QStringLiteral("\\w"), tr("Letter, digit or underscore"));
    add(QStringLiteral("\\d"), tr("Digit"));
    add(QStringLiteral("\\s"), tr("Whitespace"));
    add(QStringLiteral("\\t"), tr("Tab"));
    menu->addSeparator();
    add(QStringLiteral("^"), tr("Start of line"));
    add(QStringLiteral("$"), tr("End of line"));
    menu->addSeparator();
    add(QStringLiteral("*"), tr("Zero or more times"));
    add(QStringLiteral("+"), tr("One or more times"));
    add(QStringLiteral("?"), tr("Zero or one time"));
    menu->addSeparator();
    add(QStringLiteral("[]"), tr("One of the characters"));
    add(QStringLiteral("[^]"), tr("None of the characters"));
    add(QStringLiteral("|"), tr("Or"));
    add(QStringLiteral("()"), tr("Group"));
    m_elements->setMenu(menu);
    return m_elements;
}

void FindPanel::buildReplaceRow(QGridLayout& layout)
{
    m_replaceLabel = new QLabel(tr("&Replace with:"), this);
    m_replace = textBox(this);
    m_replaceLabel->setBuddy(m_replace);
    m_replaceButton = new QPushButton(tr("R&eplace"), this);
    m_replaceAllButton = new QPushButton(tr("Replace A&ll"), this);
    layout.addWidget(m_replaceLabel, 1, 0);
    layout.addWidget(m_replace, 1, 1, 1, 2);
    layout.addWidget(m_replaceButton, 1, 3);
    layout.addWidget(m_replaceAllButton, 1, 4, 1, 2);
    connect(m_replaceButton, &QPushButton::clicked, this, [this] {
        takeRequest();
        m_finder.replaceNext();
    });
    connect(m_replaceAllButton, &QPushButton::clicked, this, [this] {
        takeRequest();
        m_finder.replaceAll();
    });
}

void FindPanel::buildOptions(QGridLayout& layout, const QStringList& sideNames)
{
    auto* options = new QHBoxLayout;
    setScaledSpacing(options, 12);
    const auto add = [this, options](const QString& text) {
        auto* box = new QCheckBox(text, this);
        options->addWidget(box);
        return box;
    };
    m_regularExpression = add(tr("Re&gular expression"));
    m_matchCase = add(tr("&Match character case"));
    m_wholeWords = add(tr("&Whole words only"));
    m_wrap = add(tr("Wra&p search"));
    m_wrap->setChecked(true);
    if (sideNames.size() > 1) {
        addScaledSpacing(options, 8);
        options->addWidget(new QLabel(tr("Sides:"), this));
        for (const QString& name : sideNames) {
            m_sides.append(add(name));
            m_sides.last()->setChecked(true);
        }
    }
    m_closeAutomatically = add(tr("&Close automatically"));
    options->addStretch(1);
    layout.addLayout(options, 2, 0, 1, 7);
    m_message = new QLabel(this);
    m_message->setObjectName(QStringLiteral("findMessage"));
    m_message->setTextFormat(Qt::PlainText);
    layout.addWidget(m_message, 3, 0, 1, 7);
}

void FindPanel::open(bool replace, bool useCurrentWord)
{
    const QString suggested = m_finder.suggestedText(useCurrentWord);
    if (!suggested.isEmpty()) {
        m_find->setEditText(suggested);
    }
    const bool showReplace = replace && m_replaceAllowed;
    for (QWidget* widget : {static_cast<QWidget*>(m_replaceLabel), static_cast<QWidget*>(m_replace),
                            static_cast<QWidget*>(m_replaceButton), static_cast<QWidget*>(m_replaceAllButton)}) {
        widget->setVisible(showReplace);
    }
    m_message->clear();
    show();
    m_find->setFocus();
    m_find->lineEdit()->selectAll();
}

void FindPanel::remember(QComboBox& box)
{
    const QString text = box.currentText();
    if (text.isEmpty()) {
        return;
    }
    if (const int known = box.findText(text, Qt::MatchFixedString | Qt::MatchCaseSensitive); known >= 0) {
        box.removeItem(known);
    }
    box.insertItem(0, text);
    box.setCurrentIndex(0);
    box.setEditText(text);
}

void FindPanel::takeRequest()
{
    remember(*m_find);
    if (m_replace->isVisible()) {
        remember(*m_replace);
    }
    FindRequest request;
    request.search.text = m_find->currentText();
    request.search.regularExpression = m_regularExpression->isChecked();
    request.search.matchCase = m_matchCase->isChecked();
    request.search.wholeWords = m_wholeWords->isChecked();
    request.search.wrap = m_wrap->isChecked();
    request.replaceWith = m_replace->currentText();
    for (int side = 0; side < m_sides.size(); ++side) {
        if (m_sides.at(side)->isChecked()) {
            request.sides.append(side);
        }
    }
    m_finder.setRequest(request);
}

void FindPanel::search(bool forward)
{
    takeRequest();
    const bool found = forward ? m_finder.findNext() : m_finder.findPrevious();
    if (found && m_closeAutomatically->isChecked()) {
        closePanel();
    }
}

void FindPanel::closePanel()
{
    hide();
    emit closed();
}

void FindPanel::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        closePanel();
        return;
    }
    QWidget::keyPressEvent(event);
}

QStringList FindPanel::findHistory() const
{
    return itemsOf(*m_find);
}

QStringList FindPanel::replaceHistory() const
{
    return itemsOf(*m_replace);
}

void FindPanel::setHistory(const QStringList& find, const QStringList& replace)
{
    m_find->clear();
    m_find->addItems(find);
    m_find->setEditText({});
    m_replace->clear();
    m_replace->addItems(replace);
    m_replace->setEditText({});
}

} // namespace chrono_compare
