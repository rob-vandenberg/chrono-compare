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

#include "home/session_summary.h"

#include "frame/command_icon.h"
#include "frame/icon_label.h"
#include "frame/session_view_registry.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// session_summary.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.1.21: The picture follows the theme
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

constexpr int iconSize = 18;
constexpr int buttonWidth = 82;

} // namespace

SessionSummary::SessionSummary(QWidget* parent)
    : QWidget(parent)
    , m_icon(new IconLabel)
    , m_title(new QLabel)
    , m_paths(new QLabel)
    , m_open(new QPushButton(tr("Open")))
    , m_edit(new QPushButton(tr("Edit")))
{
    // Names and paths of the person's own are shown as they are, never as markup.
    for (QLabel* label : {m_title, m_paths}) {
        label->setTextFormat(Qt::PlainText);
        // A long path is cut off rather than making the window wider.
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }
    whenScaled(this, [this] {
        QFont font = programFontAtFullSize();
        font.setPointSizeF(font.pointSizeF() * 1.15);
        m_title->setFont(scaledFont(font));
    });
    setScaledMinimumWidth(m_open, buttonWidth);
    setScaledMinimumWidth(m_edit, buttonWidth);

    auto* top = new QHBoxLayout;
    top->addWidget(m_icon);
    top->addWidget(m_title, 1);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_open);
    buttons->addWidget(m_edit);
    buttons->addStretch();
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(m_paths);
    addScaledSpacing(layout, 12);
    layout->addLayout(buttons);

    connect(m_open, &QPushButton::clicked, this, &SessionSummary::openRequested);
    connect(m_edit, &QPushButton::clicked, this, &SessionSummary::editRequested);
}

void SessionSummary::show(const std::optional<SessionRecord>& record)
{
    for (QWidget* widget : {static_cast<QWidget*>(m_icon), static_cast<QWidget*>(m_title),
                            static_cast<QWidget*>(m_paths), static_cast<QWidget*>(m_open),
                            static_cast<QWidget*>(m_edit)}) {
        widget->setVisible(record.has_value());
    }
    if (!record) {
        return;
    }
    m_icon->setIcon(artIcon(sessionTypeIconName(record->type)), iconSize);
    m_title->setText(sessionTitle(*record));
    m_paths->setText(record->paths.join(QLatin1Char('\n')));
    m_paths->setVisible(!record->paths.isEmpty());
    m_open->setEnabled(SessionViewRegistry::instance().isAvailable(record->type));
}

} // namespace chrono_compare
