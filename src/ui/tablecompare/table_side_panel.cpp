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

#include "tablecompare/table_side_panel.h"

#include "frame/command_icon.h"
#include "home/dropped_urls.h"
#include "settings/scaled_sizes.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDateTime>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// table_side_panel.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: No encoding where there is none
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr int nanosecondsPerMillisecond = 1000000;

QToolButton* flatButton(const QString& icon, const QString& tip)
{
    auto* button = new QToolButton;
    button->setAutoRaise(true);
    button->setIcon(artIcon(icon));
    button->setToolTip(tip);
    return button;
}

QToolButton* menuButton(const QString& tip)
{
    auto* button = new QToolButton;
    button->setAutoRaise(true);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setPopupMode(QToolButton::InstantPopup);
    button->setFocusPolicy(Qt::NoFocus);
    button->setToolTip(tip);
    button->setMenu(new QMenu(button));
    return button;
}

QString endingName(LineEnding ending)
{
    switch (ending) {
    case LineEnding::CarriageReturnLineFeed:
        return TableSidePanel::tr("PC");
    case LineEnding::CarriageReturn:
        return TableSidePanel::tr("MAC");
    default:
        return TableSidePanel::tr("UNIX");
    }
}

} // namespace

TableSidePanel::TableSidePanel(TableSide side, TableDisplay& display, TableCursor& cursor, TableEditor& editor,
                               TableColumnWidths& widths, QWidget* parent)
    : QWidget(parent)
    , m_side(side)
    , m_session(display.session())
    , m_grid(new TableGrid(side, display, cursor, editor, widths))
    , m_overlay(new PaneOverlay(m_grid))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 1);
    layout->addWidget(buildPathBar());
    layout->addWidget(buildInfo());
    layout->addWidget(m_grid, 1);
    setFocusProxy(m_grid);
    for (QWidget* widget :
         std::initializer_list<QWidget*>{this, m_grid->viewport(), m_path->lineEdit(), m_overlay}) {
        widget->setAcceptDrops(true);
        widget->installEventFilter(this);
    }
    connect(m_overlay, &PaneOverlay::cancelClicked, this, &TableSidePanel::cancelClicked);
    connect(&m_session, &TableSession::sideChanged, this, [this](TableSide changed) {
        if (changed == m_side) {
            showSide();
        }
    });
    connect(&m_session, &TableSession::statusChanged, this, &TableSidePanel::showOverlay);
    showSide();
}

QWidget* TableSidePanel::buildPathBar()
{
    auto* bar = new QWidget;
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_path = new QComboBox;
    m_path->setEditable(true);
    m_path->setInsertPolicy(QComboBox::NoInsert);
    m_path->setCompleter(nullptr);
    m_path->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_path->setMinimumContentsLength(8);
    m_path->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_path->view()->setTextElideMode(Qt::ElideMiddle);
    m_path->lineEdit()->setPlaceholderText(tr("Enter a file here"));
    m_open = flatButton(QStringLiteral("command-open-file"), tr("Open File"));
    m_open->setPopupMode(QToolButton::MenuButtonPopup);
    auto* menu = new QMenu(m_open);
    connect(menu->addAction(tr("&Open File...")), &QAction::triggered, this, &TableSidePanel::openClicked);
    connect(menu->addAction(tr("Open &Clipboard")), &QAction::triggered, this, &TableSidePanel::openClipboardClicked);
    m_open->setMenu(menu);
    m_save = flatButton(QStringLiteral("command-save-file"), tr("Save File"));
    layout->addWidget(m_path, 1);
    layout->addWidget(m_open);
    layout->addWidget(m_save);
    const auto enter = [this] {
        const QString path = m_path->currentText().trimmed();
        // Not a path at all when the side holds the clipboard: what is shown is what was not changed.
        if (path != m_path->property("shown").toString()) {
            emit pathEntered(path);
        }
    };
    connect(m_path->lineEdit(), &QLineEdit::returnPressed, this, enter);
    connect(m_path, &QComboBox::activated, this, enter);
    connect(m_open, &QToolButton::clicked, this, &TableSidePanel::openClicked);
    connect(m_save, &QToolButton::clicked, this, &TableSidePanel::saveClicked);
    return bar;
}

