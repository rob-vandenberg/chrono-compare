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

#include "textcompare/message_strip.h"

#include "frame/command_icon.h"
#include "settings/scaled_sizes.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QStyle>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// message_strip.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.1.21: The icons of the theme in use
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

constexpr int shownMilliseconds = 5000;

} // namespace

MessageStrip::MessageStrip(QWidget* parent)
    : QWidget(parent)
    , m_label(new QLabel)
{
    m_label->setTextFormat(Qt::PlainText);
    m_label->setWordWrap(true);
    auto* close = new QToolButton;
    close->setAutoRaise(true);
    close->setIcon(artIcon(QStringLiteral("command-close-tab")));
    close->setToolTip(tr("Close"));
    close->setFocusPolicy(Qt::NoFocus);
    auto* layout = new QHBoxLayout(this);
    setScaledMargins(layout, {6, 2, 2, 2});
    layout->addWidget(m_label, 1);
    layout->addWidget(close);
    setAutoFillBackground(true);
    setBackgroundRole(QPalette::ToolTipBase);
    m_label->setForegroundRole(QPalette::ToolTipText);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &QWidget::hide);
    connect(close, &QToolButton::clicked, this, &QWidget::hide);
    hide();
}

void MessageStrip::showText(const QString& text)
{
    showLasting(text);
    m_timer.start(shownMilliseconds);
}

void MessageStrip::showLasting(const QString& text)
{
    m_timer.stop();
    m_label->setText(text);
    show();
}

QString MessageStrip::text() const
{
    return m_label->text();
}

} // namespace chrono_compare
