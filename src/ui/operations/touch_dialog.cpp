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

#include "operations/touch_dialog.h"

#include <QButtonGroup>
#include <QCalendarWidget>
#include <QGroupBox>
#include <QRadioButton>
#include <QTimeEdit>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// touch_dialog.cpp 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

TouchDialog::TouchDialog(const Setup& setup, QWidget* parent)
    : OperationDialog(tr("Touch"), tr("Change the timestamps of %1").arg(describe(setup.selection)), parent)
    , m_fromOtherSide(new QRadioButton(tr("&Copy timestamps from other side")))
    , m_setTo(new QRadioButton(tr("&Set timestamps to -->")))
    , m_currentTime(new QRadioButton(tr("Current system &time")))
    , m_lastTouch(new QRadioButton(tr("&Last touch")))
    , m_calendar(new QCalendarWidget)
    , m_time(new QTimeEdit)
{
    auto* what = new QButtonGroup(this);
    what->addButton(m_fromOtherSide);
    what->addButton(m_setTo);
    auto* defaults = new QGroupBox(tr("Default selection"));
    auto* defaultChoices = new QVBoxLayout(defaults);
    defaultChoices->addWidget(m_currentTime);
    defaultChoices->addWidget(m_lastTouch);
    auto* left = new QVBoxLayout;
    left->addWidget(m_fromOtherSide);
    left->addWidget(m_setTo);
    left->addWidget(defaults);
    left->addStretch();
    auto* right = new QVBoxLayout;
    right->addWidget(m_calendar);
    right->addWidget(m_time);
    auto* columns = new QHBoxLayout;
    columns->addLayout(left);
    columns->addLayout(right);
    content()->addLayout(columns);

    m_time->setDisplayFormat(QStringLiteral("HH:mm:ss"));
    m_fromOtherSide->setEnabled(setup.hasOtherSide);
    m_lastTouch->setEnabled(setup.lastTouch.isValid());
    (setup.startWithLastTouch && setup.lastTouch.isValid() ? m_lastTouch : m_currentTime)->setChecked(true);
    show(m_lastTouch->isChecked() ? setup.lastTouch : QDateTime::currentDateTime());
    connect(m_currentTime, &QRadioButton::clicked, this, [this] { show(QDateTime::currentDateTime()); });
    connect(m_lastTouch, &QRadioButton::clicked, this, [this, last = setup.lastTouch] { show(last); });

    const auto enable = [this](bool set) {
        m_calendar->setEnabled(set);
        m_time->setEnabled(set);
    };
    connect(m_setTo, &QRadioButton::toggled, this, enable);
    const bool copies = setup.copyFromOtherSide && setup.hasOtherSide;
    (copies ? m_fromOtherSide : m_setTo)->setChecked(true);
    enable(!copies);
}

void TouchDialog::show(const QDateTime& time)
{
    m_calendar->setSelectedDate(time.toLocalTime().date());
    m_time->setTime(time.toLocalTime().time());
}

std::optional<QDateTime> TouchDialog::time() const
{
    if (m_fromOtherSide->isChecked())
        return std::nullopt;
    const QTime time = m_time->time();
    return QDateTime(m_calendar->selectedDate(), QTime(time.hour(), time.minute(), time.second()));
}

bool TouchDialog::startsWithLastTouch() const
{
    return m_lastTouch->isChecked();
}

} // namespace chrono_compare::operations
