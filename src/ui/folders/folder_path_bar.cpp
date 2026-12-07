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

#include "folders/folder_path_bar.h"

#include "frame/command_icon.h"
#include "remote/browse_button.h"
#include "settings/scaled_sizes.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QSettings>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// folder_path_bar.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Browse Using Profile
// v0.1.23: Every size follows the scale
// v0.0.15: For the center and the output of a merge
// v0.0.13: Without the buttons of Folder Compare
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

constexpr int mostPaths = 20;
constexpr const char* pathsKey = "folder-paths";

} // namespace

FolderPathBar::FolderPathBar(folders::Side side, QSettings& settings, QWidget* parent)
    : QWidget(parent)
    , m_settings(settings)
    , m_path(new QComboBox)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 1);
    m_path->setEditable(true);
    m_path->setInsertPolicy(QComboBox::NoInsert);
    m_path->setCompleter(nullptr);
    setScaledMinimumWidth(m_path, 80);
    m_path->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    // A folder dropped on it is a base folder, not text.
    m_path->setAcceptDrops(false);
    m_path->lineEdit()->setAcceptDrops(false);
    layout->addWidget(m_path, 1);
    m_load = addButton(QStringLiteral("folder-load"), tr("Load"));
    m_load->setEnabled(false);
    connect(m_load, &QToolButton::clicked, this, &FolderPathBar::enter);
    m_browse = addButton(QStringLiteral("folder-browse"), tr("Browse for Folder"));
    connect(m_browse, &QToolButton::clicked, this, &FolderPathBar::browseRequested);
    addProfileMenu(m_browse, [this] { emit browseUsingProfileRequested(); });
    connect(addButton(QStringLiteral("folder-up"), tr("Up One Level")), &QToolButton::clicked, this,
            &FolderPathBar::upRequested);
    if (side == folders::Side::Left) {
        addScaledSpacing(layout, 8);
        connect(addButton(QStringLiteral("folder-up-both"), tr("Up One Level on Both Sides")), &QToolButton::clicked,
                this, &FolderPathBar::upBothRequested);
    } else if (side == folders::Side::Right) {
        m_back = addButton(QStringLiteral("folder-back"), tr("Back"));
        m_forward = addButton(QStringLiteral("folder-forward"), tr("Forward"));
        connect(m_back, &QToolButton::clicked, this, &FolderPathBar::backRequested);
        connect(m_forward, &QToolButton::clicked, this, &FolderPathBar::forwardRequested);
        const auto addMenu = [this](QToolButton* button, void (FolderPathBar::*signal)(const QPoint&)) {
            button->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(button, &QWidget::customContextMenuRequested, this,
                    [this, button, signal] { emit(this->*signal)(button->mapToGlobal(QPoint(0, button->height()))); });
        };
        addMenu(m_back, &FolderPathBar::backMenuRequested);
        addMenu(m_forward, &FolderPathBar::forwardMenuRequested);
    }
    connect(m_path->lineEdit(), &QLineEdit::returnPressed, this, &FolderPathBar::enter);
    connect(m_path, &QComboBox::activated, this, &FolderPathBar::enter);
    connect(m_path, &QComboBox::editTextChanged, this,
            [this](const QString& text) {
                m_load->setEnabled(text != m_shown && (!text.isEmpty() || m_mayBeEmpty));
                emit pathEdited();
            });
    fillHistory(QString());
}

QToolButton* FolderPathBar::addButton(const QString& icon, const QString& toolTip)
{
    auto* button = new QToolButton;
    button->setIcon(artIcon(icon));
    button->setToolTip(toolTip);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus);
    layout()->addWidget(button);
    return button;
}

void FolderPathBar::setPlaceholder(const QString& text)
{
    m_path->lineEdit()->setPlaceholderText(text);
}

void FolderPathBar::showBrowseOnly(bool withLoad)
{
    const QList<QToolButton*> buttons = findChildren<QToolButton*>();
    for (QToolButton* button : buttons) {
        button->setVisible(button == m_browse || (withLoad && button == m_load));
    }
}

int FolderPathBar::buttonsWidth() const
{
    return width() - m_path->width();
}

QString FolderPathBar::path() const
{
    return m_path->currentText().trimmed();
}

void FolderPathBar::focusPath()
{
    m_path->setFocus();
    m_path->lineEdit()->selectAll();
}

void FolderPathBar::fillHistory(const QString& path)
{
    const QSignalBlocker blocker(m_path);
    m_path->clear();
    m_path->addItems(m_settings.value(QLatin1String(pathsKey)).toStringList());
    m_path->setEditText(path);
}

void FolderPathBar::setPath(const QString& path)
{
    m_shown = path;
    if (!path.isEmpty()) {
        QStringList paths = m_settings.value(QLatin1String(pathsKey)).toStringList();
        paths.removeAll(path);
        paths.prepend(path);
        m_settings.setValue(QLatin1String(pathsKey), paths.mid(0, mostPaths));
    }
    fillHistory(path);
    m_load->setEnabled(false);
}

void FolderPathBar::setHistoryState(bool canGoBack, bool canGoForward)
{
    if (m_back != nullptr) {
        m_back->setEnabled(canGoBack);
        m_forward->setEnabled(canGoForward);
    }
}

void FolderPathBar::enter()
{
    emit pathEntered(path());
}

} // namespace chrono_compare
