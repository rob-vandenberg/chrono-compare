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

#include "folders/folder_item_list.h"
#include "folders/folder_settings_tabs.h"
#include "folders/other_filter_dialog.h"

#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// folder_other_filters_tab.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: A tab of the Session Settings dialog
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

class OtherFiltersTab : public FolderSettingsTab
{
    Q_OBJECT

public:
    explicit OtherFiltersTab(QWidget* parent)
        : FolderSettingsTab(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->addWidget(m_list);
        connect(m_list, &FolderItemList::newRequested, this, [this] {
            if (const std::optional<OtherFilter> filter = edited({})) {
                m_filters.append(*filter);
                show(static_cast<int>(m_filters.size()) - 1);
            }
        });
        connect(m_list, &FolderItemList::editRequested, this, [this](int row) {
            if (const std::optional<OtherFilter> filter = edited(m_filters.at(row))) {
                m_filters[row] = *filter;
                show(row);
            }
        });
        connect(m_list, &FolderItemList::deleteRequested, this, [this](int row) {
            m_filters.removeAt(row);
            show(row);
        });
        connect(m_list, &FolderItemList::duplicateRequested, this, [this](int row) {
            m_filters.insert(row + 1, m_filters.at(row));
            show(row + 1);
        });
    }

    QString caption() const override { return tr("Other Filters"); }

    void loadSettings(const FolderSettings& settings) override
    {
        m_filters = settings.otherFilters;
        show(m_filters.isEmpty() ? -1 : 0);
    }

    void storeSettings(FolderSettings& settings) const override { settings.otherFilters = m_filters; }

private:
    std::optional<OtherFilter> edited(const OtherFilter& filter)
    {
        OtherFilterDialog dialog(filter, this);
        return dialog.exec() == QDialog::Accepted ? std::optional(dialog.filter()) : std::nullopt;
    }

    void show(int current)
    {
        QStringList texts;
        for (const OtherFilter& filter : std::as_const(m_filters)) {
            texts.append(describeOtherFilter(filter));
        }
        m_list->show(texts, current);
    }

    FolderItemList* m_list = new FolderItemList;
    QList<OtherFilter> m_filters;
};

} // namespace

FolderSettingsTab* createFolderOtherFiltersTab(QWidget* parent)
{
    return new OtherFiltersTab(parent);
}

} // namespace chrono_compare

#include "folder_other_filters_tab.moc"
