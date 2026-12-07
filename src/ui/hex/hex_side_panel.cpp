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

#include "hex/hex_side_panel.h"

#include "frame/command_icon.h"
#include "hex/hex_formats.h"
#include "settings/scaled_sizes.h"

#include <QComboBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// hex_side_panel.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.11: Initial release

namespace chrono_compare {

HexSidePanel::HexSidePanel(HexSide side, HexSession& session, HexCursor& cursor, HexEditor& editor, QWidget* parent)
    : QWidget(parent)
    , m_side(side)
    , m_session(session)
    , m_path(new QComboBox)
    , m_open(new QToolButton)
    , m_save(new QToolButton)
    , m_infoBar(new QWidget)
    , m_date(new QLabel)
    , m_size(new QLabel)
    , m_format(new QToolButton)
    , m_error(new QLabel)
    , m_pane(new HexPane(side, session, cursor, editor))
{
    m_path->setEditable(true);
    m_path->setInsertPolicy(QComboBox::NoInsert);
    m_path->setCompleter(nullptr);
    m_path->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_path->setMinimumContentsLength(8);
    m_path->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_path->lineEdit()->setPlaceholderText(side == HexSide::Left ? tr("Left file") : tr("Right file"));
    m_open->setIcon(artIcon(QStringLiteral("hex-open")));
    m_open->setToolTip(tr("Open File"));
    m_open->setAutoRaise(true);
    m_save->setIcon(artIcon(QStringLiteral("hex-save")));
    m_save->setToolTip(tr("Save File"));
    m_save->setAutoRaise(true);
    auto* pathRow = new QHBoxLayout;
    pathRow->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(pathRow, 2);
    pathRow->addWidget(m_path);
    pathRow->addWidget(m_open);
    pathRow->addWidget(m_save);

    m_format->setAutoRaise(true);
    m_format->setPopupMode(QToolButton::InstantPopup);
    m_format->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_format->setToolTip(tr("File format"));
    m_format->setMenu(new QMenu(m_format));
    auto* infoRow = new QHBoxLayout(m_infoBar);
    setScaledMargins(infoRow, {4, 0, 4, 0});
    setScaledSpacing(infoRow, 16);
    infoRow->addWidget(m_date);
    infoRow->addWidget(m_size);
    infoRow->addWidget(m_format);
    infoRow->addStretch();

    m_error->setWordWrap(true);
    setScaledMargins(m_error, {6, 4, 6, 4});
    m_error->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_error->hide();

    auto* layout = new QVBoxLayout(this);
    setScaledMargins(layout, {0, 2, 0, 0});
    setScaledSpacing(layout, 2);
    layout->addLayout(pathRow);
    layout->addWidget(m_infoBar);
    layout->addWidget(m_error);
    layout->addWidget(m_pane, 1);
    setFocusProxy(m_pane);

    connect(m_path->lineEdit(), &QLineEdit::returnPressed, this, &HexSidePanel::enterPath);
    connect(m_path, &QComboBox::activated, this, &HexSidePanel::enterPath);
    connect(m_open, &QToolButton::clicked, this, &HexSidePanel::openRequested);
    connect(m_save, &QToolButton::clicked, this, &HexSidePanel::saveRequested);
    connect(m_format->menu(), &QMenu::aboutToShow, this, &HexSidePanel::fillFormats);
    connect(&session, &HexSession::sideChanged, this, [this](HexSide changed) {
        if (changed == m_side) {
            showSide();
        }
    });
    connect(&session, &HexSession::statusChanged, this, &HexSidePanel::showSide);
    showSide();
}

void HexSidePanel::setOptions(const HexViewOptions& options)
{
    m_infoBar->setVisible(options.showFileInfo);
    m_pane->setOptions(options);
}

void HexSidePanel::setRecentPaths(const QStringList& paths)
{
    const QString text = m_path->currentText();
    m_path->clear();
    m_path->addItems(paths);
    m_path->setEditText(text);
}

void HexSidePanel::enterPath()
{
    const QString path = m_path->currentText().trimmed();
    if (path != m_session.file(m_side).path) {
        emit pathEntered(path);
    }
    m_pane->setFocus();
}

QString HexSidePanel::infoText() const
{
    return m_error->isHidden() ? m_size->text() : m_error->text();
}

void HexSidePanel::showSide()
{
    const HexFile& file = m_session.file(m_side);
    // What the person is typing is left alone.
    if (!m_path->lineEdit()->hasFocus() || m_path->property("shown").toString() != file.path) {
        m_path->setEditText(file.path);
        m_path->setProperty("shown", file.path);
        m_path->lineEdit()->setCursorPosition(int(file.path.size()));
    }
    m_path->setToolTip(file.path);
    const HexSession::FileState state = m_session.fileState(m_side);
    const QDateTime time = QDateTime::fromMSecsSinceEpoch(file.stamp.modifiedNanoseconds / 1000000);
    const bool isFile = state == HexSession::FileState::Loaded && !file.path.isEmpty();
    m_date->setText(isFile ? QLocale().toString(time, QLocale::ShortFormat) : QString());
    m_size->setText(state == HexSession::FileState::Loading
                        ? tr("Loading...")
                        : tr("%1 bytes").arg(QLocale().toString(m_session.content(m_side).size())));
    m_format->setText(file.format ? file.format->name : QString());
    m_format->setVisible(file.format.has_value());
    m_save->setEnabled(m_session.isModified(m_side) && !m_session.isSaving());
    const QString error = state == HexSession::FileState::Failed ? file.error.reason : m_session.compareError();
    m_error->setText(error);
    m_error->setVisible(!error.isEmpty());
}

void HexSidePanel::fillFormats()
{
    QMenu* menu = m_format->menu();
    menu->clear();
    const HexSettings& settings = m_session.settings();
    const QString chosen =
        m_side == HexSide::Left || settings.sameFormat ? settings.leftFormat : settings.rightFormat;
    const auto add = [&](const QString& text, const QString& id) {
        QAction* action = menu->addAction(text);
        action->setCheckable(true);
        action->setChecked(id == chosen);
        connect(action, &QAction::triggered, this, [this, id] { emit formatChosen(id); });
    };
    add(tr("Detected"), {});
    for (const FileFormat& format : hexFileFormats()) {
        if (format.kind == FileFormatKind::Hex && format.enabled) {
            add(format.name, format.id);
        }
    }
}

} // namespace chrono_compare
