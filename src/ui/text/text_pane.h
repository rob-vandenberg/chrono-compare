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

#include "text/line_layout.h"
#include "text/row_heights.h"
#include "text/text_colors.h"
#include "text/text_decorations.h"
#include "text/text_pane_settings.h"
#include "textdocument/line_bookmarks.h"
#include "textdocument/text_document.h"
#include "textdocument/text_row_model.h"

#include <QAbstractScrollArea>
#include <QCache>
#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <memory>
#include <optional>

// --- Version ------------------------------------------------------------
// text_pane.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

class QMimeData;

namespace chrono_compare {

class TextPaneLink;

// A rectangle of text, in rows and displayed columns.
struct BlockSelection
{
    int anchorRow = 0;
    int anchorColumn = 0;
    int caretRow = 0;
    int caretColumn = 0;
};

// The text editor of the file views: draws only what is on the screen, the rows
// its model gives it. The document, the models and the sources outlive it.
class TextPane : public QAbstractScrollArea
{
    Q_OBJECT

public:
    // Without rows every line of the document is a row.
    explicit TextPane(TextDocument& document, TextRowModel* rows = nullptr, QWidget* parent = nullptr);
    ~TextPane() override;

    TextDocument& document() const { return m_document; }
    TextRowModel& rows() const { return *m_rows; }
    const TextPaneSettings& settings() const { return m_settings; }
    void setSettings(const TextPaneSettings& settings);
    const TextColors& colors() const { return m_colors; }
    // Without this call the colors follow the windows' palette.
    void setColors(const TextColors& colors);
    void setDecorator(TextDecorator* decorator);
    void setSyntaxSource(SyntaxSource* source);
    void setBookmarks(LineBookmarks* bookmarks);
    LineBookmarks* bookmarks() const { return m_bookmarks; }
    SyntaxSource* syntaxSource() const { return m_syntax; }
    bool isReadOnly() const { return m_readOnly; }
    void setReadOnly(bool readOnly);
    bool isOverwriting() const { return m_overwriting; }
    void setOverwriting(bool overwriting);

    // The caret and what is selected.
    TextPosition caret() const { return m_caret; }
    TextSelection selection() const { return {m_anchor, m_caret}; }
    int caretRow() const;
    // Where the caret is displayed, with tabs.
    int caretDisplayColumn() const;
    bool hasSelection() const;
    // Sorted; only what is in shown rows. Several for a block.
    QList<TextRange> selectedRanges() const;
    QString selectedText() const;
    void setCaret(TextPosition position, bool select = false);
    void setCaretRow(int row, int column, bool select = false);
    void setSelection(const TextSelection& selection);
    // Several stretches at once, such as the lines that hold a match.
    void setSelectedRanges(const QList<TextRange>& ranges);
    void selectRows(int firstRow, int lastRow);
    void setBlockSelection(const BlockSelection& block);
    const std::optional<BlockSelection>& blockSelection() const { return m_block; }
    // The lines the selection touches, or the line of the caret.
    std::pair<int, int> selectedLines() const;

    void ensureCaretVisible();
    // Brings the row to the middle when it is not on the screen.
    void showRow(int row);
    int firstVisibleRow() const;
    int visibleRowCount() const;

    void insertText(const QString& text);
    // As typed: overwrites in overwrite mode.
    void typeText(const QString& text);

    // The place of the document at a point of the viewport.
    TextPosition positionAt(QPoint point) const;
    int rowAt(int y) const;
    QRect caretRectangle() const;
    // Where the text starts in the viewport when it is not scrolled.
    int textLeft() const;

