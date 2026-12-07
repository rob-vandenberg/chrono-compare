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

#include "textedit/find_in_files_dialog.h"

#include "settings/path_edit.h"
#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QDir>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// find_in_files_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.16: Initial release

namespace chrono_compare {

namespace {

const QString folderKey = QStringLiteral("find-in-files/folder");
const QString maskKey = QStringLiteral("find-in-files/mask");
const QString subfoldersKey = QStringLiteral("find-in-files/subfolders");
constexpr QSize firstSize(720, 520);
constexpr int pathRole = Qt::UserRole;
constexpr int lineRole = Qt::UserRole + 1;
constexpr int columnRole = Qt::UserRole + 2;

} // namespace

FindInFilesDialog::FindInFilesDialog(QSettings& settings, QWidget* parent)
    : QDialog(parent)
    , m_settings(settings)
    , m_text(new QLineEdit)
    , m_folder(new PathEdit(PathEdit::Kind::Folder))
    , m_mask(new QLineEdit(settings.value(maskKey, QStringLiteral("*.*")).toString()))
    , m_matchCase(new QCheckBox(tr("&Match character case")))
    , m_wholeWords(new QCheckBox(tr("&Whole words only")))
    , m_regularExpression(new QCheckBox(tr("Regular &expression")))
    , m_subfolders(new QCheckBox(tr("&Search subfolders")))
    , m_results(new QTreeWidget)
    , m_message(new QLabel)
    , m_find(new QPushButton(tr("&Find")))
{
    setWindowTitle(tr("Find in Files"));
    m_folder->setPath(settings.value(folderKey).toString());
    m_subfolders->setChecked(settings.value(subfoldersKey, true).toBool());
    auto* form = new QFormLayout;
    form->addRow(tr("&Text to find:"), m_text);
    form->addRow(tr("F&older:"), m_folder);
    form->addRow(tr("File mas&k:"), m_mask);
    auto* options = new QHBoxLayout;
    for (QCheckBox* box : {m_matchCase, m_wholeWords, m_regularExpression, m_subfolders}) {
        options->addWidget(box);
    }
    options->addStretch(1);
    form->addRow(QString(), options);
    m_results->setColumnCount(3);
    m_results->setHeaderLabels({tr("File"), tr("Line"), tr("Text")});
    m_results->setRootIsDecorated(false);
    m_results->setUniformRowHeights(true);
    m_results->setAllColumnsShowFocus(true);
    m_results->header()->setSectionResizeMode(0, QHeaderView::Interactive);
    setScaledSection(m_results->header(), 0, firstSize.width() / 3);
    m_results->setTextElideMode(Qt::ElideMiddle);
    m_message->setTextFormat(Qt::PlainText);
    m_message->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_find->setDefault(true);
    auto* close = new QPushButton(tr("Close"));
    close->setAutoDefault(false);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_message, 1);
    buttons->addWidget(m_find);
    buttons->addWidget(close);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_results, 1);
    layout->addLayout(buttons);
    setScaledWindowSize(this, firstSize);

    connect(m_find, &QPushButton::clicked, this, &FindInFilesDialog::startOrStop);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_results, &QTreeWidget::itemActivated, this, &FindInFilesDialog::choose);
    connect(&m_search, &FindInFiles::found, this, &FindInFilesDialog::addLines);
    connect(&m_search, &FindInFiles::folderNotReadable, this, [this] { m_folderNotReadable = true; });
    connect(&m_search, &FindInFiles::finished, this, &FindInFilesDialog::showFinished);
    connect(&m_search, &FindInFiles::fileEntered, this, [this](const QString& path) {
        if (m_search.isRunning() && !path.isEmpty()) {
            m_message->setText(tr("Searching %1").arg(path));
        }
    });
}

void FindInFilesDialog::prepare(const QString& text, const QString& folder)
{
    if (!text.isEmpty()) {
        m_text->setText(text);
    }
    if (m_folder->path().isEmpty()) {
        m_folder->setPath(folder);
    }
    m_text->setFocus();
    m_text->selectAll();
}

FindInFilesRequest FindInFilesDialog::request() const
{
    FindInFilesRequest request;
    request.search.text = m_text->text();
    request.search.matchCase = m_matchCase->isChecked();
    request.search.wholeWords = m_wholeWords->isChecked();
    request.search.regularExpression = m_regularExpression->isChecked();
    request.folder = m_folder->path();
    request.mask = m_mask->text();
    request.subfolders = m_subfolders->isChecked();
    return request;
}

void FindInFilesDialog::startOrStop()
{
    if (m_search.isRunning()) {
        m_stopped = true;
        m_search.stop();
        return;
    }
    const FindInFilesRequest wanted = request();
    const TextSearch search(wanted.search);
    if (wanted.search.text.isEmpty() || wanted.folder.isEmpty()) {
        m_message->setText(tr("Enter the text to find and the folder to search."));
        return;
    }
    if (!search.isValid()) {
        m_message->setText(tr("The regular expression is wrong: %1").arg(search.errorText()));
        return;
    }
    m_settings.setValue(folderKey, wanted.folder);
    m_settings.setValue(maskKey, wanted.mask);
    m_settings.setValue(subfoldersKey, wanted.subfolders);
    m_results->clear();
    m_lines = 0;
    m_stopped = false;
    m_find->setText(tr("&Stop"));
    m_message->setText(tr("Searching..."));
    m_search.start(wanted);
}

void FindInFilesDialog::addLines(const QList<FoundLine>& lines)
{
    QList<QTreeWidgetItem*> items;
    const QDir folder(m_folder->path());
    for (const FoundLine& line : lines) {
        auto* item = new QTreeWidgetItem(
            {folder.relativeFilePath(line.path), QString::number(line.line + 1), line.text.trimmed()});
        item->setToolTip(0, line.path);
        item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        item->setData(0, pathRole, line.path);
        item->setData(0, lineRole, line.line);
        item->setData(0, columnRole, line.column);
        items.append(item);
    }
    m_lines += int(lines.size());
    m_results->addTopLevelItems(items);
}

void FindInFilesDialog::showFinished(int searched, int unreadable, bool limitReached)
{
    m_find->setText(tr("&Find"));
    QString text = tr("%n line(s) found", nullptr, m_lines);
    text += QLatin1Char(' ') + tr("in %n file(s) searched.", nullptr, searched);
    if (unreadable > 0) {
        text += QLatin1Char(' ') + tr("%n file(s) could not be read.", nullptr, unreadable);
    }
    if (limitReached) {
        text += QLatin1Char(' ') + tr("There are more.");
    } else if (m_stopped) {
        text += QLatin1Char(' ') + tr("The search was stopped.");
    }
    m_message->setText(m_folderNotReadable ? tr("The folder does not exist or cannot be read.") : text);
    m_folderNotReadable = false;
}

void FindInFilesDialog::choose(const QTreeWidgetItem* item)
{
    if (item != nullptr) {
        emit lineChosen(item->data(0, pathRole).toString(), item->data(0, lineRole).toInt(),
                        item->data(0, columnRole).toInt());
    }
}

} // namespace chrono_compare
