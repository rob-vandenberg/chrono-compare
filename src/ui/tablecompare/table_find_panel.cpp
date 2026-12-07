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

#include "tablecompare/table_find_panel.h"

#include "frame/command_icon.h"
#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// table_find_panel.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Tells while it searches; finding waits while other work runs
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr int longestHistory = 20;

QComboBox* historyBox()
{
    auto* box = new QComboBox;
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);
    box->setCompleter(nullptr);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    return box;
}

void remember(QComboBox& box)
{
    const QString text = box.currentText();
    if (const int place = box.findText(text, Qt::MatchExactly | Qt::MatchCaseSensitive); place >= 0) {
        box.removeItem(place);
    }
    box.insertItem(0, text);
    box.setCurrentIndex(0);
    while (box.count() > longestHistory) {
        box.removeItem(box.count() - 1);
    }
}

} // namespace

TableFindPanel::TableFindPanel(TableFinder& finder, QWidget* parent)
    : QWidget(parent)
    , m_finder(finder)
    , m_find(historyBox())
    , m_replace(historyBox())
    , m_next(new QPushButton(tr("&Next")))
    , m_previous(new QPushButton(tr("&Previous")))
    , m_replaceLabel(new QLabel(tr("&Replace with:")))
    , m_replaceButton(new QPushButton(tr("R&eplace")))
    , m_replaceAllButton(new QPushButton(tr("Replace A&ll")))
    , m_regularExpression(new QCheckBox(tr("Regular e&xpression")))
    , m_matchCase(new QCheckBox(tr("&Match character case")))
    , m_wholeWords(new QCheckBox(tr("Wh&ole words only")))
    , m_wrap(new QCheckBox(tr("&Wrap search")))
    , m_left(new QCheckBox(tr("Le&ft side")))
    , m_right(new QCheckBox(tr("Ri&ght side")))
    , m_closeAutomatically(new QCheckBox(tr("Close a&utomatically")))
    , m_message(new QLabel)
{
    auto* findLabel = new QLabel(tr("F&ind:"));
    findLabel->setBuddy(m_find);
    m_replaceLabel->setBuddy(m_replace);
    m_message->setTextFormat(Qt::PlainText);
    for (QCheckBox* box : {m_wrap, m_left, m_right}) {
        box->setChecked(true);
    }
    auto* close = new QToolButton;
    close->setAutoRaise(true);
    close->setIcon(artIcon(QStringLiteral("command-close-tab")));
    close->setToolTip(tr("Close"));

    auto* layout = new QGridLayout(this);
    setScaledMargins(layout, {6, 4, 6, 4});
    layout->setColumnStretch(1, 1);
    layout->addWidget(findLabel, 0, 0);
    layout->addWidget(m_find, 0, 1);
    layout->addWidget(m_next, 0, 2);
    layout->addWidget(m_previous, 0, 3);
    layout->addWidget(close, 0, 4);
    layout->addWidget(m_replaceLabel, 1, 0);
    layout->addWidget(m_replace, 1, 1);
    layout->addWidget(m_replaceButton, 1, 2);
    layout->addWidget(m_replaceAllButton, 1, 3);
    auto* options = new QHBoxLayout;
    setScaledSpacing(options, 14);
    for (QCheckBox* box :
         {m_regularExpression, m_matchCase, m_wholeWords, m_wrap, m_left, m_right, m_closeAutomatically}) {
        options->addWidget(box);
    }
    options->addStretch(1);
    layout->addLayout(options, 2, 0, 1, 5);
    layout->addWidget(m_message, 3, 0, 1, 5);
    m_message->hide();

    connect(m_find->lineEdit(), &QLineEdit::returnPressed, this, [this] { search(true); });
    connect(m_next, &QPushButton::clicked, this, [this] { search(true); });
    connect(m_previous, &QPushButton::clicked, this, [this] { search(false); });
    connect(close, &QToolButton::clicked, this, &TableFindPanel::closePanel);
    connect(m_replaceButton, &QPushButton::clicked, this, [this] {
        takeRequest();
        m_finder.replace();
    });
    connect(m_replaceAllButton, &QPushButton::clicked, this, [this] {
        takeRequest();
        m_finder.replaceAll();
    });
    connect(&finder, &TableFinder::message, this, [this](const QString& text) {
        m_message->setText(text);
        m_message->setVisible(!text.isEmpty());
    });
    connect(&finder, &TableFinder::searching, this, [this](bool running) {
        if (running) {
            m_message->setText(tr("Searching..."));
            m_message->show();
        }
    });
    hide();
}

void TableFindPanel::open(bool replacing, const QString& suggested)
{
    for (QWidget* widget : std::initializer_list<QWidget*>{m_replaceLabel, m_replace, m_replaceButton, m_replaceAllButton}) {
        widget->setVisible(replacing);
    }
    m_message->hide();
    if (!suggested.isEmpty() && !suggested.contains(QLatin1Char('\n'))) {
        m_find->setEditText(suggested);
    }
    show();
    m_find->setFocus();
    m_find->lineEdit()->selectAll();
}

void TableFindPanel::setReplaceAllowed(bool allowed)
{
    m_replaceButton->setEnabled(allowed);
    m_replaceAllButton->setEnabled(allowed);
}

void TableFindPanel::setFindAllowed(bool allowed)
{
    m_next->setEnabled(allowed);
    m_previous->setEnabled(allowed);
}

void TableFindPanel::takeRequest()
{
    TableFindRequest request;
    request.search.text = m_find->currentText();
    request.search.regularExpression = m_regularExpression->isChecked();
    request.search.matchCase = m_matchCase->isChecked();
    request.search.wholeWords = m_wholeWords->isChecked();
    request.search.wrap = m_wrap->isChecked();
    request.replaceWith = m_replace->currentText();
    request.left = m_left->isChecked();
    request.right = m_right->isChecked();
    m_finder.setRequest(request);
    remember(*m_find);
    if (m_replace->isVisible()) {
        remember(*m_replace);
    }
}

void TableFindPanel::search(bool forward)
{
    takeRequest();
    m_finder.find(forward);
    if (m_closeAutomatically->isChecked()) {
        closePanel();
    }
}

void TableFindPanel::closePanel()
{
    hide();
    emit closed();
}

void TableFindPanel::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        closePanel();
    } else {
        QWidget::keyPressEvent(event);
    }
}

} // namespace chrono_compare
