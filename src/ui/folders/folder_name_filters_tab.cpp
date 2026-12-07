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

#include "folders/folder_filter_presets.h"

#include "settings/scaled_sizes.h"
#include "folders/folder_settings_tabs.h"
#include "frame/command_icon.h"
#include "frame/icon_label.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>

// --- Version ------------------------------------------------------------
// folder_name_filters_tab.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.1.21: The picture follows the theme
// v0.0.13: A tab of the Session Settings dialog
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

class NameFiltersTab : public FolderSettingsTab
{
    Q_OBJECT

public:
    explicit NameFiltersTab(QWidget* parent);

    QString caption() const override { return tr("Name Filters"); }
    void loadSettings(const FolderSettings& settings) override;
    void storeSettings(FolderSettings& settings) const override;

private:
    QPlainTextEdit* addList(QGridLayout* layout, int row, int column, const QString& icon, const QString& caption);
    NameFilterLists lists() const;
    void show(const NameFilterLists& lists);
    void addToPresets();

    QPlainTextEdit* m_includeFiles;
    QPlainTextEdit* m_excludeFiles;
    QPlainTextEdit* m_includeFolders;
    QPlainTextEdit* m_excludeFolders;
};

QStringList masksOf(const QPlainTextEdit* edit)
{
    QStringList masks;
    const QStringList lines = edit->toPlainText().split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        if (!line.trimmed().isEmpty()) {
            masks.append(line.trimmed());
        }
    }
    return masks;
}

NameFiltersTab::NameFiltersTab(QWidget* parent)
    : FolderSettingsTab(parent)
{
    auto* layout = new QGridLayout(this);
    m_includeFiles = addList(layout, 0, 0, QStringLiteral("folder-include-files"), tr("&Include files:"));
    m_excludeFiles = addList(layout, 0, 1, QStringLiteral("folder-exclude-files"), tr("&Exclude files:"));
    m_includeFolders = addList(layout, 2, 0, QStringLiteral("folder-include-folders"), tr("Include &folders:"));
    m_excludeFolders = addList(layout, 2, 1, QStringLiteral("folder-exclude-folders"), tr("Exclude f&olders:"));
    auto* clear = new QPushButton(tr("&Clear"));
    auto* add = new QPushButton(tr("&Add To Presets..."));
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(clear);
    buttons->addWidget(add);
    buttons->addStretch();
    layout->addLayout(buttons, 4, 0, 1, 2);
    layout->setRowStretch(1, 3);
    layout->setRowStretch(3, 2);
    connect(clear, &QPushButton::clicked, this, [this] { show(FolderSettings().nameFilter); });
    connect(add, &QPushButton::clicked, this, &NameFiltersTab::addToPresets);
    add->setEnabled(folderPresetSettings() != nullptr);
    const auto update = [this, clear] { clear->setEnabled(lists() != FolderSettings().nameFilter); };
    for (const QPlainTextEdit* edit : {m_includeFiles, m_excludeFiles, m_includeFolders, m_excludeFolders}) {
        connect(edit, &QPlainTextEdit::textChanged, this, update);
    }
}

QPlainTextEdit* NameFiltersTab::addList(QGridLayout* layout, int row, int column, const QString& icon,
                                        const QString& caption)
{
    auto* edit = new QPlainTextEdit;
    edit->setTabChangesFocus(true);
    edit->setLineWrapMode(QPlainTextEdit::NoWrap);
    auto* picture = new IconLabel;
    picture->setIcon(artIcon(icon), 16);
    auto* label = new QLabel(caption);
    label->setBuddy(edit);
    auto* top = new QHBoxLayout;
    top->addWidget(picture);
    top->addWidget(label, 1);
    layout->addLayout(top, row, column);
    layout->addWidget(edit, row + 1, column);
    return edit;
}

NameFilterLists NameFiltersTab::lists() const
{
    return {masksOf(m_includeFiles), masksOf(m_excludeFiles), masksOf(m_includeFolders), masksOf(m_excludeFolders)};
}

void NameFiltersTab::show(const NameFilterLists& lists)
{
    m_includeFiles->setPlainText(lists.includeFiles.join(QLatin1Char('\n')));
    m_excludeFiles->setPlainText(lists.excludeFiles.join(QLatin1Char('\n')));
    m_includeFolders->setPlainText(lists.includeFolders.join(QLatin1Char('\n')));
    m_excludeFolders->setPlainText(lists.excludeFolders.join(QLatin1Char('\n')));
}

void NameFiltersTab::loadSettings(const FolderSettings& settings)
{
    show(settings.nameFilter);
}

void NameFiltersTab::storeSettings(FolderSettings& settings) const
{
    settings.nameFilter = lists();
}

void NameFiltersTab::addToPresets()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Add To Presets"));
    auto* name = new QLineEdit;
    auto* mask = new QLineEdit(lists().toText());
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* layout = new QFormLayout(&dialog);
    layout->addRow(tr("&Name:"), name);
    layout->addRow(tr("&Mask:"), mask);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    setScaledMinimumWidth(mask, 320);
    if (dialog.exec() == QDialog::Accepted && folderPresetSettings() != nullptr && !mask->text().trimmed().isEmpty()) {
        const QString text = mask->text().trimmed();
        addFolderFilterPreset(*folderPresetSettings(),
                              {name->text().trimmed().isEmpty() ? text : name->text().trimmed(), text});
    }
}

} // namespace

FolderSettingsTab* createFolderNameFiltersTab(QWidget* parent)
{
    return new NameFiltersTab(parent);
}

} // namespace chrono_compare

#include "folder_name_filters_tab.moc"
