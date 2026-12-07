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

#include "folders/alignment_override_dialog.h"
#include "folders/folder_format_list.h"
#include "folders/folder_item_list.h"
#include "folders/folder_settings_tabs.h"

#include <QLabel>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// folder_misc_tab.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Misc without alignment overrides
// v0.0.13: A tab of the Session Settings dialog
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

class MiscTab : public FolderSettingsTab
{
    Q_OBJECT

public:
    MiscTab(QWidget* parent, bool withAlignment)
        : FolderSettingsTab(parent)
    {
        auto* layout = new QVBoxLayout(this);
        auto* overrides = new QWidget;
        auto* overridesLayout = new QVBoxLayout(overrides);
        overridesLayout->setContentsMargins(0, 0, 0, 0);
        overridesLayout->addWidget(new QLabel(tr("Alignment overrides:")));
        overridesLayout->addWidget(m_list, 1);
        layout->addWidget(overrides, 1);
        overrides->setVisible(withAlignment);
        layout->addWidget(new QLabel(tr("Enabled file formats:")));
        layout->addWidget(m_formats, 1);
        connect(m_list, &FolderItemList::newRequested, this, [this] {
            if (const std::optional<AlignmentOverride> item = edited({})) {
                m_overrides.append(*item);
                show(static_cast<int>(m_overrides.size()) - 1);
            }
        });
        connect(m_list, &FolderItemList::editRequested, this, [this](int row) {
            if (const std::optional<AlignmentOverride> item = edited(m_overrides.at(row))) {
                m_overrides[row] = *item;
                show(row);
            }
        });
        connect(m_list, &FolderItemList::deleteRequested, this, [this](int row) {
            m_overrides.removeAt(row);
            show(row);
        });
        connect(m_list, &FolderItemList::duplicateRequested, this, [this](int row) {
            m_overrides.insert(row + 1, m_overrides.at(row));
            show(row + 1);
        });
    }

    QString caption() const override { return tr("Misc"); }

    void loadSettings(const FolderSettings& settings) override
    {
        m_overrides = settings.alignmentOverrides;
        show(m_overrides.isEmpty() ? -1 : 0);
        m_formats->setOverrides(settings.formatOverrides);
    }

    void storeSettings(FolderSettings& settings) const override
    {
        settings.alignmentOverrides = m_overrides;
        settings.formatOverrides = m_formats->overrides();
    }

private:
    std::optional<AlignmentOverride> edited(const AlignmentOverride& item)
    {
        AlignmentOverrideDialog dialog(item, this);
        return dialog.exec() == QDialog::Accepted ? std::optional(dialog.alignmentOverride()) : std::nullopt;
    }

    void show(int current)
    {
        QStringList texts;
        for (const AlignmentOverride& item : std::as_const(m_overrides)) {
            const QString pair = QStringLiteral("%1 <-> %2").arg(item.left, item.right);
            texts.append(item.onlyInFolder.isEmpty() ? pair : tr("%1 in %2").arg(pair, item.onlyInFolder));
        }
        m_list->show(texts, current);
    }

    FolderItemList* m_list = new FolderItemList;
    FolderFormatList* m_formats = new FolderFormatList;
    QList<AlignmentOverride> m_overrides;
};

} // namespace

FolderSettingsTab* createFolderMiscTab(QWidget* parent, bool withAlignment)
{
    return new MiscTab(parent, withAlignment);
}

} // namespace chrono_compare

#include "folder_misc_tab.moc"
