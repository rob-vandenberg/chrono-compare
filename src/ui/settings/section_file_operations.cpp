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


#include "settings/section_file_operations.h"

#include "frame/file_operation_options.h"
#include "frame/window_manager.h"
#include "settings/settings_section_registry.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_file_operations.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<FileOperationsSection> registrar(
    QStringLiteral("file-operations"), QT_TRANSLATE_NOOP("SettingsSections", "File Operations"), 700);

} // namespace

FileOperationsSection::FileOperationsSection(const SettingsContext& context)
    : m_windows(context.windows)
    , m_synchronize(new QButtonGroup(this))
{
    const auto add = [this](const QString& text, bool FileOperationOptions::*member, bool indented = false) {
        auto* box = new QCheckBox(text);
        m_boxes.append({box, member});
        if (indented) {
            addIndented(box);
        } else {
            rows()->addWidget(box);
        }
        return box;
    };
    addHeading(tr("Confirmations"));
    add(tr("Confirm file copy"), &FileOperationOptions::confirmCopy);
    add(tr("Confirm file move"), &FileOperationOptions::confirmMove);
    add(tr("Confirm replacing, deleting read-only files"), &FileOperationOptions::confirmReadOnly);
    add(tr("Confirm overwriting newer files"), &FileOperationOptions::confirmOverwritingNewer);
    add(tr("Confirm replacing files during move"), &FileOperationOptions::confirmReplacingInMove);
    add(tr("Confirm content compare"), &FileOperationOptions::confirmContentCompare);
    const QCheckBox* confirmDelete = add(tr("Confirm file delete"), &FileOperationOptions::confirmDelete);
    QCheckBox* side = add(tr("Require explicit side selection in Delete dialog"),
                          &FileOperationOptions::requireSideInDelete, true);
    // Without the confirmation there is no such dialog.
    connect(confirmDelete, &QCheckBox::toggled, side, &QWidget::setEnabled);
    add(tr("Confirm file merge"), &FileOperationOptions::confirmMerge);

    rows()->addWidget(new QLabel(tr("Synchronize confirmations:")));
    const QStringList choices{tr("Prompt"), tr("Yes to All"), tr("No to All")};
    for (int index = 0; index < choices.size(); ++index) {
        auto* button = new QRadioButton(choices.at(index));
        m_synchronize->addButton(button, index);
        rows()->addWidget(button);
    }
    addSeparator();

    addHeading(tr("Filtered Items"));
    auto* text = new QLabel(tr("Actions performed on folders that contain items hidden by display or file filters can "
                               "optionally affect the hidden items."));
    text->setWordWrap(true);
    rows()->addWidget(text);
    add(tr("Include hidden items by default"), &FileOperationOptions::includeHiddenItems);
}

void FileOperationsSection::show(const FileOperationOptions& options)
{
    for (const Box& box : std::as_const(m_boxes)) {
        // Both ways, so that what depends on it is right the first time too.
        box.box->setChecked(!(options.*box.member));
        box.box->setChecked(options.*box.member);
    }
    m_synchronize->button(static_cast<int>(options.synchronize))->setChecked(true);
}

void FileOperationsSection::load()
{
    show(FileOperationOptions::load(m_windows.settings()));
}

void FileOperationsSection::apply()
{
    FileOperationOptions options;
    for (const Box& box : std::as_const(m_boxes)) {
        options.*box.member = box.box->isChecked();
    }
    options.synchronize = static_cast<SynchronizeConfirmation>(m_synchronize->checkedId());
    options.save(m_windows.settings());
}

void FileOperationsSection::showDefaults()
{
    show({});
}

} // namespace chrono_compare
