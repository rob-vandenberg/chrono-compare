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

#include "textcompare/text_side_panel.h"

#include "frame/command_icon.h"
#include "home/dropped_urls.h"
#include "settings/scaled_sizes.h"
#include "text/text_pane_status.h"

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
#include <QProgressBar>
#include <QPushButton>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// text_side_panel.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Enter keeps the clipboard
// v0.1.23: Every size follows the scale
// v0.0.17: Shared with Text Merge
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

constexpr int longestHistory = 20;
constexpr int nanosecondsPerMillisecond = 1000000;

QToolButton* flatButton(const QString& icon, const QString& tip)
{
    auto* button = new QToolButton;
    button->setAutoRaise(true);
    button->setIcon(artIcon(icon));
    button->setToolTip(tip);
    return button;
}

QToolButton* menuButton()
{
    auto* button = new QToolButton;
    button->setAutoRaise(true);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setPopupMode(QToolButton::InstantPopup);
    button->setFocusPolicy(Qt::NoFocus);
    button->setMenu(new QMenu(button));
    return button;
}

QString endingName(const TextDocument& document)
{
    if (document.fileLineCount() == 0) {
        return {};
    }
    bool isMixed = false;
    // The first lines tell; the whole of a large file is not looked at each time.
    constexpr int linesLookedAt = 2000;
    for (int line = 0; line < std::min(document.fileLineCount(), linesLookedAt); ++line) {
        const LineEnding ending = document.ending(line);
        isMixed = isMixed
            || (ending != LineEnding::None && ending != LineEnding::Artificial && ending != document.newLineEnding());
    }
    if (isMixed) {
        return TextSidePanel::tr("Mixed");
    }
    switch (document.newLineEnding()) {
    case LineEnding::CarriageReturnLineFeed:
        return TextSidePanel::tr("PC");
    case LineEnding::CarriageReturn:
        return TextSidePanel::tr("MAC");
    default:
        return TextSidePanel::tr("UNIX");
    }
}

} // namespace

PaneOverlay::PaneOverlay(QWidget* covered)
    : QWidget(covered)
    , m_covered(covered)
    , m_label(new QLabel)
    , m_bar(new QProgressBar)
    , m_cancel(new QPushButton(tr("Cancel")))
{
    setAutoFillBackground(true);
    m_label->setTextFormat(Qt::PlainText);
    m_label->setWordWrap(true);
    m_label->setAlignment(Qt::AlignCenter);
    m_bar->setRange(0, 100);
    setScaledMaximumWidth(m_bar, 280);
    auto* layout = new QVBoxLayout(this);
    layout->addStretch(1);
    layout->addWidget(m_label);
    layout->addWidget(m_bar, 0, Qt::AlignHCenter);
    layout->addWidget(m_cancel, 0, Qt::AlignHCenter);
    layout->addStretch(1);
    connect(m_cancel, &QPushButton::clicked, this, &PaneOverlay::cancelClicked);
    covered->installEventFilter(this);
    place();
    hide();
}

void PaneOverlay::place()
{
    setGeometry(m_covered->rect());
}

bool PaneOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_covered && event->type() == QEvent::Resize) {
        place();
    }
    return QWidget::eventFilter(watched, event);
}

void PaneOverlay::showProgress(const QString& text, int percent)
{
    m_label->setText(text);
    m_bar->setValue(percent);
    m_bar->show();
    m_cancel->show();
    show();
    raise();
}

void PaneOverlay::showMessage(const QString& text)
{
    m_label->setText(text);
    m_bar->hide();
    m_cancel->hide();
    show();
    raise();
}

TextSidePanel::TextSidePanel(TextFileSide& side, TextRowModel& rows, QWidget* parent)
    : QWidget(parent)
    , m_side(side)
    , m_pane(new TextPane(side.document(), &rows))
    , m_overlay(new PaneOverlay(m_pane))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 1);
    m_bars = new QWidget;
    auto* bars = new QVBoxLayout(m_bars);
    bars->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(bars, 1);
    bars->addWidget(buildPathBar());
    bars->addWidget(buildInfo());
    layout->addWidget(m_bars);
    layout->addWidget(m_pane, 1);
    new TextPaneStatus(*m_pane);
    m_pane->setBookmarks(&side.bookmarks());
    // Files are dropped anywhere on the side; text is the pane's own.
    for (QWidget* widget : std::initializer_list<QWidget*>{this, m_bars, m_pane->viewport(), m_path->lineEdit(), m_overlay}) {
        widget->setAcceptDrops(true);
        widget->installEventFilter(this);
    }
    connect(&side, &TextFileSide::changed, this, &TextSidePanel::showFile);
    connect(&side.document(), &TextDocument::modifiedChanged, this, &TextSidePanel::showFile);
    showFile();
}

