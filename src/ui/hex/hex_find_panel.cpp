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

#include "hex/hex_find_panel.h"

#include "frame/command_icon.h"
#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// hex_find_panel.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.1.21: The icons of the theme in use
// v0.0.11: Initial release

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

HexFindPanel::HexFindPanel(HexFinder& finder, QWidget* parent)
    : QWidget(parent)
    , m_finder(finder)
    , m_find(historyBox())
    , m_replace(historyBox())
    , m_kind(new QComboBox)
    , m_replaceLabel(new QLabel(tr("&Replace with:")))
    , m_replaceButton(new QPushButton(tr("R&eplace")))
    , m_replaceAllButton(new QPushButton(tr("Replace A&ll")))
    , m_matchCase(new QCheckBox(tr("&Match character case")))
    , m_wrap(new QCheckBox(tr("&Wrap search")))
    , m_left(new QCheckBox(tr("Le&ft side")))
    , m_right(new QCheckBox(tr("Ri&ght side")))
    , m_closeAutomatically(new QCheckBox(tr("Close a&utomatically")))
    , m_message(new QLabel)
{
    auto* findLabel = new QLabel(tr("F&ind:"));
    findLabel->setBuddy(m_find);
    m_replaceLabel->setBuddy(m_replace);
    m_kind->addItem(tr("Text"), int(HexSearchKind::Text));
    m_kind->addItem(tr("Unicode text"), int(HexSearchKind::UnicodeText));
    m_kind->addItem(tr("Hex bytes"), int(HexSearchKind::Bytes));
    m_kind->setToolTip(tr("What the text to find stands for"));
    for (QCheckBox* box : {m_wrap, m_left, m_right}) {
        box->setChecked(true);
    }
    auto* next = new QPushButton(tr("&Next"));
    auto* previous = new QPushButton(tr("&Previous"));
    auto* close = new QToolButton;
    close->setAutoRaise(true);
    close->setIcon(artIcon(QStringLiteral("command-close-tab")));
    close->setToolTip(tr("Close"));

    auto* layout = new QGridLayout(this);
    setScaledMargins(layout, {6, 4, 6, 4});
    layout->setColumnStretch(1, 1);
    layout->addWidget(findLabel, 0, 0);
    layout->addWidget(m_find, 0, 1);
    layout->addWidget(m_kind, 0, 2);
    layout->addWidget(next, 0, 3);
    layout->addWidget(previous, 0, 4);
    layout->addWidget(close, 0, 5);
    layout->addWidget(m_replaceLabel, 1, 0);
    layout->addWidget(m_replace, 1, 1, 1, 2);
    layout->addWidget(m_replaceButton, 1, 3);
    layout->addWidget(m_replaceAllButton, 1, 4);
    auto* options = new QHBoxLayout;
    setScaledSpacing(options, 14);
    for (QCheckBox* box : {m_matchCase, m_wrap, m_left, m_right, m_closeAutomatically}) {
        options->addWidget(box);
    }
    options->addWidget(m_message, 1);
    layout->addLayout(options, 2, 0, 1, 6);

    connect(m_find->lineEdit(), &QLineEdit::returnPressed, this, [this] { search(true); });
    connect(next, &QPushButton::clicked, this, [this] { search(true); });
    connect(previous, &QPushButton::clicked, this, [this] { search(false); });
    connect(close, &QToolButton::clicked, this, &HexFindPanel::closePanel);
    connect(m_replaceButton, &QPushButton::clicked, this, [this] {
        if (takeRequest()) {
            m_finder.replace();
        }
    });
    connect(m_replaceAllButton, &QPushButton::clicked, this, [this] {
        if (takeRequest()) {
            m_finder.replaceAll();
        }
    });
    connect(m_kind, &QComboBox::currentIndexChanged, this, [this] {
        m_matchCase->setEnabled(HexSearchKind(m_kind->currentData().toInt()) != HexSearchKind::Bytes);
    });
    connect(&finder, &HexFinder::message, m_message, &QLabel::setText);
    hide();
}

void HexFindPanel::open(bool replacing)
{
    m_replaceLabel->setVisible(replacing);
    m_replace->setVisible(replacing);
    m_replaceButton->setVisible(replacing);
    m_replaceAllButton->setVisible(replacing);
    m_message->clear();
    show();
    m_find->setFocus();
    m_find->lineEdit()->selectAll();
}

void HexFindPanel::setReplaceAllowed(bool allowed)
{
    m_replaceButton->setEnabled(allowed);
    m_replaceAllButton->setEnabled(allowed);
}

bool HexFindPanel::takeRequest()
{
    const auto kind = HexSearchKind(m_kind->currentData().toInt());
    const std::optional<QByteArray> bytes = searchBytes(m_find->currentText(), kind);
    if (!bytes) {
        m_message->setText(kind == HexSearchKind::Bytes ? tr("Hex bytes are pairs of the digits 0 to 9 and A to F.")
                                                        : tr("There is nothing to find."));
        return false;
    }
    // Nothing is a replacement too.
    const bool isNothing = m_replace->currentText().isEmpty();
    const std::optional<QByteArray> replacement =
        isNothing ? QByteArray() : searchBytes(m_replace->currentText(), kind);
    if (m_replace->isVisible() && !replacement) {
        m_message->setText(tr("Hex bytes are pairs of the digits 0 to 9 and A to F."));
        return false;
    }
    HexFindRequest request;
    request.pattern = {*bytes, kind != HexSearchKind::Bytes && !m_matchCase->isChecked()};
    request.replacement = replacement.value_or(QByteArray());
    request.wrap = m_wrap->isChecked();
    request.left = m_left->isChecked();
    request.right = m_right->isChecked();
    m_finder.setRequest(request);
    remember(*m_find);
    if (m_replace->isVisible()) {
        remember(*m_replace);
    }
    return true;
}

void HexFindPanel::search(bool forward)
{
    if (!takeRequest()) {
        return;
    }
    m_finder.find(forward);
    if (m_closeAutomatically->isChecked()) {
        closePanel();
    }
}

void HexFindPanel::closePanel()
{
    hide();
    emit closed();
}

void HexFindPanel::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        closePanel();
    } else {
        QWidget::keyPressEvent(event);
    }
}

} // namespace chrono_compare
