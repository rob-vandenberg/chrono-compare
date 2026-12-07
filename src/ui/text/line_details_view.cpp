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

#include "text/line_details_view.h"

#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "text/line_ruler.h"
#include "text/text_metrics.h"
#include "text/text_pane.h"
#include "text/text_pane_link.h"

#include <QScrollBar>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// line_details_view.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

TextPaneSettings singleLineSettings(TextPaneSettings settings)
{
    settings.singleLine = true;
    settings.wordWrap = false;
    settings.visibleWhitespace = true;
    settings.lineNumbers = false;
    settings.showCurrentLine = false;
    settings.gutterOnRight = false;
    settings.columnLine = 0;
    settings.dimInactivePercent = 0;
    return settings;
}

} // namespace

SingleRowDecorator::SingleRowDecorator(TextDecorator* rows, const GutterButton& button, QObject* parent)
    : TextDecorator(parent)
    , m_rows(rows)
    , m_button(button)
{
    if (rows) {
        connect(rows, &TextDecorator::changed, this, &TextDecorator::changed);
    }
}

void SingleRowDecorator::setRow(int row)
{
    m_row = row;
    emit changed();
}

RowDecoration SingleRowDecorator::decoration(int) const
{
    RowDecoration decoration = m_rows ? m_rows->decoration(m_row) : RowDecoration{};
    decoration.section = SectionPart::None;
    decoration.buttons.clear();
    if (!m_button.icon.isEmpty()) {
        decoration.buttons.append(m_button);
    }
    return decoration;
}

LineDetailsView::LineDetailsView(QWidget* parent)
    : QWidget(parent)
    , m_link(new TextPaneLink(this))
    , m_ruler(new LineRuler(this))
    , m_layout(new QVBoxLayout(this))
    , m_scrollBar(new QScrollBar(Qt::Horizontal, this))
{
    m_layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(m_layout, 1);
    m_layout->addWidget(m_ruler);
    m_layout->addWidget(m_scrollBar);
    m_ruler->hide();
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

TextPane& LineDetailsView::addSide(TextDocument& document, TextDecorator* decorator, const GutterButton& copyButton)
{
    const int side = int(m_sides.size());
    Side made;
    made.model = new SingleLineRowModel(document, this);
    made.decorator = new SingleRowDecorator(decorator, copyButton, this);
    made.pane = new TextPane(document, made.model, this);
    made.pane->setSettings(singleLineSettings({}));
    made.pane->setDecorator(made.decorator);
    m_link->add(*made.pane);
    m_layout->insertWidget(1 + side, made.pane);
    fitHeight(*made.pane);
    connect(made.pane, &TextPane::gutterButtonClicked, this, [this, side] { emit copyLineClicked(side); });
    connect(made.pane, &TextPane::leaveLineRequested, this, &LineDetailsView::rowStepRequested);
    QScrollBar* own = made.pane->horizontalScrollBar();
    connect(own, &QScrollBar::rangeChanged, this, &LineDetailsView::followScrollBar);
    connect(own, &QScrollBar::valueChanged, m_scrollBar, &QScrollBar::setValue);
    connect(m_scrollBar, &QScrollBar::valueChanged, own, &QScrollBar::setValue);
    if (side == 0) {
        m_ruler->setPane(made.pane);
    }
    m_sides.push_back(made);
    return *made.pane;
}

void LineDetailsView::followScrollBar()
{
    const QScrollBar* widest = nullptr;
    for (const Side& side : m_sides) {
        const QScrollBar* bar = side.pane->horizontalScrollBar();
        if (!widest || bar->maximum() > widest->maximum()) {
            widest = bar;
        }
    }
    if (widest) {
        m_scrollBar->setRange(0, widest->maximum());
        m_scrollBar->setPageStep(widest->pageStep());
        m_scrollBar->setSingleStep(widest->singleStep());
    }
}

void LineDetailsView::fitHeight(TextPane& pane)
{
    pane.setFixedHeight(TextMetrics(pane.settings()).lineHeight() + scaledSize(1));
}

void LineDetailsView::showRow(int row, const QList<int>& lines)
{
    for (size_t side = 0; side < m_sides.size(); ++side) {
        const int line = lines.value(qsizetype(side), -1);
        m_sides[side].decorator->setRow(row);
        if (m_sides[side].model->shownLine() != line) {
            m_sides[side].model->setLine(line);
            m_sides[side].pane->horizontalScrollBar()->setValue(0);
        }
        if (line >= 0 && m_sides[side].pane->caret().line != line) {
            m_sides[side].pane->setCaret({line, 0});
        }
    }
}

void LineDetailsView::setSettings(const TextPaneSettings& settings)
{
    for (const Side& side : m_sides) {
        side.pane->setSettings(singleLineSettings(settings));
        fitHeight(*side.pane);
    }
    m_ruler->update();
}

void LineDetailsView::setRulerVisible(bool visible)
{
    m_ruler->setVisible(visible);
}

} // namespace chrono_compare
