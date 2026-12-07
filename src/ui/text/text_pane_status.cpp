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

#include "text/text_pane_status.h"

#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "text/text_pane.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QScrollBar>

// --- Version ------------------------------------------------------------
// text_pane_status.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.16: Lines shown with numbers of their own
// v0.0.8: Initial release

namespace chrono_compare {

TextPaneStatus::TextPaneStatus(TextPane& pane)
    : QWidget(&pane)
    , m_pane(pane)
    , m_place(new QLabel(this))
    , m_element(new QLabel(this))
    , m_editing(new QLabel(this))
{
    auto* layout = new QHBoxLayout(this);
    setScaledMargins(layout, {4, 0, 4, 0});
    setScaledSpacing(layout, 6);
    layout->addWidget(m_place, 2);
    layout->addWidget(m_element, 3);
    layout->addWidget(m_editing, 3);
    whenScaled(this, [this] {
        QFont small = programFontAtFullSize();
        small.setPointSizeF(std::max(7.0, small.pointSizeF() - 1));
        for (QLabel* label : {m_place, m_element, m_editing}) {
            label->setFont(scaledFont(small));
            label->setMinimumWidth(1);
        }
    });
    connect(&pane, &TextPane::caretMoved, this, &TextPaneStatus::showState);
    connect(&pane, &TextPane::readOnlyChanged, this, &TextPaneStatus::showState);
    pane.addScrollBarWidget(this, Qt::AlignLeft);
    showState();
}

QSize TextPaneStatus::sizeHint() const
{
    return {std::min(scaledSize(400), m_pane.width() * 2 / 3), 10};
}

void TextPaneStatus::showState()
{
    m_place->setText(QStringLiteral("%1: %2").arg(m_pane.rows().shownNumber(m_pane.caret().line)).arg(m_pane.caretDisplayColumn() + 1));
    QString element;
    if (const SyntaxSource* source = m_pane.syntaxSource()) {
        element = source->elementName(m_pane.caret().line, m_pane.caret().column);
    }
    m_element->setText(element.isEmpty() ? tr("Default text") : element);
    m_editing->setText(m_pane.isReadOnly() ? tr("Editing disabled") : QString());
}

} // namespace chrono_compare