QWidget* TableSidePanel::buildInfo()
{
    m_info = new QWidget;
    auto* layout = new QHBoxLayout(m_info);
    setScaledMargins(layout, {4, 0, 4, 0});
    m_stamp = new QLabel;
    m_size = new QLabel;
    m_format = menuButton(tr("File format"));
    m_encoding = menuButton(tr("Encoding"));
    m_ending = new QLabel;
    for (QWidget* widget : std::initializer_list<QWidget*>{m_stamp, m_size, m_format, m_encoding, m_ending}) {
        widget->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
        layout->addWidget(widget);
    }
    for (QLabel* label : {m_stamp, m_size, m_ending}) {
        label->setTextFormat(Qt::PlainText);
        label->setMinimumWidth(1);
    }
    layout->addStretch(1);
    connect(m_format->menu(), &QMenu::aboutToShow, this, [this] { emit formatMenuAboutToShow(m_format->menu()); });
    connect(m_encoding->menu(), &QMenu::aboutToShow, this,
            [this] { emit encodingMenuAboutToShow(m_encoding->menu()); });
    return m_info;
}

void TableSidePanel::setHistory(const QStringList& paths)
{
    const QString text = m_path->currentText();
    const QSignalBlocker blocker(m_path);
    m_path->clear();
    m_path->addItems(paths);
    m_path->setCurrentIndex(-1);
    m_path->setEditText(text);
}

void TableSidePanel::setInfoVisible(bool visible)
{
    m_info->setVisible(visible);
}

QString TableSidePanel::infoText() const
{
    return m_session.side(m_side).content.error.reason;
}

void TableSidePanel::showSide()
{
    const TableSession::Side& side = m_session.side(m_side);
    const QString path = side.path.isEmpty() ? side.caption : side.path;
    // What the person is typing is left alone.
    if (!m_path->lineEdit()->hasFocus() || m_path->property("shown").toString() != path) {
        m_path->setEditText(path);
        m_path->setProperty("shown", path);
    }
    m_path->setToolTip(path);
    const bool isRead = side.state == TableSession::FileState::Loaded;
    const bool hasFile = isRead && !side.path.isEmpty() && side.content.exists;
    const FileStamp& stamp = side.content.stamp;
    const QDateTime time = QDateTime::fromMSecsSinceEpoch(stamp.modifiedNanoseconds / nanosecondsPerMillisecond);
    m_stamp->setText(hasFile                                  ? QLocale().toString(time, QLocale::ShortFormat)
                         : isRead && !side.path.isEmpty() ? tr("This file does not exist yet")
                                                              : QString());
    m_size->setText(hasFile ? tr("%1 bytes").arg(QLocale().toString(stamp.size)) : QString());
    m_format->setText(side.format.name);
    m_format->setVisible(!side.format.name.isEmpty());
    m_encoding->setVisible(isRead && !side.content.encoding.name.isEmpty());
    m_encoding->setText(side.content.encoding.byteOrderMark ? tr("%1 (BOM)").arg(side.content.encoding.name)
                                                            : side.content.encoding.name);
    m_ending->setText(isRead && side.content.canBeSaved ? endingName(side.content.newLineEnding) : QString());
    m_save->setEnabled(m_session.isModified(m_side) && !side.isSaving);
    showOverlay();
}

void TableSidePanel::showOverlay()
{
    const TableSession::Side& side = m_session.side(m_side);
    switch (side.state) {
    case TableSession::FileState::Loading:
        m_overlay->showProgress(tr("Loading..."), m_session.progress());
        break;
    case TableSession::FileState::Failed:
        m_overlay->showMessage(side.content.error.kind == FileErrorKind::Cancelled
                                   ? tr("The comparison was cancelled.")
                                   : tr("This file could not be read:\n%1\n\n%2").arg(side.path, side.content.error.reason));
        break;
    case TableSession::FileState::Empty:
    case TableSession::FileState::Loaded:
        if (m_session.isComparing() && !m_session.isCompared()) {
            m_overlay->showProgress(tr("Comparing..."), m_session.progress());
        } else if (!m_session.isCompared() && !m_session.compareError().isEmpty()) {
            m_overlay->showMessage(m_session.compareError());
        } else {
            m_overlay->hide();
        }
        break;
    }
}

bool TableSidePanel::eventFilter(QObject* watched, QEvent* event)
{
    const bool isDrop = event->type() == QEvent::Drop;
    if (isDrop || event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
        auto* drop = static_cast<QDropEvent*>(event);
        if (drop->mimeData()->hasUrls()) {
            const QStringList paths = localPaths(drop->mimeData());
            if (paths.isEmpty()) {
                drop->ignore();
                return true;
            }
            drop->acceptProposedAction();
            if (isDrop) {
                emit filesDropped(paths);
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace chrono_compare