    QSize sizeHint() const override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;

public slots:
    void undo();
    void redo();
    void cut();
    void copy();
    void paste();
    void deleteSelection();
    void selectAll();
    void deleteLine();
    void deleteToStartOfLine();
    void deleteToEndOfLine();
    void deleteWord();
    void deleteToStartOfWord();
    void deleteToEndOfWord();
    void insertLineBefore();
    void insertLineAfter();
    void increaseIndent();
    void decreaseIndent();
    void goToNextEdit();
    void goToPreviousEdit();
    void goTo(int line, int column);
    void goToBookmark(int number);
    void toggleBookmark(int number);
    void zoomIn();
    void zoomOut();
    void resetZoom();

signals:
    void caretMoved();
    void selectionChanged();
    void settingsChanged();
    void readOnlyChanged(bool readOnly);
    void overwritingChanged(bool overwriting);
    void activated();
    void gutterButtonClicked(int row, int id);
    // The person opens the hidden rows.
    void collapsedRowClicked(int row);
    void contextMenuRequested(const QPoint& globalPosition);
    // Up or Down in a pane that shows one line only.
    void leaveLineRequested(int step);

protected:
    bool event(QEvent* event) override;
    bool viewportEvent(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;
    void changeEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    bool focusNextPrevChild(bool next) override;

private:
    friend class TextPaneLink;

    enum class SelectUnit { Character, Word, Line };
    struct PanePlace
    {
        int row = 0;
        int part = 0;
        int column = 0;
    };

    // Geometry (text_pane_geometry.cpp)
    LineLayout& layoutOf(int line) const;
    qreal wrapWidth() const;
    const RowHeights& heights() const;
    std::vector<int> partsPerRow() const;
    void measureLines() const;
    void followMeasures(const TextChange& change);
    qreal widthOfLine(int line) const;
    void forgetMeasures();
    void updateScrollBars();
    int gutterWidth() const;
    int numbersWidth() const;
    QRect gutterRectangle() const;
    QRect textRectangle() const;
    int topLine() const;
    int yOfScreenLine(int screenLine) const;
    int screenLineAt(int y) const;
    PanePlace placeAt(QPoint point) const;
    PanePlace caretPlace() const;
    qreal xInRow(const PanePlace& place) const;
    int displayColumnAt(QPoint point) const;
    int buttonAt(QPoint point, int row) const;
    QRect buttonRectangle(int index, int y) const;
    QRect collapseBox(int y) const;

    // Caret (text_pane_cursor.cpp)
    TextPosition positionInGap(int row) const;
    TextPosition positionOf(int row, int column) const;
    void placeCaret(TextPosition position, int gapRow, bool select, bool keepX);
    void caretChanged(bool selectionWasThere);
    void moveHorizontally(bool forward, bool byWord, bool select);
    void moveVertically(int screenLines, bool select);
    void moveToLineEnd(bool end, bool select);
    void extendBlock(int rows, int columns);
    void selectTo(const PanePlace& place);
    TextRange unitAround(TextPosition position, SelectUnit unit) const;
    bool isInSelection(TextPosition position) const;
    QList<TextRange> blockRanges() const;
    QList<TextRange> shownPartsOf(const TextRange& range) const;
    bool moveByKey(QKeyEvent* event);

    // Editing (text_pane_edit.cpp)
    bool edit(EditKind kind, const std::function<void()>& change);
    // False: no line is shown at all.
    bool leaveHiddenLine();
    void fillGap();
    void removeSelected();
    void typeInBlock(const QString& text);
    void removeInBlock(bool backwards);
    void backspace();
    void deleteForwards();
    void newLine();
    void tabulator();
    void pasteFrom(const QMimeData& data);
    void pasteBlock(const QString& text);
    std::unique_ptr<QMimeData> selectedMimeData() const;
    void startDrag();
    void zoomTo(qreal pointSize);

    // Drawing (text_pane_paint.cpp)
    void paintRow(QPainter& painter, int row, int part, int y);
    void paintGutter(QPainter& painter, int row, int part, int y, const TextRow& textRow, const RowDecoration& decoration);
    void paintCollapsed(QPainter& painter, int row, int y, int hidden);
    void paintText(QPainter& painter, int row, int part, int y, const TextRow& textRow, const RowDecoration& decoration);
    void paintWhitespace(QPainter& painter, const LineLayout& layout, int line, int part, int y);
    void paintCaret(QPainter& painter);
    std::vector<StyledRun> styledRuns(int line, int row, const RowDecoration& decoration, int from, int to) const;

    void documentChanged(const TextChange& change);
    void rowsWereChanged();
    void contentWasReset();
    void restartBlink();
    bool isDimmed() const;

    TextDocument& m_document;
    TextRowModel* m_rows;
    TextPaneSettings m_settings;
    TextColors m_colors;
    bool m_ownColors = false;
    std::unique_ptr<TextMetrics> m_metrics;
    qreal m_normalPointSize = 10;
    QPointer<TextDecorator> m_decorator;
    QPointer<SyntaxSource> m_syntax;
    QPointer<LineBookmarks> m_bookmarks;
    QPointer<TextPaneLink> m_link;
    bool m_readOnly = false;
    bool m_overwriting = false;

    TextPosition m_caret;
    TextPosition m_anchor;
    int m_gapRow = -1; // the caret is in this row, which has no line
    QList<TextRange> m_moreRanges;
    std::optional<BlockSelection> m_block;
    qreal m_wantedX = -1; // where the caret wants to be when it moves up and down
    int m_editing = 0;

    mutable QCache<int, LineLayout> m_layouts{300};
    mutable RowHeights m_ownHeights;
    mutable std::vector<int> m_partsPerLine; // when wrapped
    mutable bool m_heightsKnown = false;
    mutable bool m_measured = false;
    mutable qreal m_widest = 0;
    qreal m_lastWrapWidth = 0;

    QTimer m_blink;
    bool m_caretShown = true;
    QString m_preedit;
    QTimer m_scrollTimer;
    SelectUnit m_selectUnit = SelectUnit::Character;
    TextRange m_unitStart;
    bool m_selecting = false;
    bool m_selectingBlock = false;
    bool m_selectingLines = false;
    bool m_mayDrag = false;
    QPoint m_pressed;
    QPoint m_doubleClicked;
    QElapsedTimer m_sinceDoubleClick;
    std::optional<TextPosition> m_dropPlace;
};

} // namespace chrono_compare
