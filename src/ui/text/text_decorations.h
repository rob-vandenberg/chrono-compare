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

#include "text/text_colors.h"

#include <QList>
#include <QObject>
#include <QString>

#include <optional>

// --- Version ------------------------------------------------------------
// text_decorations.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// A part of a line in the colors of an element, such as a difference.
struct DecorationRun
{
    int start = 0;
    int length = 0;
    TextElement element = TextElement::ImportantDifference;
};

// A button in the gutter; `icon` is the name of an art file.
struct GutterButton
{
    int id = 0;
    QString icon;
    QString toolTip{};
    bool checked = false;
};

// Where a row stands in its section of differences.
enum class SectionPart { None, Single, First, Middle, Last };

struct RowDecoration
{
    std::optional<TextElement> element{}; // the background of the line
    bool differs = false;                 // syntax colors are left out
    QList<DecorationRun> runs{};
    QList<GutterButton> buttons{};
    SectionPart section = SectionPart::None;
    bool conflict = false; // the section is marked with a bar
};

// Tells a pane what a comparison found in its rows. Asked for the rows on
// screen each time they are drawn.
class TextDecorator : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    virtual RowDecoration decoration(int row) const = 0;
    // How many buttons a row can have at most: room is kept for them.
    virtual int buttonCount() const { return 1; }

signals:
    void changed();
};

// A part of a line that is an element of the grammar.
struct SyntaxRun
{
    int start = 0;
    int length = 0;
    int element = 0;
};

// Gives a pane the grammar elements of its lines.
class SyntaxSource : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    virtual QList<SyntaxRun> runs(int line) const = 0;
    // The name of the element at a place, for the strip below the pane.
    virtual QString elementName(int line, int column) const = 0;

signals:
    void changed();
};

} // namespace chrono_compare
