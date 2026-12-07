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

#include "formats/file_formats_dialog.h"

#include "formats/format_buttons.h"
#include "formats/format_settings_view.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QAction>
#include <QFrame>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtConcurrent>

// --- Version ------------------------------------------------------------
// file_formats_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.6: Initial release

namespace chrono_compare {

FileFormatsDialog::FileFormatsDialog(const FileFormatList& formats, SaveFormats save, QWidget* parent)
    : QDialog(parent), m_formats(formats), m_save(std::move(save))
{
    setWindowTitle(tr("File Formats"));
    m_saver.setMaxThreadCount(1);
    putFileFormatsInOrder(m_formats);

    auto* left = new QWidget;
    auto* leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    buildList();
    leftLayout->addWidget(m_list, 1);
    auto* listButtons = new QHBoxLayout;
    auto* add = newFormatButton("add", tr("New file format"));
    add->setObjectName(QStringLiteral("addFormat"));
    add->setPopupMode(QToolButton::InstantPopup);
    auto* kinds = new QMenu(add);
    const auto addKind = [this, kinds](const QString& text, FileFormatKind kind) {
        connect(kinds->addAction(fileFormatKindIcon(kind), text), &QAction::triggered, this,
                [this, kind] { addFormat(kind); });
    };
    addKind(tr("Text Format"), FileFormatKind::Text);
    addKind(tr("Table Format"), FileFormatKind::Table);
    addKind(tr("Hex Format"), FileFormatKind::Hex);
    addKind(tr("Picture Format"), FileFormatKind::Picture);
    addKind(tr("Media Format"), FileFormatKind::Media);
    addKind(tr("External Format"), FileFormatKind::External);
    add->setMenu(kinds);
    m_remove = newFormatButton("remove", tr("Delete file format"));
    m_remove->setObjectName(QStringLiteral("removeFormat"));
    m_up = newFormatButton("up", tr("Move Up"));
    m_up->setObjectName(QStringLiteral("moveUp"));
    m_down = newFormatButton("down", tr("Move Down"));
    m_down->setObjectName(QStringLiteral("moveDown"));
    for (QToolButton* button : {add, m_remove, m_up, m_down}) {
        listButtons->addWidget(button);
    }
    listButtons->addStretch();
    leftLayout->addLayout(listButtons);

    auto* right = new QWidget;
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    m_stack = new QStackedWidget;
    rightLayout->addWidget(m_stack, 1);
    auto* settingsButtons = new QHBoxLayout;
    m_factory = new QPushButton(tr("&Factory Defaults"));
    m_factory->setObjectName(QStringLiteral("factoryDefaults"));
    m_saveButton = new QPushButton(tr("&Save"));
    m_saveButton->setObjectName(QStringLiteral("saveFormat"));
    m_saveAs = new QPushButton(tr("Save &As..."));
    m_cancel = new QPushButton(tr("Cancel"));
    m_cancel->setObjectName(QStringLiteral("cancelFormat"));
    settingsButtons->addWidget(m_factory);
    settingsButtons->addStretch();
    for (QPushButton* button : {m_saveButton, m_saveAs, m_cancel}) {
        settingsButtons->addWidget(button);
    }
    rightLayout->addLayout(settingsButtons);

    auto* splitter = new QSplitter;
    splitter->addWidget(left);
    splitter->addWidget(right);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    m_close = new QPushButton(tr("&Close"));
    auto* bottom = new QHBoxLayout;
    bottom->addStretch();
    bottom->addWidget(m_close);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(splitter, 1);
    layout->addWidget(line);
    layout->addLayout(bottom);
    for (QPushButton* button : {m_factory, m_saveButton, m_saveAs, m_cancel, m_close}) {
        button->setAutoDefault(false);
    }

    connect(m_remove, &QToolButton::clicked, this, &FileFormatsDialog::removeCurrent);
    connect(m_up, &QToolButton::clicked, this, [this] { moveCurrent(-1); });
    connect(m_down, &QToolButton::clicked, this, [this] { moveCurrent(1); });
    connect(m_factory, &QPushButton::clicked, this, &FileFormatsDialog::restoreCurrent);
    connect(m_saveButton, &QPushButton::clicked, this, &FileFormatsDialog::saveCurrent);
    connect(m_saveAs, &QPushButton::clicked, this, &FileFormatsDialog::saveCurrentAs);
    connect(m_cancel, &QPushButton::clicked, this, &FileFormatsDialog::cancelCurrent);
    connect(m_close, &QPushButton::clicked, this, &FileFormatsDialog::reject);

    showList();
    m_list->setCurrentItem(m_list->topLevelItem(0));
    setScaledWindowSize(this, {880, 660});
    splitter->setSizes({scaledSize(300), scaledSize(580)});
}

FileFormatsDialog::~FileFormatsDialog() = default;

void FileFormatsDialog::buildList()
{
    m_list = new QTreeWidget;
    m_list->setObjectName(QStringLiteral("formatList"));
    m_list->setHeaderLabels({tr("Name"), tr("Mask")});
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setContextMenuPolicy(Qt::ActionsContextMenu);
    setScaledSection(m_list->header(), 0, 170);
    const auto addAction = [this](const QString& text, const QKeySequence& key, void (FileFormatsDialog::*slot)()) {
        auto* action = new QAction(text, m_list);
        action->setShortcut(key);
        action->setShortcutContext(Qt::WidgetShortcut);
        m_list->addAction(action);
        connect(action, &QAction::triggered, this, slot);
    };
    addAction(tr("&Copy"), {}, &FileFormatsDialog::copyCurrent);
    addAction(tr("&Rename"), QKeySequence(Qt::Key_F2), &FileFormatsDialog::renameCurrent);
    addAction(tr("&Delete"), QKeySequence(Qt::Key_Delete), &FileFormatsDialog::removeCurrent);
    connect(m_list, &QTreeWidget::currentItemChanged, this, &FileFormatsDialog::currentChanged);
    connect(m_list, &QTreeWidget::itemChanged, this, &FileFormatsDialog::itemEdited);
}

// Shows the list anew; the caller chooses the current item.
void FileFormatsDialog::showList()
{
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    for (const FileFormat& format : std::as_const(m_formats)) {
        auto* item = new QTreeWidgetItem(m_list, {format.name, format.mask});
        item->setData(0, Qt::UserRole, format.id);
        item->setIcon(0, fileFormatKindIcon(format.kind));
        Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
        if (!format.isFallback) {
            flags |= Qt::ItemIsUserCheckable | Qt::ItemIsEditable;
            item->setCheckState(0, format.enabled ? Qt::Checked : Qt::Unchecked);
        }
        item->setFlags(flags);
    }
    colorList();
}

void FileFormatsDialog::colorList()
{
    const QSignalBlocker blocker(m_list);
    for (int row = 0; row < m_list->topLevelItemCount(); ++row) {
        QTreeWidgetItem* item = m_list->topLevelItem(row);
        for (int column = 0; column < 2; ++column) {
            item->setToolTip(column, {});
            item->setData(column, Qt::ForegroundRole, {});
            if (!m_formats[row].enabled) {
                item->setForeground(column, palette().color(QPalette::Disabled, QPalette::Text));
            } else if (isFileFormatHidden(m_formats, row)) {
                item->setForeground(column, QColor(0xd9, 0x48, 0x3b));
                item->setToolTip(column, tr("Every file this format could match is already matched by a format higher "
                                            "in the list."));
            }
        }
    }
}

qsizetype FileFormatsDialog::currentIndex() const
{
    const QTreeWidgetItem* item = m_list->currentItem();
    return item ? indexOfFileFormat(m_formats, item->data(0, Qt::UserRole).toString()) : -1;
}

FormatSettingsView* FileFormatsDialog::viewOf(FileFormatKind kind)
{
    FormatSettingsView*& view = m_views[static_cast<int>(kind)];
    if (!view) {
        view = new FormatSettingsView(kind);
        m_stack->addWidget(view);
        connect(view, &FormatSettingsView::changed, this, [this] {
            m_modified = true;
            updateButtons();
        });
    }
    return view;
}

void FileFormatsDialog::currentChanged(QTreeWidgetItem*, QTreeWidgetItem* previous)
{
    if (m_showing) {
        return;
    }
    if (m_modified && previous) {
        // The question is asked about the format whose settings are shown.
        QTreeWidgetItem* wanted = m_list->currentItem();
        m_showing = true;
        m_list->setCurrentItem(previous);
        const bool leave = leaveCurrent();
        if (leave) {
            m_list->setCurrentItem(wanted);
        }
        m_showing = false;
        if (!leave) {
            return;
        }
    }
    showCurrent();
}

void FileFormatsDialog::showCurrent()
{
    m_modified = false;
    if (const qsizetype index = currentIndex(); index >= 0) {
        FormatSettingsView* view = viewOf(m_formats[index].kind);
        view->load(m_formats[index]);
        m_stack->setCurrentWidget(view);
    }
    updateButtons();
}

void FileFormatsDialog::updateButtons()
{
    const qsizetype index = currentIndex();
    const bool own = index >= 0 && !m_formats[index].isFallback;
    m_remove->setEnabled(own);
    m_up->setEnabled(own && index > 0);
    m_down->setEnabled(own && index + 1 < m_formats.size() && !m_formats[index + 1].isFallback);
    bool differs = false;
    if (index >= 0) {
        if (const std::optional<FileFormat> factory = defaultFileFormat(m_formats[index].id)) {
            FileFormat shown = m_formats[index];
            viewOf(shown.kind)->store(shown);
            shown.enabled = factory->enabled;
            shown.name = factory->name;
            differs = shown != *factory;
        }
    }
    m_factory->setEnabled(differs);
    m_saveButton->setEnabled(m_modified);
    m_cancel->setEnabled(m_modified);
    m_saveAs->setEnabled(index >= 0);
    m_close->setEnabled(!m_closing);
}

bool FileFormatsDialog::leaveCurrent()
{
    const qsizetype index = currentIndex();
    if (!m_modified || index < 0) {
        return true;
    }
    const auto answer = QMessageBox::question(this, tr("File Formats"),
                                              tr("Save the changes to \"%1\"?").arg(m_formats[index].name),
                                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                              QMessageBox::Save);
    if (answer == QMessageBox::Cancel) {
        return false;
    }
    if (answer == QMessageBox::Save) {
        saveCurrent();
    }
    m_modified = false;
    return true;
}

void FileFormatsDialog::listChanged()
{
    emit formatsChanged(m_formats);
    ++m_saving;
    QtConcurrent::run(&m_saver, m_save, m_formats).then(this, [this](const FileError& error) {
        --m_saving;
        if (!error.ok()) {
            m_closing = false;
            updateButtons();
            QMessageBox::warning(this, tr("File Formats"),
                                 tr("The file formats could not be saved.\n%1\n%2").arg(error.path, error.reason));
        } else if (m_closing && m_saving == 0) {
            QDialog::reject();
        }
    });
}

void FileFormatsDialog::selectFormat(const QString& id)
{
    for (int row = 0; row < m_list->topLevelItemCount(); ++row) {
        if (m_list->topLevelItem(row)->data(0, Qt::UserRole).toString() == id) {
            m_list->setCurrentItem(m_list->topLevelItem(row));
        }
    }
}

void FileFormatsDialog::selectGrammar(const QString& id)
{
    selectFormat(id);
    if (const qsizetype index = currentIndex(); index >= 0) {
        viewOf(m_formats[index].kind)->showGrammar();
    }
}

void FileFormatsDialog::addFormat(FileFormatKind kind)
{
    if (!leaveCurrent()) {
        return;
    }
    FileFormat format;
    format.kind = kind;
    insertCopy(format, tr("New Format"));
    renameCurrent();
}

// A new format above the current one, chosen in the list.
void FileFormatsDialog::insertCopy(const FileFormat& source, const QString& name)
{
    FileFormat format = source;
    format.id = newFileFormatId();
    format.name = freeFileFormatName(m_formats, name, source.kind);
    if (format.isFallback) {
        format.isFallback = false;
        format.mask.clear(); // it would take every file from the formats below it
    }
    qsizetype index = std::max<qsizetype>(0, currentIndex());
    while (index > 0 && m_formats[index - 1].isFallback) {
        --index;
    }
    m_formats.insert(index, format);
    m_modified = false;
    showList();
    selectFormat(format.id);
    showCurrent();
    listChanged();
}

void FileFormatsDialog::copyCurrent()
{
    if (const qsizetype index = currentIndex(); index >= 0 && leaveCurrent()) {
        const FileFormat source = m_formats[index];
        insertCopy(source, tr("Copy of %1").arg(source.name));
    }
}

void FileFormatsDialog::renameCurrent()
{
    if (const qsizetype index = currentIndex(); index >= 0 && !m_formats[index].isFallback) {
        m_list->editItem(m_list->currentItem(), 0);
    }
}

void FileFormatsDialog::removeCurrent()
{
    const qsizetype index = currentIndex();
    if (index < 0 || m_formats[index].isFallback) {
        return;
    }
    if (QMessageBox::question(this, tr("File Formats"), tr("Delete \"%1\"?").arg(m_formats[index].name))
        != QMessageBox::Yes) {
        return;
    }
    m_formats.removeAt(index);
    m_modified = false;
    showList();
    m_list->setCurrentItem(m_list->topLevelItem(static_cast<int>(std::min(index, m_formats.size() - 1))));
    showCurrent();
    listChanged();
}

// Changes of the settings that are not saved stay as they are.
void FileFormatsDialog::moveCurrent(int by)
{
    const qsizetype index = currentIndex();
    const qsizetype to = index + by;
    if (index < 0 || to < 0 || to >= m_formats.size() || m_formats[index].isFallback || m_formats[to].isFallback) {
        return;
    }
    m_formats.move(index, to);
    m_showing = true;
    const QString id = m_formats[to].id;
    showList();
    selectFormat(id);
    m_showing = false;
    updateButtons();
    listChanged();
}

void FileFormatsDialog::itemEdited(QTreeWidgetItem* item, int column)
{
    const qsizetype index = indexOfFileFormat(m_formats, item->data(0, Qt::UserRole).toString());
    if (index < 0 || column != 0) {
        return;
    }
    FileFormat& format = m_formats[index];
    const bool enabled = format.isFallback || item->checkState(0) == Qt::Checked;
    const QString name = item->text(0).trimmed();
    if (enabled == format.enabled && name == format.name) {
        return;
    }
    format.enabled = enabled;
    if (name.isEmpty()) {
        const QSignalBlocker blocker(m_list);
        item->setText(0, format.name);
    } else {
        format.name = name;
    }
    colorList();
    listChanged();
}

void FileFormatsDialog::restoreCurrent()
{
    const qsizetype index = currentIndex();
    if (const std::optional<FileFormat> factory = defaultFileFormat(m_formats[index].id)) {
        viewOf(factory->kind)->load(*factory);
        m_modified = true;
        updateButtons();
    }
}

void FileFormatsDialog::saveCurrent()
{
    const qsizetype index = currentIndex();
    viewOf(m_formats[index].kind)->store(m_formats[index]);
    m_modified = false;
    {
        const QSignalBlocker blocker(m_list);
        m_list->topLevelItem(static_cast<int>(index))->setText(1, m_formats[index].mask);
    }
    colorList();
    updateButtons();
    listChanged();
}

void FileFormatsDialog::saveCurrentAs()
{
    const qsizetype index = currentIndex();
    FileFormat format = m_formats[index];
    viewOf(format.kind)->store(format);
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Save As"), tr("Name of the new file format:"),
                                               QLineEdit::Normal, tr("Copy of %1").arg(format.name), &ok)
                             .trimmed();
    if (ok && !name.isEmpty()) {
        insertCopy(format, name);
    }
}

void FileFormatsDialog::cancelCurrent()
{
    showCurrent();
}

void FileFormatsDialog::reject()
{
    if (m_closing || !leaveCurrent()) {
        return;
    }
    if (m_saving == 0) {
        QDialog::reject();
        return;
    }
    // Closed when all is on the disk, so that an error is still shown.
    m_closing = true;
    updateButtons();
}

} // namespace chrono_compare
