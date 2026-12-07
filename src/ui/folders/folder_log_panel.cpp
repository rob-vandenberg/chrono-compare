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

#include "folders/folder_log_panel.h"

#include "folders/folder_columns.h"
#include "frame/command_icon.h"
#include "settings/scaled_sizes.h"

#include <QClipboard>
#include <QDateTime>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QListWidget>
#include <QMenu>
#include <QSaveFile>
#include <QScrollBar>
#include <QShortcut>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// folder_log_panel.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

constexpr int mostLines = 5000;

// Nothing when it went well.
QString saveLines(const QString& path, const QByteArray& text)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size() || !file.commit()) {
        return file.errorString();
    }
    return {};
}

} // namespace

FolderLogPanel::FolderLogPanel(QWidget* parent)
    : QWidget(parent)
    , m_list(new QListWidget)
{
    const auto button = [this](const QString& icon, const QString& toolTip) {
        auto* made = new QToolButton;
        made->setIcon(artIcon(icon));
        made->setToolTip(toolTip);
        made->setAutoRaise(true);
        made->setFocusPolicy(Qt::NoFocus);
        return made;
    };
    auto* options = button(QStringLiteral("folder-log-options"), tr("Log Options"));
    auto* saving = button(QStringLiteral("folder-log-save"), tr("Save Log"));
    connect(options, &QToolButton::clicked, this, &FolderLogPanel::showMenu);
    connect(saving, &QToolButton::clicked, this, &FolderLogPanel::save);
    auto* buttons = new QVBoxLayout;
    setScaledMargins(buttons, {0, 2, 0, 0});
    setScaledSpacing(buttons, 2);
    buttons->addWidget(options);
    buttons->addWidget(saving);
    buttons->addStretch();
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 1);
    layout->addLayout(buttons);
    layout->addWidget(m_list, 1);
    m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_list->setUniformItemSizes(true);
    m_list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QWidget::customContextMenuRequested, this, &FolderLogPanel::showMenu);
    auto* copy = new QShortcut(QKeySequence::Copy, m_list);
    copy->setContext(Qt::WidgetShortcut);
    connect(copy, &QShortcut::activated, this, &FolderLogPanel::copySelected);
}

void FolderLogPanel::setScheme(const FolderColorScheme& scheme)
{
    QPalette colors = m_list->palette();
    colors.setColor(QPalette::Base, scheme.logBackground);
    m_list->setPalette(colors);
}

void FolderLogPanel::add(const QString& text)
{
    const bool atEnd = m_list->verticalScrollBar()->value() == m_list->verticalScrollBar()->maximum();
    if (m_list->count() >= mostLines) {
        delete m_list->takeItem(0);
    }
    m_list->addItem(QStringLiteral("%1  %2").arg(folderTimeText(QDateTime::currentMSecsSinceEpoch()), text));
    if (atEnd) {
        m_list->scrollToBottom();
    }
}

QStringList FolderLogPanel::lines() const
{
    QStringList result;
    for (int row = 0; row < m_list->count(); ++row) {
        result.append(m_list->item(row)->text());
    }
    return result;
}

void FolderLogPanel::showMenu()
{
    QMenu menu(this);
    connect(menu.addAction(tr("&Copy")), &QAction::triggered, this, &FolderLogPanel::copySelected);
    connect(menu.addAction(tr("Select &All")), &QAction::triggered, m_list, &QListWidget::selectAll);
    connect(menu.addAction(tr("C&lear Log")), &QAction::triggered, m_list, &QListWidget::clear);
    connect(menu.addAction(tr("&Save Log...")), &QAction::triggered, this, &FolderLogPanel::save);
    menu.exec(QCursor::pos());
}

void FolderLogPanel::copySelected() const
{
    QStringList texts;
    for (int row = 0; row < m_list->count(); ++row) {
        if (m_list->item(row)->isSelected()) {
            texts.append(m_list->item(row)->text());
        }
    }
    if (!texts.isEmpty()) {
        QGuiApplication::clipboard()->setText(texts.join(QLatin1Char('\n')));
    }
}

void FolderLogPanel::save()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Save Log"), QString(),
                                                      tr("Text files (*.txt *.log);;All files (*)"));
    if (path.isEmpty()) {
        return;
    }
    const QByteArray text = lines().join(QLatin1Char('\n')).toUtf8() + '\n';
    auto* watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, path] {
        const QString error = watcher->result();
        watcher->deleteLater();
        add(error.isEmpty() ? tr("Log saved: %1").arg(path) : tr("The log could not be saved: %1").arg(error));
    });
    watcher->setFuture(QtConcurrent::run(saveLines, path, text));
}

} // namespace chrono_compare
