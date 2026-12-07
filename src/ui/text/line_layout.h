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

#pragma once

#include "text/text_metrics.h"

#include <QColor>
#include <QTextLayout>

#include <memory>
#include <vector>

// --- Version ------------------------------------------------------------
// line_layout.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

class QPainter;

namespace chrono_compare {

// A stretch of a line in one look. The stretches of a line follow each other.
struct StyledRun
{
    int start = 0;
    int length = 0;
    QColor text;
    QColor background;
    bool bold = false;
    bool italic = false;
};

// Where the characters of one line stand, and the parts it is wrapped in.
// A plain line in a fixed width font, and a very long one, is measured by
// itself; every other line by Qt, which knows every script.
class LineLayout
{
public:
    // wrapWidth 0: not wrapped.
    LineLayout(const QString& line, const TextMetrics& metrics, qreal wrapWidth);

    // Where each part starts when the line is wrapped; the first is 0.
    static std::vector<int> partStarts(QStringView line, const TextMetrics& metrics, qreal wrapWidth);

    // Measured by itself: its places go from left to right.
    bool isMeasuredByItself() const { return m_layouts.empty(); }
    int partCount() const { return int(m_starts.size()); }
    int partOf(int column) const;
    int partStart(int part) const { return m_starts[size_t(part)]; }
    int partEnd(int part) const;
    // From the start of its part.
    qreal xOf(int column, int part) const;
    qreal xOf(int column) const { return xOf(column, partOf(column)); }
    // The nearest place between two characters.
    int columnAt(int part, qreal x) const;
    qreal width() const;

    // Draws a part with its baseline at `origin`; only what is between the two
    // places is drawn.
    void draw(QPainter& painter, QPointF origin, int part, const std::vector<StyledRun>& runs, qreal left,
              qreal right) const;

private:
    void drawGrid(QPainter& painter, QPointF origin, int part, const std::vector<StyledRun>& runs, qreal left,
                  qreal right) const;

    QString m_text;
    const TextMetrics& m_metrics;
    std::vector<int> m_starts;
    std::vector<qreal> m_places;           // measured by itself: one per column, and the end
    // Measured by Qt: one per part, each knowing only the text of its part.
    std::vector<std::unique_ptr<QTextLayout>> m_layouts;
};

} // namespace chrono_compare