QWidget* TextSidePanel::buildPathBar()
{
    auto* bar = new QWidget;
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_path = new QComboBox;
    m_path->setEditable(true);
    m_path->setInsertPolicy(QComboBox::NoInsert);
    m_path->setMaxCount(longestHistory);
    m_path->setCompleter(nullptr);
    m_path->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_path->setMinimumContentsLength(8);
    m_path->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_path->view()->setTextElideMode(Qt::ElideMiddle);
    m_path->lineEdit()->setPlaceholderText(tr("Enter a file here"));
    m_open = flatButton(QStringLiteral("command-open-file"), tr("Open File"));
    m_open->setPopupMode(QToolButton::MenuButtonPopup);
    auto* menu = new QMenu(m_open);
    connect(menu->addAction(tr("&Open File...")), &QAction::triggered, this, &TextSidePanel::openClicked);
    connect(menu->addAction(tr("Open &Clipboard")), &QAction::triggered, this, &TextSidePanel::openClipboardClicked);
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
    connect(m_open, &QToolButton::clicked, this, &TextSidePanel::openClicked);
    connect(m_save, &QToolButton::clicked, this, &TextSidePanel::saveClicked);
    return bar;
}

QWidget* TextSidePanel::buildInfo()
{
    m_info = new QWidget;
    auto* layout = new QHBoxLayout(m_info);
    setScaledMargins(layout, {4, 0, 4, 0});
    m_stamp = new QLabel;
    m_size = new QLabel;
    m_format = menuButton();
    m_encoding = menuButton();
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

void TextSidePanel::setHistory(const QStringList& paths)
{
    const QString text = m_path->currentText();
    const QSignalBlocker blocker(m_path);
    m_path->clear();
    m_path->addItems(paths);
    m_path->setCurrentIndex(-1);
    m_path->setEditText(text);
}

void TextSidePanel::setInfoVisible(bool visible)
{
    m_info->setVisible(visible);
}

void TextSidePanel::setSaveVisible(bool visible)
{
    m_save->setVisible(visible);
}

void TextSidePanel::setPlaceholder(const QString& text)
{
    m_path->lineEdit()->setPlaceholderText(text);
}

QWidget* TextSidePanel::takeBars()
{
    layout()->removeWidget(m_bars);
    return m_bars;
}

void TextSidePanel::showFile()
{
    const QString path = m_side.path().isEmpty() ? m_side.caption() : m_side.path();
    if (m_path->currentText() != path) {
        m_path->setEditText(path);
    }
    m_path->setProperty("shown", path);
    const bool isRead = m_side.state() == TextFileSide::State::Ready;
    const bool hasFile = isRead && !m_side.path().isEmpty() && m_side.exists();
    const FileStamp& stamp = m_side.stamp();
    const QDateTime time = QDateTime::fromMSecsSinceEpoch(stamp.modifiedNanoseconds / nanosecondsPerMillisecond);
    m_stamp->setText(hasFile ? QLocale().toString(time, QLocale::ShortFormat)
                             : isRead && !m_side.path().isEmpty() ? tr("This file does not exist yet") : QString());
    m_size->setText(hasFile ? tr("%1 bytes").arg(QLocale().toString(stamp.size)) : QString());
    m_format->setText(m_side.format().name);
    m_format->setVisible(!m_side.format().name.isEmpty());
    m_encoding->setVisible(isRead);
    m_encoding->setText(m_side.encoding().byteOrderMark ? tr("%1 (BOM)").arg(m_side.encoding().name)
                                                        : m_side.encoding().name);
    m_ending->setText(isRead ? endingName(m_side.document()) : QString());
    m_save->setEnabled(m_side.isModified() && !m_side.isSaving());
}

bool TextSidePanel::eventFilter(QObject* watched, QEvent* event)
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
