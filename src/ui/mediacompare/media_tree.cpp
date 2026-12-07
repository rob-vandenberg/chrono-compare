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

#include "mediacompare/media_tree.h"

#include "home/dropped_urls.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QContextMenuEvent>
#include <QHeaderView>
#include <QPainter>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTextLayout>

#include <algorithm>

// --- Version ------------------------------------------------------------
// media_tree.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr double cellMargin = 4;
constexpr double rowMargin = 2;
constexpr double nameWidth = 200;

// Draws the names and values, with the parts that differ in their own color.
class MediaDelegate : public QStyledItemDelegate
{
public:
    explicit MediaDelegate(MediaTree& tree) : QStyledItemDelegate(&tree), m_tree(tree) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const MediaColors& colors = m_tree.colors();
        QString text = index.data().toString();
        QList<QTextLayout::FormatRange> formats;
        const auto addFormat = [&formats](int start, int length, const QColor& color) {
            QTextLayout::FormatRange range;
            range.start = start;
            range.length = length;
            range.format.setForeground(color);
            formats.append(range);
        };
        addFormat(0, int(text.size()), colors.text);
        if (index.column() == 1) {
            addDifferences(index, int(text.size()), addFormat);
        }
        if (m_tree.showsWhitespace()) {
            for (int i = 0; i < int(text.size()); ++i) {
                if (text.at(i) == QLatin1Char(' ') || text.at(i) == QLatin1Char('\t')) {
                    text[i] = text.at(i) == QLatin1Char(' ') ? QChar(0x00b7) : QChar(0x2192);
                    addFormat(i, 1, colors.whitespace);
                }
            }
        }
        QTextLayout layout(text, option.font, painter->device());
        QTextOption wrap;
        wrap.setWrapMode(QTextOption::NoWrap);
        layout.setTextOption(wrap);
        layout.setFormats(formats);
        layout.beginLayout();
        QTextLine line = layout.createLine();
        line.setLineWidth(1e6);
        layout.endLayout();
        painter->save();
        painter->setClipRect(option.rect);
        if (option.state & QStyle::State_Selected) {
            painter->fillRect(option.rect, colors.selection);
        }
        const double top = option.rect.top() + (option.rect.height() - line.height()) / 2;
        layout.draw(painter, QPointF(option.rect.left() + scaledSize(cellMargin), top));
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QFontMetrics metrics(m_tree.font());
        // The long ones are not measured whole.
        const QString text = index.data().toString().left(200);
        Q_UNUSED(option)
        return {metrics.horizontalAdvance(text) + 2 * scaledSize(cellMargin),
                metrics.height() + scaledSize(rowMargin)};
    }

private:
    template <typename Add>
    void addDifferences(const QModelIndex& index, int length, const Add& addFormat) const
    {
        const MediaColors& colors = m_tree.colors();
        const MediaRow* row = m_tree.rows().rowAt(index);
        const DifferenceKind kind = m_tree.rows().kindAt(index);
        if (row == nullptr || kind == DifferenceKind::Same) {
            return;
        }
        const QColor unimportant = colors.unimportantText;
        if (row->isOrphan()) {
            addFormat(0, length, kind == DifferenceKind::Important ? colors.orphanText : unimportant);
            return;
        }
        const bool isLeft = m_tree.rows().side() == MediaSide::Left;
        const QList<LineDifference> differences = m_tree.rows().differencesAt(index);
        for (const LineDifference& part : differences) {
            addFormat(isLeft ? part.leftStart : part.rightStart, isLeft ? part.leftLength : part.rightLength,
                      kind == DifferenceKind::Important ? colors.importantText : unimportant);
        }
    }

    MediaTree& m_tree;
};

} // namespace

MediaTree::MediaTree(MediaSide side, QWidget* parent)
    : QTreeView(parent)
    , m_rows(new MediaRowModel(side, this))
    , m_colors(MediaColors::standard(palette()))
{
    setModel(m_rows);
    setItemDelegate(new MediaDelegate(*this));
    setSelectionMode(ExtendedSelection);
    setSelectionBehavior(SelectRows);
    setEditTriggers(NoEditTriggers);
    setUniformRowHeights(true);
    setAllColumnsShowFocus(true);
    setVerticalScrollMode(ScrollPerPixel);
    setAcceptDrops(true);
    setTextElideMode(Qt::ElideNone);
    header()->setSectionsMovable(false);
    header()->setStretchLastSection(true);
    setScaledSection(header(), 0, int(nameWidth));
    connect(m_rows, &QAbstractItemModel::modelReset, this, &QTreeView::expandAll);
    connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, this, &MediaTree::applyFont);
}

