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

#include "mediacompare/media_details.h"

#include "mediacompare/media_row_model.h"
#include "text/text_pane.h"

// --- Version ------------------------------------------------------------
// media_details.cpp 0.2.33

// --- Version history ----------------------------------------------------
// v0.2.33: The details follow the theme
// v0.2.25: Initial release

namespace chrono_compare {

class MediaDetailsDecorator : public TextDecorator
{
public:
    using TextDecorator::TextDecorator;

    void show(const RowDecoration& decoration)
    {
        m_decoration = decoration;
        emit changed();
    }
    RowDecoration decoration(int) const override { return m_decoration; }
    int buttonCount() const override { return 0; }

private:
    RowDecoration m_decoration;
};

MediaDetails::MediaDetails(QWidget* parent)
    : LineDetailsView(parent)
    , m_leftDecorator(new MediaDetailsDecorator(this))
    , m_rightDecorator(new MediaDetailsDecorator(this))
{
    for (TextPane* pane : {&addSide(m_left, m_leftDecorator, {}), &addSide(m_right, m_rightDecorator, {})}) {
        pane->setReadOnly(true);
        pane->setFocusPolicy(Qt::ClickFocus);
    }
    showItem(nullptr, DifferenceKind::Same, {});
}

void MediaDetails::showItem(const MediaRow* row, DifferenceKind kind, const QList<LineDifference>& differences)
{
    QList<int> lines;
    for (const MediaSide side : {MediaSide::Left, MediaSide::Right}) {
        const bool isLeft = side == MediaSide::Left;
        const std::optional<MediaField> field = row == nullptr ? std::nullopt : row->field(side);
        const QString text = field ? mediaDisplayText(field->value) : QString();
        (isLeft ? m_left : m_right).setLines({{text, LineEnding::None}});
        RowDecoration decoration;
        if (field && kind != DifferenceKind::Same) {
            const TextElement element = kind == DifferenceKind::Unimportant ? TextElement::UnimportantDifference
                : row->isOrphan()                                           ? TextElement::Orphan
                                                                            : TextElement::ImportantDifference;
            decoration.element = element;
            decoration.differs = true;
            if (row->isOrphan()) {
                decoration.runs.append({0, int(text.size()), element});
            }
            for (const LineDifference& part : differences) {
                decoration.runs.append({isLeft ? part.leftStart : part.rightStart,
                                        isLeft ? part.leftLength : part.rightLength, element});
            }
        }
        (isLeft ? m_leftDecorator : m_rightDecorator)->show(decoration);
        lines.append(0);
    }
    showRow(0, lines);
}

void MediaDetails::setColors(const MediaColors& colors, const QFont& font, const QPalette& palette)
{
    TextPaneSettings settings;
    settings.font = font;
    settings.useOrphanColor = true;
    settings.showGutter = false;
    setSettings(settings);
    for (const int side : {0, 1}) {
        pane(side).setColors(colors.textColors(palette));
    }
}

QString MediaDetails::text(MediaSide side) const
{
    return (side == MediaSide::Left ? m_left : m_right).line(0);
}

} // namespace chrono_compare
