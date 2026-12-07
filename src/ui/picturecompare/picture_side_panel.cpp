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

#include "picturecompare/picture_side_panel.h"

#include "formats/file_format_library.h"
#include "frame/command_icon.h"
#include "picturecompare/picture_session.h"
#include "settings/scaled_sizes.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// picture_side_panel.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

PictureSidePanel::PictureSidePanel(PictureSide side, PictureSession& session, QWidget* parent)
    : QWidget(parent)
    , m_side(side)
    , m_session(session)
    , m_path(new QComboBox)
    , m_open(new QToolButton)
    , m_infoBar(new QWidget)
    , m_date(new QLabel)
    , m_bytes(new QLabel)
    , m_format(new QToolButton)
    , m_size(new QLabel)
{
    m_path->setEditable(true);
    m_path->setInsertPolicy(QComboBox::NoInsert);
    m_path->setCompleter(nullptr);
    m_path->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_path->setMinimumContentsLength(8);
    m_path->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_path->view()->setTextElideMode(Qt::ElideMiddle);
    m_path->lineEdit()->setPlaceholderText(tr("Enter a file here"));
    m_open->setIcon(artIcon(QStringLiteral("hex-open")));
    m_open->setToolTip(tr("Open File"));
    m_open->setAutoRaise(true);
    m_open->setPopupMode(QToolButton::MenuButtonPopup);
    auto* menu = new QMenu(m_open);
    connect(menu->addAction(tr("&Open File...")), &QAction::triggered, this, &PictureSidePanel::openRequested);
    connect(menu->addAction(tr("Open &Clipboard")), &QAction::triggered, this,
            &PictureSidePanel::openClipboardRequested);
    m_open->setMenu(menu);
    auto* pathRow = new QHBoxLayout;
    pathRow->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(pathRow, 2);
    pathRow->addWidget(m_path);
    pathRow->addWidget(m_open);

    m_format->setAutoRaise(true);
    m_format->setPopupMode(QToolButton::InstantPopup);
    m_format->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_format->setToolTip(tr("File format"));
    m_format->setMenu(new QMenu(m_format));
    auto* infoRow = new QHBoxLayout(m_infoBar);
    setScaledMargins(infoRow, {4, 0, 4, 0});
    setScaledSpacing(infoRow, 16);
    for (QWidget* widget : std::initializer_list<QWidget*>{m_date, m_bytes, m_format, m_size}) {
        infoRow->addWidget(widget);
    }
    infoRow->addStretch();

    auto* layout = new QVBoxLayout(this);
    setScaledMargins(layout, {0, 2, 0, 0});
    setScaledSpacing(layout, 2);
    layout->addLayout(pathRow);
    layout->addWidget(m_infoBar);

    connect(m_path->lineEdit(), &QLineEdit::returnPressed, this, &PictureSidePanel::enterPath);
    connect(m_path, &QComboBox::activated, this, &PictureSidePanel::enterPath);
    connect(m_open, &QToolButton::clicked, this, &PictureSidePanel::openRequested);
    connect(m_format->menu(), &QMenu::aboutToShow, this, &PictureSidePanel::fillFormats);
    connect(&session, &PictureSession::sideChanged, this, [this](PictureSide changed) {
        if (changed == m_side) {
            showSide();
        }
    });
    showSide();
}

void PictureSidePanel::setInfoVisible(bool visible)
{
    m_infoBar->setVisible(visible);
}

void PictureSidePanel::setRecentPaths(const QStringList& paths)
{
    const QString text = m_path->currentText();
    const QSignalBlocker blocker(m_path);
    m_path->clear();
    m_path->addItems(paths);
    m_path->setCurrentIndex(-1);
    m_path->setEditText(text);
}

void PictureSidePanel::enterPath()
{
    const QString path = m_path->currentText().trimmed();
    if (path != m_session.file(m_side).path) {
        emit pathEntered(path);
    }
}

QString PictureSidePanel::sizeText() const
{
    return m_size->text();
}

void PictureSidePanel::showSide()
{
    const PictureFile& file = m_session.file(m_side);
    // What the person is typing is left alone.
    if (!m_path->lineEdit()->hasFocus() || m_path->property("shown").toString() != file.path) {
        m_path->setEditText(file.path);
        m_path->setProperty("shown", file.path);
        m_path->lineEdit()->setCursorPosition(int(file.path.size()));
    }
    m_path->setToolTip(file.path);
    const bool isLoading = m_session.fileState(m_side) == PictureSession::FileState::Loading;
    const bool isFile = !isLoading && file.stamp.exists;
    const QDateTime time = QDateTime::fromMSecsSinceEpoch(file.stamp.modifiedNanoseconds / 1000000);
    m_date->setText(isFile ? QLocale().toString(time, QLocale::ShortFormat) : QString());
    m_bytes->setText(isLoading   ? tr("Loading...")
                         : isFile ? tr("%1 bytes").arg(QLocale().toString(file.stamp.size))
                                  : QString());
    m_format->setText(file.format ? file.format->name : QString());
    m_format->setVisible(file.format.has_value());
    const bool hasPicture = m_session.hasPicture(m_side);
    m_size->setText(hasPicture ? QStringLiteral("%1 x %2 x %3")
                                     .arg(file.pixels.width())
                                     .arg(file.pixels.height())
                                     .arg(file.depth)
                               : QString());
    QString tip = tr("Width x height x bits per pixel");
    if (file.pictureCount > 1) {
        tip += QLatin1Char('\n') + tr("The file holds %n pictures; one of them is compared.", nullptr, file.pictureCount);
    }
    m_size->setToolTip(tip);
}

void PictureSidePanel::fillFormats()
{
    QMenu* menu = m_format->menu();
    menu->clear();
    const PictureSettings& settings = m_session.settings();
    const QString chosen =
        m_side == PictureSide::Left || settings.sameFormat ? settings.leftFormat : settings.rightFormat;
    const auto add = [&](const QString& text, const QString& id) {
        QAction* action = menu->addAction(text);
        action->setCheckable(true);
        action->setChecked(id == chosen);
        connect(action, &QAction::triggered, this, [this, id] { emit formatChosen(id); });
    };
    add(tr("Detected"), {});
    for (const FileFormat& format : FileFormatLibrary::instance().formats()) {
        if (format.kind == FileFormatKind::Picture && format.enabled) {
            add(format.name, format.id);
        }
    }
}

} // namespace chrono_compare