void MediaTree::setOptions(const MediaViewOptions& options, const MediaColors& colors)
{
    m_options = options;
    m_colors = colors;
    applyFont();
    // Only these colors are its own: the others follow the theme by themselves.
    QPalette own;
    own.setColor(QPalette::Base, colors.background);
    own.setColor(QPalette::Text, colors.text);
    own.setColor(QPalette::Active, QPalette::Highlight, colors.selection);
    own.setColor(QPalette::Inactive, QPalette::Highlight, colors.selection);
    setPalette(own);
    viewport()->update();
}

void MediaTree::applyFont()
{
    setFont(scaledFont(m_options.font()));
    scheduleDelayedItemsLayout();
}

QModelIndex MediaTree::sameIndex(const QModelIndex& index) const
{
    if (!index.isValid()) {
        return {};
    }
    const QModelIndex parent = index.parent();
    return m_rows->index(index.row(), 0, parent.isValid() ? m_rows->index(parent.row(), 0) : QModelIndex());
}

void MediaTree::linkTo(MediaTree& other)
{
    connect(selectionModel(), &QItemSelectionModel::currentChanged, &other, [&other](const QModelIndex& current) {
        other.selectionModel()->setCurrentIndex(other.sameIndex(current), QItemSelectionModel::NoUpdate);
        other.viewport()->update();
    });
    connect(this, &QTreeView::expanded, &other, [&other](const QModelIndex& i) { other.expand(other.sameIndex(i)); });
    connect(this, &QTreeView::collapsed, &other,
            [&other](const QModelIndex& i) { other.collapse(other.sameIndex(i)); });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, other.verticalScrollBar(), &QScrollBar::setValue);
    connect(header(), &QHeaderView::sectionResized, &other, [&other](int section, int, int size) {
        if (section == 0) {
            other.header()->resizeSection(0, size);
        }
    });
}

QList<int> MediaTree::selectedPlaces() const
{
    QList<int> places;
    const QModelIndexList indexes = selectionModel()->selectedRows();
    for (const QModelIndex& index : indexes) {
        if (const int place = m_rows->placeOf(index); place >= 0) {
            places.append(place);
        }
    }
    std::ranges::sort(places);
    return places;
}

QString MediaTree::selectedText() const
{
    QString text;
    for (const int place : selectedPlaces()) {
        if (const std::optional<MediaField>& field = m_rows->shown(place).field(m_rows->side())) {
            text += QStringLiteral("%1\t%2\n").arg(field->caption, field->value);
        }
    }
    return text;
}

void MediaTree::drawRow(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    const MediaRow* row = m_rows->rowAt(index);
    const DifferenceKind kind = m_rows->kindAt(index);
    const QRect whole(0, option.rect.top(), viewport()->width(), option.rect.height());
    const bool isGap = row != nullptr && !row->field(m_rows->side()) && m_showGaps;
    if (isGap) {
        painter->fillRect(whole, m_colors.background);
        painter->fillRect(whole, QBrush(m_colors.gap, Qt::BDiagPattern));
        if (selectionModel()->isRowSelected(index.row(), index.parent())) {
            QColor selection = m_colors.selection;
            selection.setAlphaF(0.6F);
            painter->fillRect(whole, selection);
        }
    } else if (row == nullptr || row->field(m_rows->side())) {
        const QColor background = kind == DifferenceKind::Same ? m_colors.background
            : kind == DifferenceKind::Unimportant              ? m_colors.unimportantBackground
            : row->isOrphan()                                  ? m_colors.orphanBackground
                                                               : m_colors.importantBackground;
        painter->fillRect(whole, background);
        QTreeView::drawRow(painter, option, index);
    }
    // The current item is seen on both sides.
    if (currentIndex().isValid() && index == currentIndex().siblingAtColumn(0)) {
        painter->setPen(m_colors.whitespace);
        painter->drawRect(whole.adjusted(0, 0, -1, -1));
    }
}

void MediaTree::focusInEvent(QFocusEvent* event)
{
    QTreeView::focusInEvent(event);
    emit focused();
}

void MediaTree::dragEnterEvent(QDragEnterEvent* event)
{
    if (!localPaths(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
    }
}

void MediaTree::dragMoveEvent(QDragMoveEvent* event)
{
    event->acceptProposedAction();
}

void MediaTree::dropEvent(QDropEvent* event)
{
    event->acceptProposedAction();
    emit pathsDropped(localPaths(event->mimeData()));
}

void MediaTree::contextMenuEvent(QContextMenuEvent* event)
{
    emit menuRequested(event->globalPos());
}

} // namespace chrono_compare
