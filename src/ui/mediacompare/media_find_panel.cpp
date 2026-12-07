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

#include "mediacompare/media_find_panel.h"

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
#include <QToolButton>

// --- Version ------------------------------------------------------------
// media_find_panel.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr int longestHistory = 20;

} // namespace

MediaFindPanel::MediaFindPanel(QWidget* parent)
    : QWidget(parent)
    , m_find(new QComboBox)
    , m_matchCase(new QCheckBox(tr("&Match character case")))
    , m_wrap(new QCheckBox(tr("&Wrap search")))
    , m_left(new QCheckBox(tr("Le&ft side")))
    , m_right(new QCheckBox(tr("Ri&ght side")))
    , m_closeAutomatically(new QCheckBox(tr("Close a&utomatically")))
    , m_message(new QLabel)
{
    m_find->setEditable(true);
    m_find->setInsertPolicy(QComboBox::NoInsert);
    m_find->setCompleter(nullptr);
    m_find->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    for (QCheckBox* box : {m_wrap, m_left, m_right}) {
        box->setChecked(true);
    }
    auto* label = new QLabel(tr("F&ind:"));
    label->setBuddy(m_find);
    auto* next = new QPushButton(tr("&Next"));
    auto* previous = new QPushButton(tr("&Previous"));
    auto* close = new QToolButton;
    close->setAutoRaise(true);
    close->setIcon(artIcon(QStringLiteral("command-close-tab")));
    close->setToolTip(tr("Close"));
    m_message->setTextFormat(Qt::PlainText);

    auto* layout = new QGridLayout(this);
    setScaledMargins(layout, {6, 4, 6, 4});
    layout->setColumnStretch(1, 1);
    layout->addWidget(label, 0, 0);
    layout->addWidget(m_find, 0, 1);
    layout->addWidget(next, 0, 2);
    layout->addWidget(previous, 0, 3);
    layout->addWidget(close, 0, 4);
    auto* options = new QHBoxLayout;
    setScaledSpacing(options, 14);
    for (QCheckBox* box : {m_matchCase, m_wrap, m_left, m_right, m_closeAutomatically}) {
        options->addWidget(box);
    }
    options->addWidget(m_message, 1);
    layout->addLayout(options, 1, 0, 1, 5);

    connect(m_find->lineEdit(), &QLineEdit::returnPressed, this, [this] { search(true); });
    connect(next, &QPushButton::clicked, this, [this] { search(true); });
    connect(previous, &QPushButton::clicked, this, [this] { search(false); });
    connect(close, &QToolButton::clicked, this, &MediaFindPanel::closePanel);
    hide();
}

void MediaFindPanel::open()
{
    m_message->clear();
    show();
    m_find->setFocus();
    m_find->lineEdit()->selectAll();
}

MediaFindRequest MediaFindPanel::request() const
{
    return {m_find->currentText(), m_matchCase->isChecked(), m_wrap->isChecked(), m_left->isChecked(),
            m_right->isChecked()};
}

void MediaFindPanel::setText(const QString& text)
{
    m_find->setEditText(text);
}

void MediaFindPanel::showMessage(const QString& text)
{
    m_message->setText(text);
}

QString MediaFindPanel::messageText() const
{
    return m_message->text();
}

void MediaFindPanel::search(bool forward)
{
    const QString text = m_find->currentText();
    if (text.isEmpty()) {
        showMessage(tr("There is nothing to find."));
        return;
    }
    if (const int place = m_find->findText(text, Qt::MatchExactly | Qt::MatchCaseSensitive); place >= 0) {
        m_find->removeItem(place);
    }
    m_find->insertItem(0, text);
    m_find->setCurrentIndex(0);
    while (m_find->count() > longestHistory) {
        m_find->removeItem(m_find->count() - 1);
    }
    m_message->clear();
    emit findRequested(forward);
    if (m_closeAutomatically->isChecked() && m_message->text().isEmpty()) {
        closePanel();
    }
}

void MediaFindPanel::closePanel()
{
    hide();
    emit closed();
}

void MediaFindPanel::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        closePanel();
    } else {
        QWidget::keyPressEvent(event);
    }
}

} // namespace chrono_compare
